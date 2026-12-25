"""HIL fixtures for the ghost-beam rig: a Raspberry Pi with both ESP32 boards on USB.

Board control goes through the USB-serial lines (bench-verified on both boards):
RTS pulls EN low (reset / hold in reset), DTR alone pulls IO0 low (BOOT button).
"""
import json
import re
import subprocess
import sys
import time
from pathlib import Path

import pytest
import serial

PORTS = {"node-a": "/dev/gb-node-a", "node-b": "/dev/gb-node-b"}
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
    log.write_text(" ".join(cmd) + "\n" + run.stdout + run.stderr)
    assert run.returncode == 0, f"flashing {role} failed (exit {run.returncode}), see {log}"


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

    def _pump(self) -> None:
        data = self.ser.read(4096)
        if data:
            s = data.decode(errors="replace")
            self.text += s
            self.log.write(s)
            self.log.flush()

    def reset(self) -> None:
        """Pulse EN low; output from before the reset is dropped."""
        self.ser.rts = True
        time.sleep(0.1)
        self.ser.reset_input_buffer()
        self.text, self.cursor = "", 0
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
