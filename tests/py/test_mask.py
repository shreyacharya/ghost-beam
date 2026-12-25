"""hil/conftest.py mask(): what the rig uploads must carry no secrets and no foreign MACs.
Plain pytest, no hardware."""
import importlib.util
from pathlib import Path

import pytest

pytest.importorskip("serial")  # hil/conftest.py opens the boards with pyserial

_SPEC = importlib.util.spec_from_file_location("hil_conftest", Path(__file__).parents[2] / "hil" / "conftest.py")
hil = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(hil)


def test_access_point_mac_masked_lower_case():
    assert hil.mask("bssid = aa:bb:cc:dd:ee:f0 ch 6", []) == "bssid = **:**:**:**:**:** ch 6"


def test_access_point_mac_masked_upper_case():
    assert hil.mask("AP AA:BB:CC:DD:EE:F1,", []) == "AP **:**:**:**:**:**,"


def test_board_mac_kept():
    assert hil.mask("peer 02:57:54:00:00:0b", []) == "peer 02:57:54:00:00:0b"
    assert hil.mask("peer 02:57:54:00:00:0A", []) == "peer 02:57:54:00:00:0A"


def test_secrets_masked():
    assert hil.mask("connecting to RigNet pw hunter2", ["RigNet", "hunter2"]) == "connecting to *** pw ***"


def test_every_mac_on_a_line_masked():
    line = "a=aa:bb:cc:00:00:01 b=02:57:54:00:00:0a c=aa:bb:cc:00:00:02"
    assert hil.mask(line, []) == "a=**:**:**:**:**:** b=02:57:54:00:00:0a c=**:**:**:**:**:**"
