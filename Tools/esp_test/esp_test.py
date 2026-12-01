#!/usr/bin/env python3
"""ESP32-C3 (ESP-AT) test tool for the GD32H757 board: BLE frame test + TCP echo test.

    python esp_test.py                 -> GUI (tkinter)
    python esp_test.py gui
    python esp_test.py scan
    python esp_test.py ble --name <name> [--addr <MAC>] [--rx-uuid U] [--tx-uuid U]
    python esp_test.py tcp --port 5000 [--count 100] [--size 64]

Dependency: pip install bleak   (only needed for BLE; tkinter is in the stdlib)
"""
import argparse
import asyncio
import json
import os
import queue
import random
import socket
import sys
import threading
import time

CFG_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "esp_test.json")

# ----------------------------------------------------------------- framing (ESP_Plan 5.1)
PC_HDR = 0xAD
DEV_HDRS = (0xDA, 0xDD)
FRAG = 20


def cs(data: bytes) -> int:
    return sum(data) & 0xFF


def build_frame(msg_id: int, data: bytes = b"") -> bytes:
    """PC -> device: AD | MsgID | Len | Data | CS"""
    body = bytes([PC_HDR, msg_id & 0xFF, len(data) & 0xFF]) + data
    return body + bytes([cs(body)])


class FrameParser:
    """Device -> PC: DA/DD | MsgID | LenLo | LenHi | Data | CS. Reassembles 20-byte fragments."""

    def __init__(self):
        self.buf = bytearray()

    def reset(self):
        self.buf.clear()

    def feed(self, chunk: bytes):
        """Return list of (hdr, msg_id, data, cs_ok)."""
        self.buf += chunk
        out = []
        while True:
            while self.buf and self.buf[0] not in DEV_HDRS:      # resync
                del self.buf[0]
            if len(self.buf) < 4:
                break
            n = self.buf[2] | (self.buf[3] << 8)
            total = 4 + n + 1
            if len(self.buf) < total:
                break
            frame = bytes(self.buf[:total])
            del self.buf[:total]
            out.append((frame[0], frame[1], frame[4:4 + n], cs(frame[:-1]) == frame[-1]))
        return out


def hexs(b: bytes) -> str:
    return " ".join(f"{x:02X}" for x in b)


DUMMY = b"This is a dummy message payload 0123456789. It contains more than 20 characters."

# (name, msg_id, data, expected header, validator(data)->bool)
BLE_TESTS = [
    ("0x99 dummy", 0x99, b"", 0xDA, lambda d: d.rstrip(b"\0") == DUMMY),
    ("0xE7 PID", 0xE7, b"", 0xDA, lambda d: d == bytes([0x12, 0x03])),
    ("0x01 ACK", 0x01, b"", 0xDD, lambda d: d == bytes([0xC1, 0x00])),
]


def ts() -> str:
    return time.strftime("%H:%M:%S")


# ----------------------------------------------------------------- BLE
def _need_bleak():
    try:
        import bleak  # noqa: F401
        return bleak
    except ImportError:
        raise RuntimeError("bleak chua cai: pip install bleak")


async def ble_scan(emit, timeout=5.0):
    """Return list of (name, addr, rssi), strongest first."""
    bleak = _need_bleak()
    emit("log", ("Scanning %.0fs ..." % timeout, "info"))
    found = await bleak.BleakScanner.discover(timeout=timeout, return_adv=True)
    res = []
    for addr, (dev, adv) in found.items():
        res.append((dev.name or adv.local_name or "(no name)", addr, adv.rssi))
    res.sort(key=lambda x: -x[2])
    for n, a, r in res:
        emit("log", (f"  {n:<28} {a}  {r} dBm", "info"))
    emit("scan", res)
    return res


class BleSession:
    def __init__(self, emit):
        self.emit = emit
        self.client = None
        self.rx_char = None      # notify
        self.tx_char = None      # write
        self.parser = FrameParser()
        self.frames = None       # asyncio.Queue

    @property
    def connected(self):
        return self.client is not None and self.client.is_connected

    def _on_notify(self, _c, data: bytearray):
        self.emit("log", (f"RX frag [{len(data)}] {hexs(data)}", "rx"))
        for f in self.parser.feed(bytes(data)):
            self.frames.put_nowait(f)

    def _on_disc(self, _c):
        self.emit("log", ("BLE disconnected", "info"))
        self.emit("ble_status", False)

    async def connect(self, addr, name=None, rx_uuid="", tx_uuid=""):
        bleak = _need_bleak()
        if not addr:
            self.emit("log", (f"Looking for '{name}' ...", "info"))
            dev = await bleak.BleakScanner.find_device_by_name(name, timeout=10.0)
            if dev is None:
                raise RuntimeError(f"Khong thay thiet bi '{name}'")
            addr = dev.address
        self.frames = asyncio.Queue()
        self.parser.reset()
        self.client = bleak.BleakClient(addr, disconnected_callback=self._on_disc)
        self.emit("log", (f"Connecting {addr} ...", "info"))
        await self.client.connect()
        self._pick_chars(rx_uuid, tx_uuid)
        await self.client.start_notify(self.rx_char, self._on_notify)
        self.emit("log", (f"Connected. notify={self.rx_char.uuid} write={self.tx_char.uuid}", "info"))
        self.emit("ble_status", True)
        await asyncio.sleep(1.0)   # Port_Connected waits 500 ms before enabling SPP
        self.emit("log", ("Ready", "info"))

    def _pick_chars(self, rx_uuid, tx_uuid):
        rx = tx = None
        std = ("1800", "1801")
        services = [s for s in self.client.services if not any(x in s.uuid[:8] for x in std)]
        services.sort(key=lambda s: "fff0" not in s.uuid.lower())      # lib uses FFF0
        for s in services:
            for c in s.characteristics:
                if rx_uuid and c.uuid.lower() == rx_uuid.lower():
                    rx = c
                if tx_uuid and c.uuid.lower() == tx_uuid.lower():
                    tx = c
                if rx is None and not rx_uuid and ("notify" in c.properties or "indicate" in c.properties):
                    rx = c
                if tx is None and not tx_uuid and ("write" in c.properties or "write-without-response" in c.properties):
                    tx = c
        if rx is None or tx is None:
            raise RuntimeError("Khong tim thay characteristic notify/write (dung --rx-uuid/--tx-uuid)")
        self.rx_char, self.tx_char = rx, tx

    async def disconnect(self):
        if self.client is not None:
            try:
                await self.client.disconnect()
            except Exception:
                pass
        self.client = None

    async def request(self, msg_id, data=b"", timeout=3.0):
        """Send one frame, return the first complete device frame or None."""
        while not self.frames.empty():
            self.frames.get_nowait()
        pkt = build_frame(msg_id, data)
        self.emit("log", (f"TX [{len(pkt)}] {hexs(pkt)}", "tx"))
        resp = "write" in self.tx_char.properties
        await self.client.write_gatt_char(self.tx_char, pkt, response=resp)
        try:
            return await asyncio.wait_for(self.frames.get(), timeout)
        except asyncio.TimeoutError:
            return None

    async def send_custom(self, msg_id, data):
        f = await self.request(msg_id, data)
        if f is None:
            self.emit("log", ("No response (timeout 3 s)", "fail"))
        else:
            hdr, mid, d, ok = f
            self.emit("log", (f"RESP {hdr:02X} id={mid:02X} len={len(d)} data={hexs(d)} cs={'ok' if ok else 'BAD'}",
                              "pass" if ok else "fail"))

    async def run_all(self):
        npass = 0
        for name, mid, data, hdr_exp, check in BLE_TESTS:
            f = await self.request(mid, data)
            if f is None:
                self.emit("log", (f"FAIL {name}: timeout", "fail"))
                continue
            hdr, rmid, d, ok = f
            good = ok and hdr == hdr_exp and rmid == ((mid + 1) & 0xFF) and check(d)
            self.emit("log", (f"{'PASS' if good else 'FAIL'} {name}: hdr={hdr:02X} id={rmid:02X} "
                              f"len={len(d)} cs={'ok' if ok else 'BAD'}", "pass" if good else "fail"))
            npass += good
        self.emit("log", (f"BLE: {npass}/{len(BLE_TESTS)} PASS", "pass" if npass == len(BLE_TESTS) else "fail"))
        return npass == len(BLE_TESTS)


# ----------------------------------------------------------------- TCP echo (ESP_Plan 5.3)
def local_ips():
    ips = set()
    try:
        for i in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            ips.add(i[4][0])
    except OSError:
        pass
    return sorted(ips)


def tcp_run(port, count, size, emit, stop: threading.Event):
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        srv.bind(("0.0.0.0", port))
    except OSError as e:
        emit("log", (f"Bind port {port} failed: {e}", "fail"))
        emit("tcp_done", None)
        return
    srv.listen(1)
    srv.settimeout(0.3)
    emit("tcp_status", f"Listening :{port}  (PC IP: {', '.join(local_ips()) or '?'})")
    emit("log", (f"TCP server on :{port}, waiting for MCU ...", "info"))
    conn = None
    try:
        while not stop.is_set():
            try:
                conn, addr = srv.accept()
                break
            except socket.timeout:
                continue
        if conn is None:
            return
        emit("tcp_status", f"Client {addr[0]}")
        emit("log", (f"MCU connected from {addr[0]}:{addr[1]}", "info"))
        conn.settimeout(5.0)
        npass = nfail = 0
        nbytes = 0
        t0 = time.time()
        for i in range(count):
            if stop.is_set():
                break
            pkt = random.randbytes(size)
            try:
                conn.sendall(pkt)
                got = bytearray()
                while len(got) < size:
                    chunk = conn.recv(size - len(got))
                    if not chunk:
                        raise ConnectionError("closed by peer")
                    got += chunk
                good = bytes(got) == pkt
            except (socket.timeout, OSError) as e:
                emit("log", (f"#{i + 1} FAIL: {e}", "fail"))
                nfail += 1
                emit("tcp_progress", (i + 1, count, npass, nfail, 0.0))
                break
            nbytes += 2 * size
            if good:
                npass += 1
            else:
                nfail += 1
                emit("log", (f"#{i + 1} FAIL mismatch\n  TX {hexs(pkt[:32])}\n  RX {hexs(got[:32])}", "fail"))
            dt = max(time.time() - t0, 1e-6)
            emit("tcp_progress", (i + 1, count, npass, nfail, nbytes / dt / 1024))
        dt = max(time.time() - t0, 1e-6)
        allok = nfail == 0 and npass == count
        emit("log", (f"TCP: {npass}/{count} PASS, {nfail} FAIL, {nbytes / dt / 1024:.2f} KB/s",
                     "pass" if allok else "fail"))
    finally:
        if conn is not None:
            conn.close()
        srv.close()
        emit("tcp_status", "Stopped")
        emit("tcp_done", None)


# ----------------------------------------------------------------- CLI
def cli_emit(kind, payload):
    if kind == "log":
        print(f"[{ts()}] {payload[0]}")
    elif kind == "tcp_status":
        print(f"[{ts()}] {payload}")


async def cli_ble(args):
    s = BleSession(cli_emit)
    try:
        await s.connect(args.addr, args.name, args.rx_uuid, args.tx_uuid)
        return 0 if await s.run_all() else 1
    finally:
        await s.disconnect()


def cli_main(args):
    if args.cmd == "scan":
        asyncio.run(ble_scan(cli_emit, args.timeout))
        return 0
    if args.cmd == "ble":
        if not (args.name or args.addr):
            print("can --name hoac --addr")
            return 2
        return asyncio.run(cli_ble(args))
    if args.cmd == "tcp":
        stop = threading.Event()
        try:
            tcp_run(args.port, args.count, args.size, cli_emit, stop)
        except KeyboardInterrupt:
            stop.set()
        return 0
    return 2


# ----------------------------------------------------------------- GUI
def gui_main():
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    from tkinter.scrolledtext import ScrolledText

    class App(tk.Tk):
        def __init__(self):
            super().__init__()
            self.title("ESP32-C3 test (GD32H757)")
            self.geometry("820x640")
            self.q = queue.Queue()
            self.cfg = self._load_cfg()
            self.devs = []
            self.session = BleSession(self.emit)
            self.tcp_stop = threading.Event()
            self.tcp_thread = None
            self.busy = False

            self.loop = asyncio.new_event_loop()
            threading.Thread(target=self.loop.run_forever, daemon=True).start()

            self._build()
            self.protocol("WM_DELETE_WINDOW", self.on_close)
            self.after(50, self.poll)

        # ---- plumbing
        def emit(self, kind, payload):          # thread-safe: workers never touch widgets
            self.q.put((kind, payload))

        def run_async(self, coro):
            def done(fut):
                self.emit("busy", False)
                exc = fut.exception()
                if exc is not None:
                    self.emit("log", (f"ERROR: {exc}", "fail"))
            self.emit("busy", True)
            asyncio.run_coroutine_threadsafe(coro, self.loop).add_done_callback(done)

        def _load_cfg(self):
            try:
                with open(CFG_PATH, "r", encoding="utf-8") as f:
                    return json.load(f)
            except (OSError, ValueError):
                return {}

        def _save_cfg(self):
            self.cfg.update(dev=self.cb_dev.get(), rx=self.v_rx.get(), tx=self.v_tx.get(),
                            port=self.v_port.get(), count=self.v_count.get(), size=self.v_size.get())
            try:
                with open(CFG_PATH, "w", encoding="utf-8") as f:
                    json.dump(self.cfg, f, indent=2)
            except OSError:
                pass

        # ---- UI
        def _build(self):
            nb = ttk.Notebook(self)
            nb.pack(fill="x", padx=8, pady=6)
            self._build_ble(nb)
            self._build_tcp(nb)

            box = ttk.Frame(self)
            box.pack(fill="both", expand=True, padx=8, pady=(0, 8))
            self.log = ScrolledText(box, height=18, font=("Consolas", 9), state="disabled", wrap="none")
            self.log.pack(fill="both", expand=True)
            for tag, col in (("tx", "#1a5fb4"), ("rx", "#6a5200"), ("pass", "#1c7c2c"),
                             ("fail", "#c01c28"), ("info", "#555555")):
                self.log.tag_config(tag, foreground=col)
            self.log.tag_config("fail", font=("Consolas", 9, "bold"))
            bar = ttk.Frame(box)
            bar.pack(fill="x", pady=(4, 0))
            ttk.Button(bar, text="Save log...", command=self.save_log).pack(side="right")
            ttk.Button(bar, text="Clear", command=self.clear_log).pack(side="right", padx=4)

        def _build_ble(self, nb):
            f = ttk.Frame(nb, padding=8)
            nb.add(f, text="BLE")
            r1 = ttk.Frame(f)
            r1.pack(fill="x")
            self.btn_scan = ttk.Button(r1, text="Scan", command=self.do_scan)
            self.btn_scan.pack(side="left")
            ttk.Label(r1, text="Device:").pack(side="left", padx=(10, 2))
            self.cb_dev = ttk.Combobox(r1, width=46)
            self.cb_dev.set(self.cfg.get("dev", ""))
            self.cb_dev.pack(side="left", fill="x", expand=True)
            self.btn_conn = ttk.Button(r1, text="Connect", command=self.do_connect)
            self.btn_conn.pack(side="left", padx=4)
            self.lbl_ble = ttk.Label(r1, text="○ Disconnected", width=16)
            self.lbl_ble.pack(side="left")

            r2 = ttk.Frame(f)
            r2.pack(fill="x", pady=4)
            self.v_rx = tk.StringVar(value=self.cfg.get("rx", ""))
            self.v_tx = tk.StringVar(value=self.cfg.get("tx", ""))
            ttk.Label(r2, text="RX(notify) uuid").pack(side="left")
            ttk.Entry(r2, textvariable=self.v_rx, width=38).pack(side="left", padx=4)
            ttk.Label(r2, text="TX(write) uuid").pack(side="left")
            ttk.Entry(r2, textvariable=self.v_tx, width=38).pack(side="left", padx=4)
            ttk.Label(r2, text="(trong = auto)").pack(side="left")

            r3 = ttk.Frame(f)
            r3.pack(fill="x", pady=4)
            self.v_req = tk.StringVar(value="99")
            for lbl, val in (("99 dummy", "99"), ("E7 PID", "E7"), ("01 ACK", "01"), ("Custom", "custom")):
                ttk.Radiobutton(r3, text=lbl, value=val, variable=self.v_req).pack(side="left", padx=4)
            self.v_mid = tk.StringVar(value="01")
            self.v_data = tk.StringVar()
            ttk.Label(r3, text="MsgID").pack(side="left", padx=(10, 2))
            ttk.Entry(r3, textvariable=self.v_mid, width=4).pack(side="left")
            ttk.Label(r3, text="Data hex").pack(side="left", padx=(8, 2))
            ttk.Entry(r3, textvariable=self.v_data, width=22).pack(side="left")
            self.btn_send = ttk.Button(r3, text="Send", command=self.do_send)
            self.btn_send.pack(side="left", padx=6)
            self.btn_all = ttk.Button(r3, text="Run all", command=self.do_run_all)
            self.btn_all.pack(side="left")
            self._ble_widgets_enable(False)

        def _build_tcp(self, nb):
            f = ttk.Frame(nb, padding=8)
            nb.add(f, text="TCP")
            r1 = ttk.Frame(f)
            r1.pack(fill="x")
            self.v_port = tk.StringVar(value=str(self.cfg.get("port", "5000")))
            self.v_count = tk.StringVar(value=str(self.cfg.get("count", "100")))
            self.v_size = tk.StringVar(value=str(self.cfg.get("size", "64")))
            for lbl, var, w in (("Port", self.v_port, 7), ("Count", self.v_count, 7), ("Size", self.v_size, 7)):
                ttk.Label(r1, text=lbl).pack(side="left", padx=(8, 2))
                ttk.Entry(r1, textvariable=var, width=w).pack(side="left")
            self.btn_tstart = ttk.Button(r1, text="Start", command=self.tcp_start)
            self.btn_tstart.pack(side="left", padx=(12, 4))
            self.btn_tstop = ttk.Button(r1, text="Stop", command=self.tcp_stop_cmd, state="disabled")
            self.btn_tstop.pack(side="left")
            self.lbl_tcp = ttk.Label(f, text="Idle")
            self.lbl_tcp.pack(anchor="w", pady=(6, 2))
            self.pb = ttk.Progressbar(f, maximum=100)
            self.pb.pack(fill="x")
            self.lbl_res = ttk.Label(f, text="PASS 0   FAIL 0   Throughput: - KB/s")
            self.lbl_res.pack(anchor="w", pady=(4, 0))

        def _ble_widgets_enable(self, on):
            st = "normal" if on else "disabled"
            self.btn_send.config(state=st)
            self.btn_all.config(state=st)

        # ---- log
        def log_add(self, text, tag="info"):
            self.log.config(state="normal")
            self.log.insert("end", f"[{ts()}] {text}\n", tag)
            self.log.see("end")
            self.log.config(state="disabled")

        def clear_log(self):
            self.log.config(state="normal")
            self.log.delete("1.0", "end")
            self.log.config(state="disabled")

        def save_log(self):
            p = filedialog.asksaveasfilename(defaultextension=".txt", filetypes=[("Text", "*.txt")])
            if p:
                with open(p, "w", encoding="utf-8") as f:
                    f.write(self.log.get("1.0", "end"))

        # ---- queue pump (main thread only)
        def poll(self):
            try:
                while True:
                    kind, p = self.q.get_nowait()
                    if kind == "log":
                        self.log_add(*p)
                    elif kind == "scan":
                        self.devs = p
                        self.cb_dev["values"] = [f"{n}  |  {a}  |  {r} dBm" for n, a, r in p]
                        if p and not self.cb_dev.get():
                            self.cb_dev.current(0)
                    elif kind == "ble_status":
                        self.lbl_ble.config(text="● Connected" if p else "○ Disconnected")
                        self.btn_conn.config(text="Disconnect" if p else "Connect")
                        self._ble_widgets_enable(bool(p))
                    elif kind == "busy":
                        self.busy = p
                        self.btn_scan.config(state="disabled" if p else "normal")
                        self.btn_conn.config(state="disabled" if p else "normal")
                    elif kind == "tcp_status":
                        self.lbl_tcp.config(text=p)
                    elif kind == "tcp_progress":
                        i, n, ok, bad, kbs = p
                        self.pb.config(value=100.0 * i / max(n, 1))
                        self.lbl_res.config(text=f"PASS {ok}   FAIL {bad}   Throughput: {kbs:.2f} KB/s")
                    elif kind == "tcp_done":
                        self.btn_tstart.config(state="normal")
                        self.btn_tstop.config(state="disabled")
            except queue.Empty:
                pass
            self.after(50, self.poll)

        # ---- BLE actions
        def _target(self):
            """Return (addr, name) from combobox text 'name | MAC | rssi' or free text."""
            t = self.cb_dev.get().strip()
            parts = [x.strip() for x in t.split("|")]
            if len(parts) >= 2:
                return parts[1], parts[0]
            if len(t.replace(":", "")) == 12 and all(c in "0123456789abcdefABCDEF:" for c in t):
                return t, None
            return None, t

        def do_scan(self):
            self.run_async(ble_scan(self.emit))

        def do_connect(self):
            if self.session.connected:
                self.run_async(self.session.disconnect())
                self.emit("ble_status", False)
                return
            addr, name = self._target()
            if not (addr or name):
                messagebox.showwarning("BLE", "Chon thiet bi (Scan) hoac nhap ten/MAC")
                return
            self._save_cfg()
            self.run_async(self.session.connect(addr, name, self.v_rx.get().strip(), self.v_tx.get().strip()))

        def do_send(self):
            sel = self.v_req.get()
            try:
                if sel == "custom":
                    mid = int(self.v_mid.get(), 16)
                    data = bytes.fromhex(self.v_data.get().replace(" ", ""))
                else:
                    mid, data = int(sel, 16), b""
            except ValueError:
                messagebox.showwarning("BLE", "MsgID / Data phai la hex")
                return
            self.run_async(self.session.send_custom(mid, data))

        def do_run_all(self):
            self.run_async(self.session.run_all())

        # ---- TCP actions
        def tcp_start(self):
            try:
                port, count, size = int(self.v_port.get()), int(self.v_count.get()), int(self.v_size.get())
                assert 0 < port < 65536 and count > 0 and 0 < size <= 4096
            except (ValueError, AssertionError):
                messagebox.showwarning("TCP", "Port / Count / Size khong hop le")
                return
            self._save_cfg()
            self.tcp_stop.clear()
            self.pb.config(value=0)
            self.lbl_res.config(text="PASS 0   FAIL 0   Throughput: - KB/s")
            self.btn_tstart.config(state="disabled")
            self.btn_tstop.config(state="normal")
            self.tcp_thread = threading.Thread(
                target=tcp_run, args=(port, count, size, self.emit, self.tcp_stop), daemon=True)
            self.tcp_thread.start()

        def tcp_stop_cmd(self):
            self.tcp_stop.set()

        # ---- shutdown
        def on_close(self):
            self._save_cfg()
            self.tcp_stop.set()
            try:
                if self.session.connected:
                    asyncio.run_coroutine_threadsafe(self.session.disconnect(), self.loop).result(timeout=3)
            except Exception:
                pass
            self.loop.call_soon_threadsafe(self.loop.stop)
            if self.tcp_thread is not None:
                self.tcp_thread.join(timeout=1.5)
            self.destroy()

    App().mainloop()


# ----------------------------------------------------------------- main
def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd")
    sub.add_parser("gui")
    p = sub.add_parser("scan")
    p.add_argument("--timeout", type=float, default=5.0)
    p = sub.add_parser("ble")
    p.add_argument("--name", default="")
    p.add_argument("--addr", default="")
    p.add_argument("--rx-uuid", default="")
    p.add_argument("--tx-uuid", default="")
    p = sub.add_parser("tcp")
    p.add_argument("--port", type=int, default=5000)
    p.add_argument("--count", type=int, default=100)
    p.add_argument("--size", type=int, default=64)
    args = ap.parse_args()
    if args.cmd in (None, "gui"):
        gui_main()
        return 0
    try:
        return cli_main(args)
    except RuntimeError as e:
        print("ERROR:", e)
        return 1


if __name__ == "__main__":
    sys.exit(main())
