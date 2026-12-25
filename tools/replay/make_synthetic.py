"""Write a synthetic CSV,raw file for the replay smoke test: python make_synthetic.py <out.csv>

16 s at 100 frames/s of a steady room with small jitter; frames 1300-1329 have another shape
(a body in the beam), so a replay must show one calibration and one crossing.
"""
import math
import sys

rows = []
for k in range(1600):
    base = [1.0 + 0.01 * i for i in range(64)]
    if 1300 <= k < 1330:
        base = [2.0 if i % 8 < 4 else 0.5 for i in range(64)]
    amps = [b + 0.05 * math.sin(k * 1.7 + i * 0.9) for i, b in enumerate(base)]
    rows.append(f"CSV,raw,{10 * k},{k},-50," + ",".join(f"{a:.2f}" for a in amps))
with open(sys.argv[1], "w", newline="\n") as f:
    f.write("\n".join(rows) + "\n")
