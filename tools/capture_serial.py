#!/usr/bin/env python3
"""
Capture a serial log into a CSV the analyzer can read.

    python3 tools/capture_serial.py /dev/ttyACM0 --out rtos_run1.csv --seconds 600

Data rows go to the CSV; diagnostic lines (prefixed '#' by the firmware) are
echoed to the terminal so you can watch the run. Needs pyserial
(`pip install pyserial`).

Without pyserial, PlatformIO's own monitor works just as well:

    pio device monitor -e nucleo_rtos | tee rtos_run1.csv

The analyzer skips '#' lines, so a raw capture needs no cleanup either way.
"""
import argparse
import sys
import time


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port", help="serial port, e.g. /dev/ttyACM0 or COM4")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--out", required=True, help="CSV file to write")
    ap.add_argument("--seconds", type=float, default=600.0,
                    help="how long to capture (default 600)")
    args = ap.parse_args()

    try:
        import serial
    except ImportError:
        sys.exit("pyserial not installed. Either `pip install pyserial`, or use:\n"
                 "  pio device monitor | tee your_log.csv")

    deadline = time.time() + args.seconds
    rows = 0
    header = "seq,t_us,dt_us,pressure_pa,temp_c,alt_m,phase"
    # utf-8 + replace: the ESP32's boot ROM emits garbage bytes at reset, and
    # Windows' default cp1252 codec raises on them, killing the capture.
    with serial.Serial(args.port, args.baud, timeout=1) as port, \
            open(args.out, "w", newline="", encoding="utf-8",
                 errors="replace") as out:
        # Written unconditionally: a capture that starts after the board has
        # already booted would otherwise miss the header and produce a CSV
        # whose first data row gets mistaken for column names.
        out.write(header + "\n")
        print(f"capturing {args.seconds:.0f} s from {args.port} -> {args.out}")
        while time.time() < deadline:
            raw = port.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="replace").rstrip("\r\n")
            if not line:
                continue
            if line.startswith("seq,"):
                continue                             # device's own header
            if line.startswith("#"):
                print(line)                      # diagnostics, to the terminal
            else:
                out.write(line + "\n")           # data, to the CSV
                rows += 1
                if rows % 200 == 0:
                    out.flush()
                    print(f"  {rows} rows")
    print(f"done: {rows} rows written to {args.out}")


if __name__ == "__main__":
    main()
