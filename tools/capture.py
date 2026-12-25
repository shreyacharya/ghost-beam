"""Save node-b's CSV lines for a while: python tools/capture.py <port> <seconds> <out.csv>

Each kept line is prefixed with the PC time in seconds, e.g. `12.345,CSV,raw,...`.
"""
import sys
import time

import serial

BAUD = 921600  # firmware console speed


def main() -> int:
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    port, seconds, out = sys.argv[1], float(sys.argv[2]), sys.argv[3]
    kept = 0
    with serial.Serial(port, BAUD, timeout=0.2) as ser, open(out, "w", encoding="ascii") as f:
        ser.dtr = False  # do not touch EN / IO0
        ser.rts = False
        start = time.monotonic()
        while (now := time.monotonic()) - start < seconds:
            raw = ser.readline()
            line = raw.decode("ascii", errors="replace").strip()
            if line.startswith("CSV,"):
                f.write(f"{now - start:.3f},{line}\n")
                kept += 1
    print(f"{kept} lines in {seconds:.0f} s ({kept / seconds:.1f}/s) -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
