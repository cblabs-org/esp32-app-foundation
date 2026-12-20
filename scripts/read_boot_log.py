#!/usr/bin/env python3
"""Reset an ESP32 over its USB-serial DTR/RTS lines and print the boot log.

Usage:
    python3 scripts/read_boot_log.py /dev/cu.usbmodem1101 [--baud 115200] [--seconds 15] [--reset {classic,usb-cdc,none}]

Reset mode defaults to auto-detection by port name:
    - Ports containing ``usbserial``, ``wchusbserial``, or ``ttyusb`` (e.g. ``/dev/ttyUSB*``) -> ``classic`` (CP210x/CH340)
    - All other ports (including ``usbmodem``) -> ``usb-cdc``

Diagnostic helper for when the PlatformIO MCP serial tools are unavailable.
Do not run it while another tool holds the port.
"""
import argparse
import sys
import time


def detect_reset_mode(port: str) -> str:
    """Choose the default reset sequence based on the serial port name."""
    port_lower = port.lower()
    if "usbserial" in port_lower or "wchusbserial" in port_lower or "ttyusb" in port_lower:
        return "classic"
    return "usb-cdc"


def open_serial(serial_mod, port: str, baud: int, reset_mode: str):
    """Open the serial port, keeping DTR/RTS deasserted before open for classic bridges."""
    if reset_mode == "classic":
        ser = serial_mod.Serial()
        ser.port = port
        ser.baudrate = baud
        ser.timeout = 1
        ser.dtr = False
        ser.rts = False
        ser.open()
        return ser
    return serial_mod.Serial(port, baud, timeout=1)


def reset_target(ser, reset_mode: str) -> None:
    """Reset the attached ESP32 using the selected DTR/RTS strategy."""
    if reset_mode == "classic":
        # Classic CP210x/CH340 two-transistor auto-reset: EN low (RTS=True), IO0 high (DTR=False)
        ser.dtr = False
        ser.rts = True
        time.sleep(0.2)
        ser.rts = False  # release EN -> SPI_FAST_FLASH_BOOT
    elif reset_mode == "usb-cdc":
        # Toggle DTR/RTS to reset the ESP32 (EN low, then release with IO0 high)
        ser.setDTR(False)
        ser.setRTS(True)
        time.sleep(0.1)
        ser.setDTR(True)
        ser.setRTS(False)
        time.sleep(0.1)
    elif reset_mode == "none":
        return
    else:
        raise ValueError(f"Unsupported reset mode: {reset_mode!r}")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("port", help="Serial port, e.g. /dev/cu.usbmodem1101 or COM3")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    parser.add_argument("--seconds", type=float, default=15, help="How long to capture (default: 15)")
    parser.add_argument(
        "--reset",
        choices=("classic", "usb-cdc", "none"),
        default=None,
        help="Reset sequence to run on connect (default: auto-detect from port name)",
    )
    args = parser.parse_args(argv)

    try:
        import serial
    except ImportError:
        print(
            "Error: pyserial is required to read serial boot logs. "
            "Install it with: pip install pyserial",
            file=sys.stderr,
        )
        return 1

    reset_mode = args.reset or detect_reset_mode(args.port)

    try:
        ser = open_serial(serial, args.port, args.baud, reset_mode)
    except serial.SerialException as e:
        print(f"Error: {e}", file=sys.stderr)
        return 1

    with ser:
        reset_target(ser, reset_mode)

        deadline = time.time() + args.seconds
        while time.time() < deadline:
            line = ser.readline()
            if line:
                print(line.decode("utf-8", errors="replace"), end="")
    return 0


if __name__ == "__main__":
    sys.exit(main())
