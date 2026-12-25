"""Task 7: arm/disarm button with exit delay, arming kept across a reset, link-lost and
obstruction events. The BOOT button is pressed through DTR; node-a is stopped by holding it
in reset; an obstruction is faked with a long `test perturb`.

Arming lives in NVS, which flashing does not erase: every test leaves node-b disarmed.
"""
import re
import time

import pytest

EXIT_DELAY = 30.0


def boot_b(node_b) -> bool:
    """Reset node-b; returns the stored arming state it reports."""
    node_b.reset()
    m = node_b.expect(r"boot: armed=([01])", timeout=5)
    node_b.expect(r"node-b ready", timeout=25)  # after Wi-Fi; the button is polled from here on
    return m.group(1) == "1"


def press(node_b) -> str:
    node_b.read_for(0.1)
    node_b.press_boot(200)
    return node_b.expect(r"arm: ([A-Z_]+)", timeout=2).group(1)


@pytest.fixture
def disarmed(node_a, node_b):
    """node-a running, node-b booted disarmed and calibrated; disarmed again afterwards."""
    node_a.hold_reset(False)
    node_a.reset()
    if boot_b(node_b):
        assert press(node_b) == "DISARMED"
    node_b.expect(r"event: CALIBRATION_DONE", timeout=120)
    yield
    node_a.hold_reset(False)
    if boot_b(node_b):
        assert press(node_b) == "DISARMED"


def test_arm_exit_delay_then_disarm(node_b, disarmed, record_property):
    assert press(node_b) == "EXIT_DELAY_STARTED"
    t0 = time.monotonic()
    node_b.expect(r"arm: ARMED", timeout=EXIT_DELAY + 2)
    delay = time.monotonic() - t0
    record_property("exit_delay_s", round(delay, 2))
    assert EXIT_DELAY - 0.5 <= delay <= EXIT_DELAY + 1.0, f"armed {delay:.2f} s after the press"
    assert re.search(r"^CSV,det,.*,1\r?$", node_b.read_for(1), re.M), "CSV armed column not 1 when armed"
    assert press(node_b) == "DISARMED"


def test_armed_survives_reset(node_b, disarmed):
    assert press(node_b) == "EXIT_DELAY_STARTED"
    node_b.expect(r"arm: ARMED", timeout=EXIT_DELAY + 2)
    assert boot_b(node_b), "arming lost across a reset"
    assert press(node_b) == "DISARMED"
    assert not boot_b(node_b), "disarming lost across a reset"


def test_link_lost_and_restored(node_a, node_b, disarmed, record_property):
    node_b.read_for(0.5)
    node_a.hold_reset(True)
    t0 = time.monotonic()
    node_b.expect(r"event: LINK_LOST", timeout=4)
    lost = time.monotonic() - t0
    record_property("link_lost_after_s", round(lost, 2))
    assert lost <= 2.1 + 0.2, f"LINK_LOST {lost:.2f} s after node-a stopped (2.1 s + serial margin)"
    node_b.read_for(1)
    node_a.hold_reset(False)
    node_b.expect(r"event: LINK_RESTORED", timeout=5)
    # a few seconds without node-a on the same channel: the baseline is kept, no recalibration
    after = node_b.read_for(3)
    assert "event: CALIBRATION_DONE" not in after, "a short link loss threw the baseline away"
    assert re.search(r"^CSV,det,.*,IDLE,[01]\r?$", after, re.M), "detector not IDLE after a short link loss"


def test_obstruction_and_cleared(node_b, disarmed, record_property):
    node_b.send("test perturb 35000")
    node_b.expect(r"test: perturb 35000", timeout=1)
    t0 = time.monotonic()
    node_b.expect(r"event: CROSSING", timeout=1)
    node_b.expect(r"event: OBSTRUCTION\b", timeout=32)
    record_property("obstruction_after_s", round(time.monotonic() - t0, 1))
    node_b.expect(r"event: OBSTRUCTION_CLEARED", timeout=8)


def test_long_press_relearns_without_arming(node_b, disarmed, record_property):
    """Holding BOOT 3 s re-learns the empty doorway and leaves arming alone."""
    node_b.read_for(0.1)
    start = len(node_b.text)
    node_b.ser.dtr = True                    # hold BOOT; keep reading so no output is lost
    try:
        t0 = time.monotonic()
        node_b.expect(r"button: re-learn", timeout=5)
        held = time.monotonic() - t0
    finally:
        node_b.ser.dtr = False
    record_property("relearn_after_s", round(held, 2))
    assert 2.9 <= held <= 3.6, f"re-learn after {held:.2f} s of holding"
    node_b.expect(r"CSV,det,[^\n]*,CALIBRATING,0", timeout=2)
    node_b.expect(r"event: CALIBRATION_DONE", timeout=120)
    assert "arm: " not in node_b.text[start:], "a long press changed the arming state"
