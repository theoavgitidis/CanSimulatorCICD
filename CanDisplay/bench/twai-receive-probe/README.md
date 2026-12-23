# TWAI receive bench probe

This standalone ESP-IDF 5.4.4 test fixture checks a short, isolated Classic CAN bench bus. It is not production firmware and is outside the portable production MISRA scope. It does not use the display decoder. The ESP32-S3 TWAI controller runs at 500 kbit/s in **normal active mode**: it acknowledges valid frames, but this application does not transmit CAN data frames. Never connect this fixture to a vehicle bus.

## Wiring

With power off, connect the ESP32-S3 N16R8 and Waveshare SN65HVD230 module: 3V3 to VCC, GND to GND, GPIO4 to CAN TX (CTX/TXD), and GPIO5 to CAN RX (CRX/RXD). Connect CANH to CANH and CANL to CANL on the DSD TECH SH-C31A USB-CAN adapter, and provide a common ground. Verify the module is in high-speed mode and check its onboard termination. Use exactly one 120-ohm terminator at each physical end; with power off, CANH to CANL should measure approximately 60 ohms. Confirm adapter wiring and termination before powering the isolated bench.

## Build and observe

Install and activate ESP-IDF 5.4.4, then from this directory run:

```sh
idf.py -B /tmp/twai-receive-probe-build -D SDKCONFIG=/tmp/twai-receive-probe-build/sdkconfig -D IDF_TARGET=esp32s3 build
idf.py -B /tmp/twai-receive-probe-build -p PORT flash monitor
```

Replace `PORT` with the ESP32 UART/download serial port. Use a suitable temporary build path on the host. The defaults select 16 MB flash and UART0 at 115200 baud.

For the ESP32-S3 native USB Serial/JTAG console instead, use a separate build directory and explicitly select its defaults:

```sh
idf.py -B /tmp/twai-receive-probe-usb-build -D SDKCONFIG=/tmp/twai-receive-probe-usb-build/sdkconfig -D SDKCONFIG_DEFAULTS=sdkconfig.defaults.usb-jtag -D IDF_TARGET=esp32s3 build
idf.py -B /tmp/twai-receive-probe-usb-build -p PORT flash monitor
```

Here `PORT` is the native USB Serial/JTAG port. Both builds select 16 MB flash. Flashing replaces the existing application; preserve it first if needed. Configure the USB-CAN sender for 500 kbit/s Classic CAN. Once started, the serial output includes `READY mode=normal bitrate=500000 tx=4 rx=5`. Each received standard data frame produces one line, for example `RX id=100 dlc=3 data=01 02 FF`. Extended, remote and invalid-length frames produce `SKIP` lines. After five consecutive one-second receive timeouts while the controller is running, the same `READY` line repeats; any received frame resets that interval. Abnormal controller state or receive errors are reported. This fixture does not automatically recover a bus-off controller.

## Windows physical CAN verification

Use only on an isolated bench with the probe flashed, the wiring above confirmed, and a single gs_usb adapter connected. Install the original SH-C31A firmware's WinUSB driver for its `1D50:606F` interface. From the repository root in PowerShell, create a Python environment, install the optional pinned bench dependencies, and run the actual Windows-built CanSim executable:

```powershell
py -3 -m venv .venv-bench
.\.venv-bench\Scripts\python.exe -m pip install -r CanDisplay\bench\twai-receive-probe\requirements-windows.txt
.\.venv-bench\Scripts\python.exe CanDisplay\bench\twai-receive-probe\verify_windows_can.py --simulator "C:\path\to\cansim.exe" --repo (Get-Location).Path --port COM7
```

Replace the executable path and port for the bench. Keep this optional environment outside the repository if preferred. The verifier checks the adapter identity, waits for `READY`, sends one simulator-generated frame at a time, and requires the corresponding ESP32 serial line to match before continuing. It fails on mismatches and timeouts. It loads the packaged libusb DLL locally and does not change the system PATH. Stop other programs using the adapter or serial port first.

## Observed bench result

On 2026-12-23, the separate raw-frame probe received all five actual CanSim frames byte-for-byte over a 500 kbit/s Classic CAN bench: ESP32-S3 N16R8, Waveshare SN65HVD230 on GPIO4/GPIO5, and DSD TECH SH-C31A with original `canable2 gs_usb` firmware revision `0000` using WinUSB. Wiring was user-confirmed. The module's onboard 120-ohm termination and adapter's R120 switch were configured on; no resistance measurement was recorded.

```text
100 10 27 32 00 00 00 00 00
101 B8 0B 5A 00 00 00 00 00
102 4B EC 04 00 00 00 00 00
103 04 00 00 00 00 00 00 00
700 01 20 04 00 00 00 00 00
```

This confirms the raw receive path for these frames. Integrating the portable decoder into ESP32 firmware is a later Phase 5 task.
