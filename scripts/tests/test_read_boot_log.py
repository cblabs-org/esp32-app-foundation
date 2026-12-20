"""
ESP32 App Foundation (c) 2026 CB Labs

https://github.com/cblabs-org/esp32-app-foundation

SPDX-License-Identifier: Apache-2.0

Module: scripts/tests/test_read_boot_log.py
Description: pytest suite for scripts/read_boot_log.py.

    Run: python3.13 -m pytest scripts/tests/test_read_boot_log.py
"""

from __future__ import annotations

import builtins
import os
import sys
import types

import pytest

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, SCRIPTS)

import read_boot_log as rbl  # noqa: E402


class FakeSerialException(Exception):
    """Stand-in for serial.SerialException."""


class FakeSerial:
    """Records serial lifecycle, property assignments, and DTR/RTS calls."""

    def __init__(self, events: list[tuple], lines: list[bytes] | None = None, open_error=None):
        self._events = events
        self._lines = list(lines or [])
        self._open_error = open_error
        self._dtr = None
        self._rts = None
        self.port = None
        self.baudrate = None
        self.timeout = None
        self.entered = False
        self.exited = False

    @property
    def dtr(self):
        return self._dtr

    @dtr.setter
    def dtr(self, value: bool):
        self._dtr = value
        self._events.append(("dtr", value))

    @property
    def rts(self):
        return self._rts

    @rts.setter
    def rts(self, value: bool):
        self._rts = value
        self._events.append(("rts", value))

    def setDTR(self, value: bool):
        self._events.append(("setDTR", value))

    def setRTS(self, value: bool):
        self._events.append(("setRTS", value))

    def open(self):
        self._events.append(("open",))
        if self._open_error is not None:
            raise self._open_error

    def readline(self) -> bytes:
        if self._lines:
            return self._lines.pop(0)
        return b""

    def __enter__(self):
        self.entered = True
        return self

    def __exit__(self, exc_type, exc, tb):
        self.exited = True
        return False


def _make_fake_serial_module(
    events: list[tuple],
    lines: list[bytes] | None = None,
    ctor_error=None,
    open_error=None,
):
    instances: list[FakeSerial] = []

    def serial_factory(*args, **kwargs):
        if args or kwargs:
            if ctor_error is not None:
                raise ctor_error
            ser = FakeSerial(events, lines=lines)
            ser.port = args[0] if len(args) > 0 else kwargs.get("port")
            ser.baudrate = args[1] if len(args) > 1 else kwargs.get("baudrate")
            ser.timeout = kwargs.get("timeout")
        else:
            ser = FakeSerial(events, lines=lines, open_error=open_error)
        instances.append(ser)
        return ser

    mod = types.ModuleType("serial")
    mod.Serial = serial_factory
    mod.SerialException = FakeSerialException
    return mod, instances


def _patch_clock_for_lines(monkeypatch, line_count: int):
    """Advance fake time so the read loop runs `line_count` times."""
    calls = iter([100.0] + [100.0 + i * 0.1 for i in range(line_count)] + [200.0])
    monkeypatch.setattr(rbl.time, "time", lambda: next(calls, 200.0))


@pytest.mark.parametrize(
    ("port", "expected"),
    [
        ("/dev/cu.usbserial-5AA70033491", "classic"),
        ("/dev/cu.wchusbserial1410", "classic"),
        ("/dev/cu.USBSERIAL-ABC", "classic"),
        ("/dev/ttyUSB0", "classic"),
        ("/dev/TTYUSB1", "classic"),
        ("/dev/cu.usbmodem1101", "usb-cdc"),
        ("COM3", "usb-cdc"),
        ("/dev/ttyACM0", "usb-cdc"),
    ],
)
def test_detect_reset_mode(port, expected):
    assert rbl.detect_reset_mode(port) == expected


@pytest.mark.parametrize(
    "argv",
    [
        ["/dev/cu.usbserial-5AA70033491", "--seconds", "0"],
        ["/dev/cu.usbmodem1101", "--reset", "classic", "--seconds", "0"],
    ],
)
def test_classic_reset_sequence(monkeypatch, argv):
    events: list[tuple] = []
    fake_serial, instances = _make_fake_serial_module(events)
    monkeypatch.setitem(sys.modules, "serial", fake_serial)
    monkeypatch.setattr(rbl.time, "sleep", lambda s: events.append(("sleep", s)))
    monkeypatch.setattr(rbl.time, "time", lambda: 100.0)

    rc = rbl.main(argv)

    assert rc == 0
    assert len(instances) == 1
    ser = instances[0]
    assert ser.port == argv[0]
    assert ser.baudrate == 115200
    assert ser.timeout == 1
    assert ser.entered and ser.exited
    assert events == [
        ("dtr", False),
        ("rts", False),
        ("open",),
        ("dtr", False),
        ("rts", True),
        ("sleep", 0.2),
        ("rts", False),
    ]
    assert ("dtr", True) not in events
    assert all(e[0] not in ("setDTR", "setRTS") for e in events)


@pytest.mark.parametrize(
    "argv",
    [
        ["/dev/cu.usbmodem1101", "--seconds", "0"],
        ["/dev/cu.usbserial-5AA70033491", "--reset", "usb-cdc", "--seconds", "0"],
    ],
)
def test_usb_cdc_reset_sequence(monkeypatch, argv):
    events: list[tuple] = []
    fake_serial, instances = _make_fake_serial_module(events)
    monkeypatch.setitem(sys.modules, "serial", fake_serial)
    monkeypatch.setattr(rbl.time, "sleep", lambda s: events.append(("sleep", s)))
    monkeypatch.setattr(rbl.time, "time", lambda: 100.0)

    rc = rbl.main(argv)

    assert rc == 0
    assert len(instances) == 1
    ser = instances[0]
    assert ser.port == argv[0]
    assert ser.baudrate == 115200
    assert ser.timeout == 1
    assert ser.entered and ser.exited
    assert events == [
        ("setDTR", False),
        ("setRTS", True),
        ("sleep", 0.1),
        ("setDTR", True),
        ("setRTS", False),
        ("sleep", 0.1),
    ]


def test_none_reset_mode_overrides_usbserial_without_toggling(monkeypatch):
    events: list[tuple] = []
    fake_serial, instances = _make_fake_serial_module(events)
    monkeypatch.setitem(sys.modules, "serial", fake_serial)
    monkeypatch.setattr(rbl.time, "sleep", lambda s: events.append(("sleep", s)))
    monkeypatch.setattr(rbl.time, "time", lambda: 100.0)

    rc = rbl.main(["/dev/cu.usbserial-5AA70033491", "--reset", "none", "--seconds", "0"])

    assert rc == 0
    assert len(instances) == 1
    assert instances[0].entered and instances[0].exited
    assert events == []


def test_reset_target_rejects_unknown_mode():
    ser = FakeSerial([])
    with pytest.raises(ValueError, match="Unsupported reset mode"):
        rbl.reset_target(ser, "bogus")


@pytest.mark.parametrize("exc_cls", [ImportError, ModuleNotFoundError])
def test_missing_pyserial_prints_install_hint(monkeypatch, capsys, exc_cls):
    monkeypatch.delitem(sys.modules, "serial", raising=False)
    real_import = builtins.__import__

    def fake_import(name, globals=None, locals=None, fromlist=(), level=0):
        if name == "serial":
            raise exc_cls("No module named 'serial'")
        return real_import(name, globals, locals, fromlist, level)

    monkeypatch.setattr(builtins, "__import__", fake_import)

    rc = rbl.main(["/dev/cu.usbserial-5AA70033491"])
    captured = capsys.readouterr()

    assert rc == 1
    assert "pip install pyserial" in captured.err


def test_serial_exception_on_classic_open(monkeypatch, capsys):
    events: list[tuple] = []
    fake_serial, _ = _make_fake_serial_module(
        events,
        open_error=FakeSerialException("permission denied"),
    )
    monkeypatch.setitem(sys.modules, "serial", fake_serial)

    rc = rbl.main(["/dev/cu.usbserial-5AA70033491", "--reset", "classic"])
    captured = capsys.readouterr()

    assert rc == 1
    assert "permission denied" in captured.err


def test_serial_exception_on_usb_cdc_constructor(monkeypatch, capsys):
    events: list[tuple] = []
    fake_serial, _ = _make_fake_serial_module(
        events,
        ctor_error=FakeSerialException("device busy"),
    )
    monkeypatch.setitem(sys.modules, "serial", fake_serial)

    rc = rbl.main(["/dev/cu.usbmodem1101", "--reset", "usb-cdc"])
    captured = capsys.readouterr()

    assert rc == 1
    assert "device busy" in captured.err


def test_boot_log_decoding_replaces_invalid_utf8(monkeypatch, capsys):
    events: list[tuple] = []
    fake_serial, _ = _make_fake_serial_module(
        events,
        lines=[b"rst:0x1 (POWERON_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)\n", b"bad:\xff\xfe\n"],
    )
    monkeypatch.setitem(sys.modules, "serial", fake_serial)
    monkeypatch.setattr(rbl.time, "sleep", lambda s: events.append(("sleep", s)))
    _patch_clock_for_lines(monkeypatch, line_count=2)

    rc = rbl.main(["/dev/cu.usbserial-5AA70033491", "--seconds", "1"])
    captured = capsys.readouterr()

    assert rc == 0
    assert captured.out == (
        "rst:0x1 (POWERON_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)\n"
        "bad:\ufffd\ufffd\n"
    )


def test_help_works_without_pyserial(monkeypatch, capsys):
    monkeypatch.delitem(sys.modules, "serial", raising=False)
    real_import = builtins.__import__

    def fake_import(name, globals=None, locals=None, fromlist=(), level=0):
        if name == "serial":
            raise ModuleNotFoundError("No module named 'serial'")
        return real_import(name, globals, locals, fromlist, level)

    monkeypatch.setattr(builtins, "__import__", fake_import)

    with pytest.raises(SystemExit) as exc:
        rbl.main(["--help"])
    captured = capsys.readouterr()

    assert exc.value.code == 0
    assert "--reset" in captured.out
    assert "classic" in captured.out
    assert "usb-cdc" in captured.out
    assert "none" in captured.out
