# Proposal

## Why

The project pins RadioLib to the G4Lile0 fork commit `3b1d917`, which is an upstream RadioLib snapshot from 2026-10-25 still versioned as 7.8.1 and 332 commits behind the official 8.0.0 release. It contains no G4Lile0-specific patches, and keeping the old pin blocks upstream fixes and leaves the radio code tied to APIs removed in RadioLib 8.0.0.

## What Changes

- Replace the `platformio.ini` dependency on `G4Lile0/RadioLib` with the official `jgromes/RadioLib @ 8.0.0` release.
- Update the compile-time RadioLib version guard in `tinyGS/tinyGS.ino` to accept 8.0.0.
- Migrate the radio abstraction and direct RadioLib calls to the 8.0 API: configuration structs for `begin()`/`beginFSK()`, integer frequency/bandwidth/bitrate units, TCXO voltage enumeration, generic IRQ action methods, and chip-specific differences (LR1121/LR2021, OOK handling).
- **BREAKING (internal):** remove or refactor the legacy raw `PhysicalLayer*` radio paths in `Radio.cpp` that rely on the removed APIs and uninitialized state.
- Preserve all externally observable behavior: supported radios, board templates, modem configuration fields, LoRa/FSK/OOK reception, frequency/Doppler tuning, satellite switching, radio auto-detection, and remote radio commands.
- No changes to configuration fields, NVS/EEPROM layout, web UI, MQTT protocol, or migration logic.

## Capabilities

### New Capabilities

None. This is an internal dependency and API migration with no intended change to externally observable behavior, so the change sets `skip_specs: true`.

### Modified Capabilities

None.

## Impact

- Dependencies: RadioLib 7.8.1 pre-release snapshot (G4Lile0 URL) -> official RadioLib 8.0.0.
- Code: `platformio.ini`, `tinyGS/tinyGS.ino`, `tinyGS/src/Radio/RadioHal.hpp`, `tinyGS/src/Radio/RadioHal.cpp`, `tinyGS/src/Radio/Radio.cpp`, `tinyGS/src/Radio/Radio.h`, `tinyGS/src/Network/ConfigStore.cpp` (current `refactor/connection-layer` layout; equivalent radio and config probe paths on `beta`).
- Firmware must be rebuilt and validated on supported ESP32 targets and real radio hardware; configuration compatibility remains unchanged.
