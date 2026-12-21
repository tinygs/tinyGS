# Tasks

## 1. Dependency and Version Guard

- [ ] 1.1 Replace the `G4Lile0/RadioLib` git dependency in `platformio.ini` with `jgromes/RadioLib @ 8.0.0`; verify `pio pkg list -e ESP32` resolves RadioLib 8.0.0 and `tinyGS/.pio` (or project `.pio`) contains the 8.0.0 sources.
- [ ] 1.2 Update the RadioLib version guard in `tinyGS/tinyGS.ino` to require 8.0.0 (`MAJOR=0x08`, `MINOR=0x00`, `PATCH=0x00`, `EXTRA=0x00`); verify `pio run -e ESP32` no longer emits the wrong-version `#error`.

## 2. Radio Abstraction Migration

- [ ] 2.1 Add explicit integer-unit conversion helpers and `L_TCXO_V` to `RadioLibTCXOVoltage_t` mapping in `RadioHal`; verify helper test/compile and check a known conversion such as 436.7013 MHz -> 436701300 Hz.
- [ ] 2.2 Migrate `RadioHal.hpp` and `RadioHal.cpp` to RadioLib 8.0: `ConfigLoRa_t`/`ConfigFSK_t` begin overloads, TCXO as radio property, `setIrqAction`/`clearIrqAction`, LR1121/LR2021 GFSK and frequency-error fallbacks, OOK setup and CRC/gain signature changes; verify the `RadioHal.cpp.o` compile succeeds with no errors.
- [ ] 2.3 Update `ConfigStore::probeRadio` to use RadioLib 8.0 `begin(ConfigLoRa_t{})` and TCXO configuration per chip; verify `ConfigStore.cpp.o` compiles and, on hardware, board detection logs still report the connected radio as OK.

## 3. Direct Radio Call Sites

- [ ] 3.1 Migrate `Radio.cpp`/`Radio.h`: default/no-argument `begin` path, `beginFSK` call, frequency calls using Hz units, and `remote_freq`/`remote_begin_lora`/`remote_begin_fsk` to go through `radioHal` instead of direct `PhysicalLayer* lora` casts; verify `Radio.cpp.o` compiles and `grep` finds no remaining old API calls (`setPacketReceivedAction`, raw `lora` casts).
- [ ] 3.2 Verify runtime behavior on hardware: initialise radio, listen to Norbi at 436.7013 MHz, receive a packet, switch satellite/tune Doppler, and exercise FSK/OOK if hardware supports it; record observed serial logs in a text file.
- [ ] 3.3 Verify remote radio commands (`remote_freq`, `remote_begin_lora`, `remote_begin_fsk`) use the expected units and preserve JSON payload semantics; confirm via code review and a software/target test or hardware console check.

## 4. Full Build and Regression Checks

- [ ] 4.1 Build all supported PlatformIO environments (`ESP32`, `ESP32-S3`, `ESP32-S3-USB`, `ESP32-C3`, `ESP32-C6`, `ESP32-LILYGO_SX1280`) and verify every environment reports `SUCCESS`.
- [ ] 4.2 Compare firmware sizes against the previous build and verify there are no partition-size errors; record sizes in the change notes.
- [ ] 4.3 Smoke-test configuration and connectivity regressions: boot, web configuration page, NVS config load/migration, MQTT connection and serial console; verify behavior is unchanged.
- [ ] 4.4 Record final validation results and any compile-only limitations for LR1121/LR2021/FSK/OOK in the change notes.

## Workflow follow-up

- Archive the change after implementation and validation are complete.
- Verify the archived result with `openspec show upgrade-radiolib-8 --type change --json`.
