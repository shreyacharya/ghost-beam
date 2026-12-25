"""Task 3: node-a beacons at 100 Hz over ESP-NOW; node-b streams one CSI line per frame."""
import re

WINDOW_LINK = re.compile(r"link: frames/s=(\d+) gaps=(\d+) drops=(\d+)")
WINDOW_TX = re.compile(r"tx: sent/s=(\d+) fail=(\d+)")
CSV_RAW = re.compile(r"^CSV,raw,(\d+),(\d+),(-?\d+),(.*)$", re.M)


def check_link_windows(out_b, record_property):
    windows = [tuple(map(int, m)) for m in WINDOW_LINK.findall(out_b)][1:]  # first window warms up
    assert len(windows) >= 4, f"too few link windows: {WINDOW_LINK.findall(out_b)}"
    frames = sum(w[0] for w in windows) * 5
    gaps = sum(w[1] for w in windows)
    min_rate = min(w[0] for w in windows)
    record_property("min_frames_per_s", min_rate)
    record_property("gap_ratio", round(gaps / max(frames, 1), 4))
    record_property("drops", sum(w[2] for w in windows))
    assert min_rate >= 95, f"frames/s per window: {[w[0] for w in windows]}"
    assert gaps / max(frames, 1) < 0.01, f"gaps {gaps} of {frames} frames"


def check_csv_rows(out_b):
    rows = CSV_RAW.findall(out_b)[5:-1]   # skip edges that may be cut mid-line
    assert len(rows) >= 95 * 25, f"only {len(rows)} CSV lines in ~30 s"
    bad = [r for r in rows if len(r[3].split(",")) != 64]
    assert not bad, f"{len(bad)} lines without 64 amplitudes, e.g. {bad[0][3][:80]}"


def check_tx(out_a, record_property):
    tx = [tuple(map(int, m)) for m in WINDOW_TX.findall(out_a)][1:]
    assert tx, "no tx lines from node-a"
    record_property("tx_sent_per_s_min", min(t[0] for t in tx))
    assert min(t[0] for t in tx) >= 95, f"node-a sent/s: {[t[0] for t in tx]}"


def test_link_rate_loss_and_csi(node_a, node_b, record_property):
    node_a.reset()
    node_b.reset()
    node_b.expect(r"node-b up", timeout=5)
    node_a.expect(r"node-a up", timeout=5)
    node_b.expect(r"test: hooks on", timeout=5)
    node_b.send("test raw on")            # raw CSI lines are off by default since Task 6
    node_b.expect(r"test: raw on", timeout=2)
    node_b.expect(r"node-b ready", timeout=25)  # link windows start after Wi-Fi
    # A failed join means a background retry scan ~30 s later, which costs a window ~40 frames.
    assert not node_b.seen(r"wifi: not connected"), "node-b did not join Wi-Fi at boot"
    out_b = node_b.read_for(32)          # six 5 s windows plus margin
    out_a = node_a.read_for(0.5)         # A's tx lines buffered meanwhile
    check_link_windows(out_b, record_property)
    check_csv_rows(out_b)
    check_tx(out_a, record_property)
