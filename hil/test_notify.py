"""Task 8: phone notifications, end to end on the rig. node-b joins the rig Wi-Fi with the
settings flashed into NVS "gbcfg" and posts to the Pi's own ntfy (plain http://); the test
reads the topic back from that ntfy server. The phone app itself is a user step.
"""
import json
import time
import urllib.request

import pytest

from conftest import rig_env

ENV = rig_env()
pytestmark = pytest.mark.skipif(not ENV.get("HIL_NTFY_URL") or not ENV.get("HIL_NTFY_TOPIC"),
                                reason="no rig ntfy settings")
EXIT_DELAY = 30.0


def notices(since: float) -> list:
    """Titles posted to the rig topic since a unix time, oldest first."""
    url = f"{ENV['HIL_NTFY_URL'].rstrip('/')}/{ENV['HIL_NTFY_TOPIC']}/json?poll=1&since={int(since)}"
    with urllib.request.urlopen(url, timeout=5) as r:
        msgs = [json.loads(line) for line in r.read().decode().splitlines() if line.strip()]
    return [m.get("title", "") for m in msgs if m.get("event") == "message" and m.get("time", 0) >= since]


def wait_notice(title: str, since: float, timeout: float) -> float:
    """Seconds from `since` until the notice shows up at ntfy; fails after timeout."""
    end = time.time() + timeout
    while time.time() < end:
        if title in notices(since):
            return time.time() - since
        time.sleep(0.5)
    raise AssertionError(f"no '{title}' notice within {timeout} s; got {notices(since)}")


def wait_ready(node_b) -> None:
    """Call after `wifi: connected` has matched. A join slower than the firmware's 15 s wait prints
    `node-b ready` first, behind expect's cursor, so look there before waiting for it."""
    if not node_b.seen(r"node-b ready"):
        node_b.expect(r"node-b ready", timeout=10)


def boot_b(node_b) -> bool:
    node_b.reset()
    armed = node_b.expect(r"boot: armed=([01])", timeout=5).group(1) == "1"
    node_b.expect(r"wifi: connected ch=\d+", timeout=20)
    wait_ready(node_b)
    return armed


def press(node_b) -> str:
    node_b.read_for(0.1)
    node_b.press_boot(200)
    return node_b.expect(r"arm: ([A-Z_]+)", timeout=2).group(1)


@pytest.fixture
def ready(node_a, node_b):
    """node-a running, node-b on Wi-Fi, disarmed and calibrated; disarmed again afterwards."""
    node_a.hold_reset(False)
    node_a.reset()
    t0 = time.time()
    if boot_b(node_b):
        assert press(node_b) == "DISARMED"
    node_b.expect(r"event: CALIBRATION_DONE", timeout=120)
    yield t0
    node_b.send("test notify-fail off")
    node_a.hold_reset(False)
    if boot_b(node_b):
        assert press(node_b) == "DISARMED"


def test_boot_sends_sensor_started(node_b, ready, record_property):
    record_property("sensor_started_s", round(wait_notice("Sensor started", ready - 1, 30), 1))
    node_b.read_for(1)                       # the log line follows the server's reply
    # The fixture's CALIBRATION_DONE wait has usually moved the cursor past this line already.
    assert node_b.seen(r"notify: sent Sensor started"), "ntfy has the notice but node-b did not log it"


def test_reset_joins_wifi_quickly(node_b, record_property):
    """An access point that still holds node-b from before a reset refuses the first auth: the
    fast join retries must get node-b on Wi-Fi well within the 15 s wait, every time."""
    joins = []
    for _ in range(3):
        t0 = time.monotonic()
        node_b.reset()
        node_b.expect(r"wifi: connected ch=\d+", timeout=20)
        joins.append(round(time.monotonic() - t0, 1))
        wait_ready(node_b)
    record_property("wifi_join_max_s", max(joins))
    assert max(joins) <= 12, f"seconds from reset to wifi: connected: {joins}"


def test_armed_crossing_one_notice_per_30s(node_b, ready, record_property):
    assert press(node_b) == "EXIT_DELAY_STARTED"
    node_b.expect(r"arm: ARMED", timeout=EXIT_DELAY + 2)
    node_b.read_for(1)
    t0 = time.time()
    node_b.send("test perturb 600")
    node_b.expect(r"event: CROSSING", timeout=1)
    latency = wait_notice("Doorway crossing", t0 - 1, 5)
    record_property("crossing_notice_s", round(latency, 2))
    node_b.read_for(3)                       # past the detector's 2 s cooldown
    node_b.send("test perturb 600")
    node_b.expect(r"event: CROSSING", timeout=1)
    node_b.read_for(6)
    got = notices(t0 - 1)
    assert got.count("Doorway crossing") == 1, f"second crossing within 30 s was notified: {got}"
    assert press(node_b) == "DISARMED"


def test_disarmed_crossing_no_notice(node_b, ready):
    t0 = time.time()
    node_b.send("test perturb 600")
    node_b.expect(r"event: CROSSING", timeout=1)
    node_b.read_for(6)
    assert "Doorway crossing" not in notices(t0 - 1)


def test_link_loss_long_notified_short_silent(node_a, node_b, ready, record_property):
    t0 = time.time()
    node_a.hold_reset(True)
    node_b.expect(r"event: LINK_LOST", timeout=4)
    wait_notice("Link lost", t0, 15)
    node_b.read_for(1)
    node_a.hold_reset(False)
    node_b.expect(r"event: LINK_RESTORED", timeout=5)
    wait_notice("Link restored", t0, 10)
    node_b.expect(r"event: CALIBRATION_DONE", timeout=120)

    t1 = time.time()
    node_a.hold_reset(True)
    node_b.expect(r"event: LINK_LOST", timeout=4)
    node_b.read_for(3)                       # 5 s in total without node-a
    node_a.hold_reset(False)
    node_b.expect(r"event: LINK_RESTORED", timeout=5)
    node_b.read_for(12)
    got = notices(t1)
    assert "Link lost" not in got and "Link restored" not in got, f"a 5 s loss was notified: {got}"


def test_wifi_reconnect_does_not_blind_detector(node_b, ready):
    """A dropped router link and the reconnect scan 30 s later must not look like node-a going
    away: no LINK_LOST, no recalibration, and crossings are still seen afterwards."""
    node_b.read_for(1)
    node_b.send("test wifi-drop")
    node_b.expect(r"test: wifi-drop", timeout=2)
    start = len(node_b.text)
    node_b.expect(r"wifi: connected ch=\d+", timeout=45)
    window = node_b.text[start:node_b.cursor]
    assert "event: LINK_LOST" not in window, "the Wi-Fi reconnect scan was reported as a link loss"
    assert "event: CALIBRATION_DONE" not in window, "the detector recalibrated over a Wi-Fi reconnect"
    node_b.read_for(1)
    node_b.send("test perturb 600")
    node_b.expect(r"event: CROSSING", timeout=1)


def test_unreachable_server_fails_detector_keeps_running(node_b, ready):
    node_b.send("test notify-fail on")
    node_b.expect(r"test: notify-fail on", timeout=1)
    assert press(node_b) == "EXIT_DELAY_STARTED"
    assert press(node_b) == "DISARMED"       # "Disarmed" is notified at once
    node_b.read_for(1)
    node_b.send("test perturb 600")
    node_b.expect(r"event: CROSSING", timeout=1)  # detection goes on while sending fails
    node_b.expect(r"notify: failed Disarmed", timeout=25)
