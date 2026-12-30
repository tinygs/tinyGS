# Proposal

## Why

`feat/station-key-request` signs the MQTT messages with a key of the station and lets the server rotate the MQTT password. It was written for `PubSubClient` and `ConfigManager`, which this branch replaced with `esp-mqtt` and `ConfigStore`, so a textual merge would neither compile nor keep the signed messages in order.

## What Changes

- Bring the station identity and the MQTT password rotation to the connection layer of this branch, with the same protocol towards the server.
- Send every signed message from the main loop; the `esp-mqtt` task only leaves requests.
- Create the MQTT client again after a refused password, instead of letting `esp-mqtt` insist with the same one.
- Store the promoted password in `ConfigStore`, and erase the stored passwords along with the configuration.
- Read the web console log as a copy taken under the log lock.
- Stop writing passwords and the credentials answer to the log during the automatic configuration.
- Remove `ConfigManager.cpp`, which the merge would bring back.
- Set the firmware version to 2612302, the one of the merged branch.

## Capabilities

### New Capabilities

- `station-identity`: key of the station, signature of its messages and registration in the server.
- `mqtt-password-rotation`: reception, activation and recovery of the MQTT password.

### Modified Capabilities

None. The `set_password` requirements in `mqtt-remote-commands` do not change.

## Impact

- Code: `tinyGS/src/Identity`, `tinyGS/src/Mqtt`, `tinyGS/src/Logger`, `tinyGS/src/Network/ConfigStore.cpp`, `tinyGS/src/Network/WebServer.cpp`, `tinyGS/src/OTA`, `tinyGS/tinyGS.ino`.
- Server: no change; same topics, fields and HTTPS endpoints.
- Flash and memory: more code, and a second TLS connection for some seconds during a registration or a recovery.
- Conflicts with `upgrade-radiolib-8` are not expected: that change works on the radio code.
