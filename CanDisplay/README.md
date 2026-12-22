# CanDisplay

`CanDisplay` is the beginning of the ESP32-S3 display receiver codebase.

The decoder core is hardware-independent C99, with a C++ compatibility API for the host preview.

## What Lives Here

| Path | Purpose |
| --- | --- |
| `include/candisplay/` | Display-side frame and telemetry types. |
| `include/candisplay/candisplay_decode.h`, `src/candisplay_decode.c` | Portable C99 decoder and fixed-point telemetry API. |
| `src/can_decoder.cpp` | C++ compatibility adapter. |
| `tests/candisplay_decode_test.c`, `tests/can_decoder_test.cpp` | C core and C++ compatibility decoder tests. |
| `tests/can_contract_test.cpp` | Host integration test for the YAML encoder and both display decoders, built with CanSim. |
| `CMakeLists.txt` | Display-side library, test target, warnings, and format check. |

## Current API

- `candisplay::CanFrameView` describes a received standard CAN frame.
- `candisplay::TelemetryState` holds the latest decoded dashboard values.
- `candisplay::decodeCanFrame()` decodes the simulator's current CAN IDs.

The C API in `include/candisplay/candisplay_decode.h` decodes fixed-point values according to `../CanSim/config/can-signals.yaml`. It validates frame identifiers, DLC, and signal ranges before updating state. Errors leave state unchanged. The C++ API converts fixed-point values at its boundary and preserves unrelated fields.

## Intended ESP32 Flow

```text
ESP32-S3 TWAI receive
      |
CanDisplayFrame
      |
candisplay_decode_frame()
      |
CanDisplayTelemetryState
      |
display renderer
```

ESP32-specific code should stay thin: receive TWAI frames, convert them to `CanDisplayFrame`, update `CanDisplayTelemetryState`, then render the state on the display. The existing C++ API remains available for host compatibility.

## Build And Test

From the repository root:

```bash
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build -R candisplay --output-on-failure
```

## Next Steps

- Add an ESP32 adapter that maps TWAI frames to `CanDisplayFrame`.
- Add a display model or renderer interface that consumes `CanDisplayTelemetryState`.
- Once the exact display is known, add the matching display driver integration.
