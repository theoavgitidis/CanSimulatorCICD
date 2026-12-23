"""Verify simulator frames on an isolated Windows CAN bench."""

import argparse
import os
import re
import subprocess
import sys
import time

EXPECTED_IDS = [0x100, 0x101, 0x102, 0x103, 0x700]
READY = "READY mode=normal bitrate=500000 tx=4 rx=5"
RX_LINE = re.compile(r"RX id=([0-9A-F]{3}) dlc=(\d+) data=(.*)")


def parse_simulator_output(output):
    frames = []
    for line in output.splitlines():
        match = re.fullmatch(r"0x([0-9A-Fa-f]+) \[(\d+)\] (.*)", line.strip())
        if match is None:
            raise ValueError(f"Unexpected simulator output: {line}")
        identifier, length = int(match[1], 16), int(match[2])
        try:
            payload = bytes.fromhex(match[3])
        except ValueError as error:
            raise ValueError(f"Invalid simulator payload: {line}") from error
        if identifier > 0x7FF or length != 8 or len(payload) != 8:
            raise ValueError(f"Unexpected simulator frame: {line}")
        frames.append((identifier, payload))
    if [identifier for identifier, _ in frames] != EXPECTED_IDS:
        raise ValueError("Simulator did not generate the expected five IDs in order")
    return frames


def simulator_frames(executable, repository):
    result = subprocess.run(
        [str(executable), "--scenario", "cruise", "--speed", "100", "--throttle", "50",
         "--brake", "false", "--rpm", "3000", "--engine-temp", "90", "--fuel", "75",
         "--battery", "12.6", "--gear", "3", "--dtc", "0x0420", "--frames", "1",
         "--output", "console"],
        cwd=repository, check=True, capture_output=True, text=True,
    )
    return parse_simulator_output(result.stdout)


def read_line(port):
    return port.readline().decode("utf-8", errors="replace").strip()


def run_bench(args):
    if os.name != "nt":
        raise RuntimeError("This verifier requires Windows")
    frames = simulator_frames(args.simulator, args.repo)

    import libusb_package
    import serial
    import usb.core
    import usb.util
    from gs_usb.gs_usb import GsUsb

    # Initialise PyUSB's cached backend with the packaged DLL before python-can scans.
    with os.add_dll_directory(str(libusb_package.get_library_path().parent)):
        backend = libusb_package.get_libusb1_backend()
        if backend is None:
            raise RuntimeError("Unable to load packaged libusb backend")
        import can

        devices = list(usb.core.find(find_all=True, custom_match=GsUsb.is_gs_usb_device,
                                     backend=backend) or [])
        try:
            if len(devices) != 1:
                raise RuntimeError("Expected exactly one connected gs_usb adapter")
            device = devices[0]
            if (device.idVendor != 0x1D50 or device.idProduct != 0x606F or
                    device.product != "canable2 gs_usb" or device.bcdDevice != 0):
                raise RuntimeError("Unexpected SH-C31A firmware identity")
        finally:
            for device in devices:
                usb.util.dispose_resources(device)

        port = serial.Serial(port=None, baudrate=115200, timeout=0.2)
        port.dtr = False
        port.rts = False
        port.port = args.port
        try:
            port.open()
            port.reset_input_buffer()
            deadline = time.monotonic() + 15
            while time.monotonic() < deadline:
                line = read_line(port)
                if line:
                    print(f"ESP32: {line}", flush=True)
                if line == READY:
                    break
            else:
                raise RuntimeError("ESP32 did not announce readiness; no frames sent")

            with can.Bus(interface="gs_usb", channel=0, bitrate=500000) as bus:
                for identifier, payload in frames:
                    print(f"CanSim TX id={identifier:03X} dlc=8 data={payload.hex(' ').upper()}",
                          flush=True)
                    bus.send(can.Message(arbitration_id=identifier, is_extended_id=False,
                                         data=payload), timeout=3)
                    deadline = time.monotonic() + 3
                    while time.monotonic() < deadline:
                        line = read_line(port)
                        if line:
                            print(f"ESP32: {line}", flush=True)
                        if line.startswith("RX "):
                            match = RX_LINE.fullmatch(line)
                            if match is None:
                                raise RuntimeError(f"Malformed received frame: {line}")
                            try:
                                received = (int(match[1], 16), int(match[2]), bytes.fromhex(match[3]))
                            except ValueError as error:
                                raise RuntimeError(f"Malformed received frame: {line}") from error
                            if received != (identifier, len(payload), payload):
                                raise RuntimeError(f"Unexpected received frame: {line}")
                            break
                        if line.startswith(("ERROR ", "STATUS ", "SKIP ")):
                            raise RuntimeError(f"Probe reported: {line}")
                    else:
                        raise RuntimeError(f"Physical receipt of CAN ID {identifier:03X} timed out")
            print("PASS: all five simulator-generated frames were received byte-for-byte by the ESP32")
        finally:
            port.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--simulator", required=True, help="Absolute path to cansim.exe")
    parser.add_argument("--repo", required=True, help="Absolute path to repository root")
    parser.add_argument("--port", required=True, help="ESP32 native USB serial port, e.g. COM7")
    args = parser.parse_args()
    try:
        run_bench(args)
    except (Exception, KeyboardInterrupt) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
