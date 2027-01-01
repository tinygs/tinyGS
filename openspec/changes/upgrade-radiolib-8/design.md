# Design

## Context

See `proposal.md` for motivation. The current radio code wraps RadioLib in `IRadioHal`/`RadioHal` with platform-specific specializations and also calls RadioLib directly for radio probing (`ConfigStore::probeRadio`) and legacy remote configuration (`Radio::remote_freq`, `remote_begin_lora`, `remote_begin_fsk`).

RadioLib 8.0.0 introduces breaking changes that compile-fail the current code in five files: removed multi-argument `begin()`/`beginFSK()` overloads and no-argument `begin()`, integer-based frequency/bandwidth/bitrate configuration, TCXO voltage as an enum member, generic `setIrqAction()`/`clearIrqAction()` replacing packet-specific callbacks, removed LR1121 `getFrequencyError()`, and chip-specific config/GFSK methods. The pinned G4Lile0 commit is an unmodified upstream snapshot, so there are no fork-specific patches to preserve.

## Goals / Non-Goals

**Goals:**

- Build with official RadioLib 8.0.0 on every supported PlatformIO environment.
- Keep the existing `IRadioHal` boundary stable so `Radio.cpp` logic and modem configuration behavior stay unchanged.
- Preserve radio behavior for all supported chips (SX1278, SX1276, SX1268, SX1262, SX1280, LR1121, LR2021), including LoRa, FSK, OOK, LDRO, IQ inversion, CRC, sync word, preamble, gain, power and TCXO settings.
- Keep configuration format, NVS/EEPROM persistence, web UI, MQTT protocol and radio auto-detection behavior unchanged.

**Non-Goals:**

- Adopting new RadioLib 8.x features (SSDV, Reed-Solomon FEC, LoRaWAN changes, RadioBoards, new modems).
- Changing board definitions, pin mappings or configuration fields.
- Redesigning the radio subsystem or replacing `RadioHal` with a different architecture.
- Adding radio hardware not already present in the board table.

## Decisions

1. **Dependency pin.** Use PlatformIO registry dependency `jgromes/RadioLib @ 8.0.0` in `platformio.ini` instead of a git URL. Rationale: immutable official release, reproducible resolution, and no fork maintenance. Alternative considered: git tag URL, but the registry package is simpler and already supported by PlatformIO.

2. **Keep `IRadioHal` signatures in MHz/kHz/bps and convert inside `RadioHal`.** The wrapper currently receives floats from `Radio.cpp` and board/modem data. Construct `ConfigLoRa_t`/`ConfigFSK_t` inside each specialization and convert with explicit rounding helpers to integer Hz/bps (`RADIOLIB_UNIT_MEGA_FLT`, `RADIOLIB_UNIT_KILO_FLT` or `lroundf`). Rationale: avoids touching every caller and prevents the silent float-to-`uint32_t` truncation that would otherwise set e.g. 436.7 MHz to 436 Hz. Alternative considered: expose integer units throughout `Radio.cpp`, which spreads the change but may be cleaner later; defer to avoid broad churn.

3. **Centralize unit and TCXO helpers.** Add small helpers in `RadioHal` for frequency Hz, bandwidth Hz, bitrate/Hz values and mapping `board.L_TCXO_V` to `RadioLibTCXOVoltage_t` (`0` -> `VoltageNone`, nearest supported enum value otherwise; warn if a non-standard value is approximated). Set `radio->tcxoVoltage` before `begin()`, and `radio->useRegulatorLDO` before `beginFSK()` on SX126x. Rationale: one conversion rule, testable, avoids per-chip drift.

4. **Generic IRQ API.** Rename `setPacketReceivedAction`/`clearPacketReceivedAction` to `setIrqAction`/`clearIrqAction` in `IRadioHal`, `RadioHal` and direct `Radio.cpp` calls. Preserve `Radio::setFlag` as the ISR callback and keep rising-edge default behavior. Rationale: direct mapping to RadioLib 8.0, no behavioral change.

5. **Replace no-argument `begin()` calls.** In `RadioHal`, implement the no-argument helper using a default `ConfigLoRa_t` (or remove the branch in `Radio::begin()` when frequency is zero by initializing with default config). In `ConfigStore::probeRadio`, call `r.begin(ConfigLoRa_t{})` (and set TCXO before for SX126x/LR11x0 chips) so probing exercises the same chip handshake without requiring a configured frequency. Rationale: 8.0 requires a config object; probing must keep auto-detection working.

6. **Chip-specific adaptations.**
   - SX126x/SX127x/SX128x: use `ConfigLoRa_t` / `ConfigFSK_t`; SX127x OOK enabled after `beginFSK` via `setOOK()` instead of the removed `enableOOK` argument.
   - LR1121: use `begin(const ConfigLoRa_t&)` / `beginGFSK(const ConfigFSK_t&)`; since 8.0 has no `getFrequencyError()` for LR11x0, return `0.0f` (no Doppler correction) like the existing LR2021 fallback, and log/leave a comment for future restoration if upstream exposes an equivalent stat.
   - LR2021: use `ConfigLoRa_t`, `beginGFSK(const ConfigFSK_t&)`, keep `irqDioNum = 8` and the existing gain fallback.
   - `setRxBoostedGainMode`/`setGain`/`setCRC`/`setWhitening`: verify per-chip signature differences (notably LR2021 gain level and LR11x0/LR2021 32-bit CRC parameters) and adapt wrappers without changing effective register settings for existing configurations.
   - `getFrequencyError()` returns `int32_t` Hz in 8.0; keep `IRadioHal` returning `float` for compatibility, converting at the wrapper boundary.

7. **Retire legacy raw `PhysicalLayer* lora` paths.** Refactor `Radio::remote_freq`, `remote_begin_lora` and `remote_begin_fsk` to go through `radioHal` and the new config structs; convert remote frequency input from MHz to Hz at the wrapper/call boundary. Rationale: the raw pointer is never initialized and the direct casts use removed APIs; keeping them would leave dead, broken paths. Preserve the existing JSON payload semantics and status updates.

8. **Keep version guard strict.** Update `tinyGS/tinyGS.ino` to require exactly 8.0.0 (`RADIOLIB_VERSION_MAJOR/MINOR/PATCH/EXTRA`), matching the project's current practice.

## Risks / Trade-offs

- **Silent unit conversion bugs** (float MHz passed to integer Hz APIs) → add explicit conversion helpers and check logs/results for a known frequency (e.g. Norbi 436.7013 MHz) during validation.
- **TCXO voltage rounding** for non-enum board values → map to nearest supported voltage and log a warning; verify boards using TCXO (SX1268/SX1262/LR1121/LR2021) initialize correctly.
- **LR1121 Doppler/CRC regression** because `getFrequencyError()` is unavailable and CRC types changed → document fallback, verify CRC settings and satellite tuning on LR1121 if hardware is available; otherwise compile-check only and report limitation.
- **Legacy remote commands behavior** may change if payload semantics are altered → keep JSON fields and units at the API boundary unchanged; test remote LoRa/FSK begin and frequency commands.
- **Binary size/flash impact** from RadioLib 8.0.0 → compare build size per environment and ensure partition limits are respected.
- **Scope creep** from RadioLib 8.x cleanup → limit changes to API adaptation required to compile and preserve behavior.

## Migration Plan

1. Update `platformio.ini` to `jgromes/RadioLib @ 8.0.0` and the version guard in `tinyGS/tinyGS.ino`.
2. Adapt `RadioHal.hpp`/`RadioHal.cpp` (config structs, TCXO, IRQ rename, chip-specific methods) and compile the ESP32 environment to clear wrapper errors.
3. Adapt `ConfigStore::probeRadio` and `Radio.cpp` (`begin`, `remote_*`, frequency calls, IRQ calls) and recompile.
4. Fix any remaining compile errors/warnings across all PlatformIO envs.
5. Run hardware smoke tests on available board: boot, radio init, tune to Norbi 436.7013 MHz, receive packet, switch satellite/Doppler update, test remote frequency/mode commands if accessible.
6. Rollback: revert the dependency pin and the API adaptation commits together; no config/NVS migration is involved, so downgrade is just reflashing the previous firmware.

## Open Questions

None blocking. Hardware availability for LR1121/LR2021/FSK/OOK validation may determine whether those paths are runtime-tested or compile-tested only.
