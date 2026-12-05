#!/usr/bin/env python3
import argparse, sys, time
import serial

def cmd(ser, line, timeout=5):
    ser.write((line + "\n").encode())
    ser.timeout = timeout
    resp = ser.readline().decode(errors="replace").strip()
    return resp

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", required=True)
    ap.add_argument("--bin", required=True)
    ap.add_argument("--addr", default="0x08000000")
    ap.add_argument("--baud", type=int, default=115200)
    args = ap.parse_args()

    addr = int(args.addr, 16)
    with open(args.bin, "rb") as f:
        blob = f.read()
    print(f"bin: {len(blob)} bytes @ {args.addr}")

    ser = serial.Serial(args.port, args.baud, timeout=5)
    time.sleep(0.5)
    ser.reset_input_buffer()
    print("<", cmd(ser, "PING"))
    print("<", cmd(ser, "INFO"))
    print("<", cmd(ser, "ID", timeout=10))
    print("erasing...", "<", cmd(ser, "ERASE", timeout=15))

    CHUNK = 1024
    for off in range(0, len(blob), CHUNK):
        part = blob[off:off+CHUNK]
        a = addr + off
        r = cmd(ser, f"WRITE {a:X} {len(part):X}")
        assert r == "READY", f"expected READY, got {r}"
        ser.write(part)
        r = ser.readline().decode(errors="replace").strip()
        print(f"  wrote {off+len(part)}/{len(blob)}: {r}")
        if r != "OK": sys.exit(1)

    r = cmd(ser, f"VERIFY {addr:X} {len(blob):X}")
    assert r == "READY", f"expected READY, got {r}"
    ser.write(blob)
    print("verify:", ser.readline().decode(errors="replace").strip())
    print("<", cmd(ser, "GO"))

if __name__ == "__main__":
    main()
