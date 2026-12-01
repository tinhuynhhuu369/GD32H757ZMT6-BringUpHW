"""
HID data test app for the GD32H757 board.

The board is a composite USB device (VID 0x28E9, PID 0x0391): MSC + HID keyboard
+ HID data. This app talks to the HID data interface (vendor usage page 0xFF00,
64-byte reports each way). The firmware sends every report back (echo).

Install:  pip install hidapi
Run:      python hid_app.py                  interactive: type text, Enter = send
          python hid_app.py --hex "01 02 ff" send bytes once
          python hid_app.py --list           list the board's HID interfaces
"""
import argparse
import sys

import hid

VID, PID = 0x28E9, 0x0391
USAGE_PAGE = 0xFF00         # vendor-defined page of the HID data interface
REPORT_SIZE = 64            # HID_DATA_PACKET in the firmware
TIMEOUT_MS = 1000


def list_interfaces():
    found = hid.enumerate(VID, PID)
    if not found:
        print(f"no device {VID:04X}:{PID:04X}")
    for d in found:
        print(f"interface {d['interface_number']}  usage_page 0x{d['usage_page']:04X}  "
              f"usage 0x{d['usage']:04X}  {d['product_string']}")


def find_path():
    """hidapi path of the HID data interface, None if the board is not there"""
    for d in hid.enumerate(VID, PID):
        if d["usage_page"] == USAGE_PAGE:
            return d["path"]
    return None


def open_device():
    path = find_path()
    if path is not None:
        dev = hid.device()
        dev.open_path(path)
        return dev
    sys.exit(f"HID data interface not found ({VID:04X}:{PID:04X}, usage page 0x{USAGE_PAGE:04X})."
             " Is the board plugged in and enumerated? Try --list.")


def transfer(dev, data: bytes) -> bytes:
    """send one report (zero-padded to 64 bytes) and return the report read back"""
    report = data.ljust(REPORT_SIZE, b"\0")
    # first byte = report ID; 0 because the report descriptor has no report ID
    if dev.write(list(b"\x00" + report)) < 0:
        raise IOError(f"write failed: {dev.error()}")
    reply = dev.read(REPORT_SIZE, TIMEOUT_MS)
    if not reply:
        raise TimeoutError(f"no reply within {TIMEOUT_MS} ms")
    return bytes(reply)


def show(tx: bytes, rx: bytes):
    used = rx.rstrip(b"\0") or rx[:1]
    text = "".join(chr(b) if 32 <= b < 127 else "." for b in used)
    status = "OK" if rx == tx.ljust(REPORT_SIZE, b"\0") else "MISMATCH"
    print(f"  rx [{status}] {used.hex(' ')}  |{text}|")


def send(dev, data: bytes):
    # long messages are split into 64-byte reports
    for i in range(0, max(len(data), 1), REPORT_SIZE):
        chunk = data[i:i + REPORT_SIZE]
        show(chunk, transfer(dev, chunk))


def main():
    ap = argparse.ArgumentParser(description="GD32H757 HID data test app (echo)")
    ap.add_argument("--list", action="store_true", help="list the board's HID interfaces")
    ap.add_argument("--hex", help='send bytes once, e.g. "01 02 ff"')
    args = ap.parse_args()

    if args.list:
        list_interfaces()
        return

    dev = open_device()
    try:
        if args.hex is not None:
            send(dev, bytes.fromhex(args.hex))
            return

        print("connected. type text and press Enter (Ctrl+C to quit)")
        while True:
            try:
                line = input("> ")
            except (EOFError, KeyboardInterrupt):
                break
            if line:
                send(dev, line.encode("utf-8"))
    finally:
        dev.close()


if __name__ == "__main__":
    main()
