"""Shared options for the clock test-suite.

  --port      serial port of the board                (default COM7; sessions reset it through RTS)
  --ble-name  prefix of the advertised Bluetooth name (default "Marea")
"""
import json
import re
import time

import pytest


def pytest_addoption(parser):
    parser.addoption("--port", default="COM7")
    parser.addoption("--ble-name", default="Marea")


# User settings the tests may touch (settings.c keys). Saved before the run, restored after it.
USER_SETTINGS = ("fx", "fxoff", "fxoff2", "auto", "spd", "bri", "h24", "secs", "non", "nst", "nen", "nbr", "aon", "wks", "chue")


def _console(port, cmds=(), want_status=False, wait=180):
    """Opens the serial console without resetting the board (opening COM7 does not reset the S3),
    sends cmds and, if asked, returns the status JSON. None if the port is busy or missing. A board
    that is rebooting (a test just switched modes) gets up to `wait` seconds to answer."""
    import serial
    end = time.monotonic() + wait
    while True:
        try:
            s = serial.Serial(port, 115200, timeout=0.2)
            break
        except serial.SerialException:
            if time.monotonic() > end:
                return None
            time.sleep(1)
    try:
        s.dtr = False
        s.rts = False
        for c in cmds:
            s.write((c + "\n").encode())
            time.sleep(0.05)
        if not want_status:
            time.sleep(0.5)
            return None
        text, ask = "", 0.0
        while time.monotonic() < end:
            if time.monotonic() > ask:  # ask again now and then: a booting board misses the first ones
                s.write(b"status\n")
                ask = time.monotonic() + 3
            text += s.read(4096).decode("utf-8", "replace")
            m = re.search(r"status (\{.*\})\r?\n", text)
            if m:
                return json.loads(m.group(1))
        return None
    finally:
        s.close()


@pytest.fixture(scope="session", autouse=True)
def keep_user_settings(request):
    """The clock is in daily use: whatever the tests change, put the owner's settings back."""
    port = request.config.getoption("--port")
    try:
        before = _console(port, want_status=True, wait=8)
    except Exception:
        before = None  # no board on the serial port (e.g. a unit-test run): nothing to restore
    yield
    if not before:
        return
    now = _console(port, want_status=True)
    if not now:
        print("\n!! Could not restore the clock's settings: no answer on the serial console")
        return
    cmds = [f"{k} {before[k]}" for k in USER_SETTINGS if k in before and now.get(k) != before[k]]
    if cmds:
        _console(port, cmds)
        print(f"\nRestored the clock's settings: {', '.join(cmds)}")


@pytest.fixture(scope="session")
def serial_port(request):
    return request.config.getoption("--port")


@pytest.fixture(scope="session")
def ble_name(request):
    return request.config.getoption("--ble-name")
