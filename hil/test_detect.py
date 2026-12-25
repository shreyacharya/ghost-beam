"""Task 6: the detector on node-b, driven end to end on the rig.

A real walk-through needs a person; here `test perturb <ms>` reshapes the CSI node-b
measures, the way a body in the beam does, so the chain detector -> event -> LED is tested
remotely. Radio sensitivity is a user bench test (README).
"""
import datetime
import re
import time

import pytest

EVENT = re.compile(r"event: ([A-Z_]+)")
CALIB_TIMEOUT = 120  # an office may be busy; calibration waits for 10 steady seconds


def _calibrated(node_a, node_b):
    node_a.reset()
    node_b.reset()
    node_b.expect(r"node-b up", timeout=5)
    node_b.expect(r"test: hooks on", timeout=5)
    t0 = time.monotonic()
    done = node_b.expect(r"event: CALIBRATION_DONE", timeout=CALIB_TIMEOUT)
    elapsed = time.monotonic() - t0
    boot = EVENT.findall(node_b.text[:done.start()])
    assert "LINK_LOST" not in boot, f"events between reset and the first calibration: {boot}"
    return elapsed


def test_calibrates_then_perturb_is_one_crossing(node_a, node_b, record_property):
    record_property("calibration_s", round(_calibrated(node_a, node_b), 1))
    node_b.read_for(2)  # settle
    sent = time.monotonic()
    node_b.send("test perturb 600")
    node_b.expect(r"test: perturb 600", timeout=1)
    node_b.expect(r"event: CROSSING", timeout=1)
    latency = time.monotonic() - sent
    record_property("crossing_latency_s", round(latency, 3))
    assert latency <= 0.3 + 0.1, f"CROSSING {latency:.3f} s after the command (0.3 s + serial margin)"
    after = node_b.read_for(5)
    extra = EVENT.findall(after)
    assert "CROSSING" not in extra, f"more than one CROSSING for one perturbation: {extra}"
    assert re.search(r"^CSV,det,\d+,\d+,-?\d+,[\d.]+,-?[\d.]+,IDLE,[01]\r?$", after, re.M), \
        "detector not back to IDLE after the perturbation"


def test_two_minutes_idle_no_crossing(node_a, node_b, record_property):
    _calibrated(node_a, node_b)
    out = node_b.read_for(120)
    events = EVENT.findall(out)
    record_property("idle_events", ",".join(events) or "none")
    assert "CROSSING" not in events, f"events during 2 min idle: {events}"


@pytest.mark.slow
def test_idle_hour_at_most_one_crossing(node_a, node_b, record_property):
    _calibrated(node_a, node_b)
    out = node_b.read_for(3600)
    events = EVENT.findall(out)
    record_property("hour_crossings", events.count("CROSSING"))
    record_property("hour_events", ",".join(events) or "none")
    assert events.count("CROSSING") <= 1, f"events in 1 h idle: {events}"


@pytest.mark.slow
def test_record_raw_csi_10_min(node_a, node_b, results, record_property):
    """Saves 10 min of raw CSI for tuning with tools/replay (artifact only, never in git)."""
    _calibrated(node_a, node_b)
    node_b.send("test raw on")
    node_b.expect(r"test: raw on", timeout=2)
    out = node_b.read_for(600)
    node_b.send("test raw off")
    rows = [line.rstrip("\r") for line in out.splitlines() if line.startswith("CSV,raw,")]
    path = results / f"raw-{datetime.date.today():%Y-%m-%d}.csv"
    path.write_text("\n".join(rows) + "\n", encoding="ascii", errors="replace")
    record_property("raw_rows", len(rows))
    assert len(rows) >= 95 * 600 * 0.9, f"only {len(rows)} raw rows in 10 min"
