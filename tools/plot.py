"""Plot a node-b capture: python tools/plot.py <capture.csv> [out.png]

Reads the CSV,det lines (with or without capture.py's PC-time prefix) and draws the score and
RSSI drop against time, the threshold, shaded detector states and a marker at each crossing.
"""
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

THRESHOLD = 3.0  # gb_params_default().threshold
STATE_COLOURS = {"CALIBRATING": "#dddddd", "TRIGGERED": "#ffd27f", "OBSTRUCTED": "#ff9f9f", "LINK_DOWN": "#9fb7ff"}


def load(path):
    t, score, drop, state = [], [], [], []
    with open(path, encoding="ascii", errors="replace") as f:
        for line in f:
            i = line.find("CSV,det,")
            if i < 0:
                continue
            parts = line[i:].strip().split(",")
            if len(parts) != 9:
                continue
            now = int(parts[2]) / 1000.0
            if t and now < t[-1]:  # board reset: break the line instead of drawing back to 0
                t.append(float("nan")), score.append(float("nan")), drop.append(float("nan")), state.append("")
            t.append(now)
            score.append(float(parts[5]))
            drop.append(float(parts[6]))
            state.append(parts[7])
    return t, score, drop, state


def shade_states(ax, t, state):
    """Shade each run of one detector state."""
    start = 0
    for k in range(1, len(t) + 1):
        if k < len(t) and state[k] == state[start]:
            continue
        colour = STATE_COLOURS.get(state[start])
        if colour:
            ax.axvspan(t[start], t[k - 1], color=colour, alpha=0.6, lw=0)
        start = k


def crossings(t, state):
    return [t[k] for k in range(1, len(t)) if state[k] == "TRIGGERED" and state[k - 1] == "IDLE"]


def draw(path, series, out):
    """series = (t, score, drop, state) as load() returns it."""
    t, score, drop, state = series
    fig, (ax1, ax2) = plt.subplots(2, 1, sharex=True, figsize=(14, 6), height_ratios=[3, 1])
    shade_states(ax1, t, state)
    marks = crossings(t, state)
    ax1.plot(t, score, lw=0.8, color="#1f4e79", label="score")
    ax1.axhline(THRESHOLD, color="#c00000", lw=1, ls="--", label=f"threshold {THRESHOLD}")
    for x in marks:
        ax1.axvline(x, color="#c00000", lw=0.8)
    ax1.set_ylabel("score (noise units)")
    ax1.set_title(f"{path}: {len(marks)} crossings")
    ax1.legend(loc="upper right")
    ax2.plot(t, drop, lw=0.8, color="#555555")
    ax2.set_ylabel("RSSI drop (dB)")
    ax2.set_xlabel("board time (s)")
    fig.tight_layout()
    fig.savefig(out, dpi=120)
    return len(marks)


def main() -> int:
    if len(sys.argv) not in (2, 3):
        print(__doc__)
        return 2
    series = load(sys.argv[1])
    t, _, _, state = series
    if not t:
        print("no CSV,det lines found")
        return 1
    out = sys.argv[2] if len(sys.argv) == 3 else sys.argv[1].rsplit(".", 1)[0] + ".png"
    n = draw(sys.argv[1], series, out)
    print(f"{len(state) - state.count('')} frames, {n} crossings -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
