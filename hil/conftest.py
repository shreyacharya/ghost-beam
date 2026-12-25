"""HIL fixtures for the ghost-beam rig: a Raspberry Pi with both ESP32 boards on USB.

Board control goes through the USB-serial lines (bench-verified on both boards):
RTS pulls EN low (reset / hold in reset), DTR alone pulls IO0 low (BOOT button).
"""
import csv
import json
import os
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import pytest
import serial

PORTS = {"node-a": "/dev/gb-node-a", "node-b": "/dev/gb-node-b"}
RIG_ENV = Path("/etc/ghost-beam-hil.env")  # root:hil 640, never copied into results
NVS_OFFSET, NVS_SIZE = "0x9000", "0x6000"  # partitions_singleapp_large.csv


def rig_env() -> dict:
    """Rig settings (Wi-Fi, local ntfy). Empty when the file is not there (e.g. on a PC)."""
    env = {}
    try:
        for line in RIG_ENV.read_text().splitlines():
            if "=" in line and not line.lstrip().startswith("#"):
                k, v = line.split("=", 1)
                env[k.strip()] = v.strip().strip('"').strip("'")
    except OSError:
        pass
    return env


def _secrets() -> list:
    env = rig_env()
    keys = ("HIL_WIFI_SSID", "HIL_WIFI_PASS", "HIL_NTFY_TOPIC", "HIL_WIFI_BSSID")
    return [v for v in (env.get(k) for k in keys) if v]


# Any MAC address except the boards' own fixed ones (02:57:54:...): access points around the
# rig (an office) show up in IDF driver lines and must not reach uploaded logs.
_MAC = re.compile(r"\b(?!02:57:54:)[0-9A-Fa-f]{2}(?::[0-9A-Fa-f]{2}){5}\b")


def mask(text: str, secrets: list) -> str:
    for s in secrets:
        text = text.replace(s, "***")
    return _MAC.sub("**:**:**:**:**:**", text)
BAUD = 921600  # matches CONFIG_ESP_CONSOLE_UART_BAUDRATE


def pytest_addoption(parser):
    parser.addoption("--fw", default="fw", help="folder holding fw-node-a/ and fw-node-b/")
    parser.addoption("--no-flash", action="store_true", help="test the firmware already on the boards")
    parser.addoption("--results", default="hil-results", help="folder for logs")


def _opt(name):
    # esptool 5 spells options with dashes; flasher_args.json still uses underscores.
    return name.replace("_", "-") if name.startswith("--") else name


def flash(role: str, fwdir: Path, log: Path) -> None:
    args = json.loads((fwdir / "flasher_args.json").read_text())
    extra = args["extra_esptool_args"]
    cmd = [sys.executable, "-m", "esptool", "--chip", extra["chip"], "--port", PORTS[role],
           "--baud", "460800", "--before", extra["before"].replace("_", "-"),
           "--after", extra["after"].replace("_", "-"), "write-flash"]
    cmd += [_opt(a) for a in args["write_flash_args"]]
    for offset, path in sorted(args["flash_files"].items(), key=lambda kv: int(kv[0], 16)):
        cmd += [offset, str(fwdir / path)]
    run = subprocess.run(cmd, capture_output=True, text=True)
    log.write_text(mask(" ".join(cmd) + "\n" + run.stdout + run.stderr, _secrets()))
    assert run.returncode == 0, f"flashing {role} failed (exit {run.returncode}), see {log}"


def flash_settings(log: Path) -> bool:
    """Write node-b's NVS "gbcfg" (Wi-Fi + rig ntfy) from the rig env. The image holds secrets,
    so it lives in a private temp dir that is deleted at once; nothing reaches the logs."""
    env = rig_env()
    if not env.get("HIL_WIFI_SSID") or not env.get("HIL_NTFY_TOPIC"):
        log.write_text("no rig Wi-Fi settings: node-b runs LED-only\n")
        return False
    with tempfile.TemporaryDirectory() as tmp:
        src, img = Path(tmp) / "gbcfg.csv", Path(tmp) / "gbcfg.bin"
        with open(src, "w", newline="") as f:
            w = csv.writer(f)
            w.writerow(["key", "type", "encoding", "value"])
            w.writerow(["gbcfg", "namespace", "", ""])
            w.writerow(["ssid", "data", "string", env["HIL_WIFI_SSID"]])
            w.writerow(["pass", "data", "string", env.get("HIL_WIFI_PASS", "")])
            w.writerow(["server", "data", "string", env.get("HIL_NTFY_URL", "")])
            w.writerow(["topic", "data", "string", env["HIL_NTFY_TOPIC"]])
            if env.get("HIL_WIFI_BSSID"):
                w.writerow(["bssid", "data", "string", env["HIL_WIFI_BSSID"]])
        os.chmod(src, 0o600)
        gen = subprocess.run([sys.executable, "-m", "esp_idf_nvs_partition_gen", "generate", str(src), str(img),
                              NVS_SIZE], capture_output=True, text=True)
        assert gen.returncode == 0, f"NVS image failed: {mask(gen.stderr[-400:], _secrets())}"
        cmd = [sys.executable, "-m", "esptool", "--chip", "esp32", "--port", PORTS["node-b"], "--baud", "460800",
               "write-flash", NVS_OFFSET, str(img)]
        run = subprocess.run(cmd, capture_output=True, text=True)
    log.write_text(mask(" ".join(cmd[:-1]) + " <gbcfg image>\n" + run.stdout + run.stderr, _secrets()))
    assert run.returncode == 0, f"flashing node-b settings failed (exit {run.returncode}), see {log}"
    return True


class Board:
    """One board's serial port: read with expect(), control EN/IO0 through RTS/DTR."""

    def __init__(self, role: str, log: Path):
        self.role = role
        self.ser = serial.Serial(PORTS[role], BAUD, timeout=0.05)
        self.ser.dtr = False
        self.ser.rts = False
        self.log = open(log, "a", encoding="utf-8", errors="replace")
        self.text = ""
        self.cursor = 0
        self.partial = ""  # an unfinished line, held back until it can be masked whole
        self.secrets = _secrets()

    def _pump(self) -> None:
        data = self.ser.read(4096)
        if data:
            self.partial += data.decode(errors="replace")
            cut = self.partial.rfind("\n") + 1
            if cut:
                s = mask(self.partial[:cut], self.secrets)
                self.partial = self.partial[cut:]
                self.text += s
                self.log.write(s)
                self.log.flush()

    def reset(self) -> None:
        """Pulse EN low; output from before the reset is dropped."""
        self.ser.rts = True
        time.sleep(0.1)
        self.ser.reset_input_buffer()
        self.text, self.cursor, self.partial = "", 0, ""
        self.ser.rts = False

    def hold_reset(self, on: bool) -> None:
        """Keep the board in reset (powered but stopped) while on is True."""
        self.ser.rts = on

    def press_boot(self, ms: int) -> None:
        """Hold the BOOT button (IO0 low) for ms milliseconds."""
        self.ser.dtr = True
        time.sleep(ms / 1000)
        self.ser.dtr = False

    def expect(self, pattern: str, timeout: float) -> re.Match:
        """Wait for pattern in output not yet matched; fail with the recent output."""
        rx = re.compile(pattern)
        end = time.monotonic() + timeout
        while True:
            m = rx.search(self.text, self.cursor)
            if m:
                self.cursor = m.end()
                return m
            if time.monotonic() > end:
                raise AssertionError(f"{self.role}: /{pattern}/ not seen within {timeout} s; "
                                     f"recent output:\n{self.text[-800:]}")
            self._pump()

    def seen(self, pattern: str) -> bool:
        """True if pattern is anywhere in the output since the last reset, before or after the cursor."""
        self._pump()
        return re.search(pattern, self.text) is not None

    def read_for(self, seconds: float) -> str:
        """Collect output for a fixed time; returns only what arrived in that time."""
        start = len(self.text)
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self._pump()
        self.cursor = len(self.text)
        return self.text[start:]

    def send(self, line: str) -> None:
        """Type a console line into the board (test hooks, e.g. `test perturb 600`)."""
        self.ser.write((line + "\n").encode())
        self.ser.flush()

    def close(self) -> None:
        self.ser.close()
        self.log.close()


@pytest.fixture(scope="session")
def results(pytestconfig) -> Path:
    d = Path(pytestconfig.getoption("--results"))
    d.mkdir(parents=True, exist_ok=True)
    return d


@pytest.fixture(scope="session")
def flashed(pytestconfig, results) -> None:
    """Flash both boards once per run from the CI artifacts (skipped with --no-flash)."""
    if pytestconfig.getoption("--no-flash"):
        return
    fw = Path(pytestconfig.getoption("--fw"))
    for role in PORTS:
        flash(role, fw / f"fw-{role}", results / f"flash-{role}.log")
    flash_settings(results / "flash-node-b-settings.log")


@pytest.fixture(scope="session")
def node_a(flashed, results):
    board = Board("node-a", results / "node-a.log")
    yield board
    board.close()


@pytest.fixture(scope="session")
def node_b(flashed, results):
    board = Board("node-b", results / "node-b.log")
    yield board
    board.close()
