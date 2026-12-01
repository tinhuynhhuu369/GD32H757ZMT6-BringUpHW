"""
GUI (tkinter) for the GD32H757 HID data interface - same device as hid_app.py.

Install:  pip install hidapi        (tkinter ships with Python on Windows)
Run:      python hid_gui.py

All HID I/O runs in one worker thread (write queued reports, read with a short
timeout), so the window never blocks and every report the board sends is shown.
"""
import queue
import threading
import time
import tkinter as tk
from collections import deque
from tkinter import ttk
from tkinter.scrolledtext import ScrolledText

import hid

from hid_app import PID, REPORT_SIZE, VID, find_path

POLL_MS = 30            # GUI checks the worker's events this often
READ_TIMEOUT_MS = 20    # worker read timeout (also the max delay before a queued write)


class HidWorker(threading.Thread):
    """owns the hid.device: sends reports from self.tx, posts events to the GUI"""

    def __init__(self, path, events):
        super().__init__(daemon=True)
        self.path = path
        self.events = events
        self.tx = queue.Queue()
        self.stop_flag = threading.Event()

    def run(self):
        dev = hid.device()
        try:
            dev.open_path(self.path)
        except OSError as e:
            self.events.put(("error", f"open failed: {e}"))
            self.events.put(("disconnected", None))
            return

        self.events.put(("connected", None))
        try:
            while not self.stop_flag.is_set():
                try:
                    report = self.tx.get_nowait()
                    # first byte = report ID 0 (the report descriptor has none)
                    if dev.write(list(b"\x00" + report)) < 0:
                        raise OSError(dev.error())
                    self.events.put(("tx", report))
                except queue.Empty:
                    pass
                data = dev.read(REPORT_SIZE, READ_TIMEOUT_MS)
                if data:
                    self.events.put(("rx", bytes(data)))
        except (OSError, ValueError) as e:
            self.events.put(("error", f"I/O error (board unplugged?): {e}"))
        finally:
            dev.close()
            self.events.put(("disconnected", None))


def fmt(report: bytes) -> str:
    used = report.rstrip(b"\0") or report[:1]
    text = "".join(chr(b) if 32 <= b < 127 else "." for b in used)
    return f"{used.hex(' ')}  |{text}|"


class App(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title(f"GD32H757 HID data  ({VID:04X}:{PID:04X})")
        self.geometry("760x480")
        self.minsize(560, 320)

        self.events = queue.Queue()
        self.worker = None
        self.pending = deque()      # reports sent, waiting for their echo
        self.n_tx = self.n_rx = 0

        self._build()
        self.protocol("WM_DELETE_WINDOW", self.on_close)
        self.after(POLL_MS, self.poll)

    # ---- layout -----------------------------------------------------------
    def _build(self):
        top = ttk.Frame(self, padding=6)
        top.pack(fill="x")
        self.btn_conn = ttk.Button(top, text="Connect", command=self.toggle_connect)
        self.btn_conn.pack(side="left")
        self.lbl_status = ttk.Label(top, text="disconnected", foreground="gray")
        self.lbl_status.pack(side="left", padx=10)
        self.lbl_count = ttk.Label(top, text="TX 0   RX 0")
        self.lbl_count.pack(side="right")

        self.log = ScrolledText(self, font=("Consolas", 10), state="disabled", wrap="none")
        self.log.pack(fill="both", expand=True, padx=6)
        self.log.tag_config("tx", foreground="#1f5fbf")
        self.log.tag_config("rx", foreground="#1e8a3a")
        self.log.tag_config("err", foreground="#c0392b")
        self.log.tag_config("info", foreground="gray")

        bottom = ttk.Frame(self, padding=6)
        bottom.pack(fill="x")
        self.mode = tk.StringVar(value="Text")
        ttk.Combobox(bottom, textvariable=self.mode, values=("Text", "Hex"),
                     width=6, state="readonly").pack(side="left")
        self.entry = ttk.Entry(bottom)
        self.entry.pack(side="left", fill="x", expand=True, padx=6)
        self.entry.bind("<Return>", lambda _e: self.send())
        self.btn_send = ttk.Button(bottom, text="Send", command=self.send, state="disabled")
        self.btn_send.pack(side="left")
        ttk.Button(bottom, text="Clear", command=self.clear).pack(side="left", padx=(6, 0))

    def write_log(self, text, tag):
        self.log.configure(state="normal")
        self.log.insert("end", f"{time.strftime('%H:%M:%S')}  {text}\n", tag)
        self.log.see("end")
        self.log.configure(state="disabled")

    def clear(self):
        self.log.configure(state="normal")
        self.log.delete("1.0", "end")
        self.log.configure(state="disabled")
        self.n_tx = self.n_rx = 0
        self.lbl_count.config(text="TX 0   RX 0")

    # ---- actions ----------------------------------------------------------
    def toggle_connect(self):
        if self.worker:
            self.worker.stop_flag.set()
            return
        path = find_path()
        if path is None:
            self.write_log("board not found: plugged in and running the HID firmware?", "err")
            return
        self.btn_conn.config(state="disabled")
        self.worker = HidWorker(path, self.events)
        self.worker.start()

    def send(self):
        if not self.worker:
            return
        raw = self.entry.get()
        try:
            data = bytes.fromhex(raw) if self.mode.get() == "Hex" else raw.encode("utf-8")
        except ValueError:
            self.write_log(f"invalid hex: {raw!r}", "err")
            return
        # long input is split into 64-byte reports, each zero-padded
        for i in range(0, max(len(data), 1), REPORT_SIZE):
            report = data[i:i + REPORT_SIZE].ljust(REPORT_SIZE, b"\0")
            self.worker.tx.put(report)
        self.entry.delete(0, "end")

    # ---- worker events (GUI thread) ---------------------------------------
    def poll(self):
        while True:
            try:
                kind, arg = self.events.get_nowait()
            except queue.Empty:
                break
            if kind == "connected":
                self.lbl_status.config(text="connected", foreground="#1e8a3a")
                self.btn_conn.config(text="Disconnect", state="normal")
                self.btn_send.config(state="normal")
                self.write_log("connected", "info")
                self.entry.focus_set()
            elif kind == "disconnected":
                self.worker = None
                self.pending.clear()
                self.lbl_status.config(text="disconnected", foreground="gray")
                self.btn_conn.config(text="Connect", state="normal")
                self.btn_send.config(state="disabled")
                self.write_log("disconnected", "info")
            elif kind == "tx":
                self.n_tx += 1
                self.pending.append(arg)
                self.write_log(f"TX  {fmt(arg)}", "tx")
            elif kind == "rx":
                self.n_rx += 1
                echo = ""
                if self.pending and self.pending[0] == arg:
                    self.pending.popleft()
                    echo = " [echo OK]"
                self.write_log(f"RX  {fmt(arg)}{echo}", "rx")
            elif kind == "error":
                self.write_log(arg, "err")
            self.lbl_count.config(text=f"TX {self.n_tx}   RX {self.n_rx}")
        self.after(POLL_MS, self.poll)

    def on_close(self):
        if self.worker:
            self.worker.stop_flag.set()
            self.worker.join(timeout=0.5)
        self.destroy()


if __name__ == "__main__":
    App().mainloop()
