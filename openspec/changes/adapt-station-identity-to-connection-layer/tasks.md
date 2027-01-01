# Tasks

## 1. Port to the connection layer

- [x] 1.1 Move `src/Identity` from `ConfigManager` to `ConfigStore` and remove `ConfigManager.cpp`; verify no reference is left with `git grep "ConfigManager::" -- tinyGS`.
- [x] 1.2 Sign from the main loop and leave requests from the `esp-mqtt` task; verify by review that `sign` is only reached from `MQTT_Client::loop()`, the serial console and the radio queue.
- [x] 1.3 Create the client again after CONNACK 4 or 5 with the password of `MqttPassword`; verify by review that network failures do not reach that path.
- [x] 1.4 Erase the stored passwords in `ConfigStore::resetAllConfig`; verify by review of `ConfigStore.cpp`.
- [x] 1.5 Keep one log lock, return copies from `getLog` and adapt the web console; verify by review of `Logger.cpp` and `WebServer.cpp`.
- [x] 1.6 Save the registration ticket and remove the secrets from the log in `mqttAutoconf`; verify by review of `tinyGS.ino`.
- [x] 1.7 Update the buffer size in `doc/mqtt-commands.md`; verify it no longer names `MQTT_MAX_PACKET_SIZE`.

## 2. Checks on the computer

- [x] 2.1 Run `test/host/password_store_test.cpp`; verify it ends with `all passed`.
- [x] 2.2 Run `test/host/station_auth_test.cpp` against mbedTLS 3.6.2; verify it ends with `all passed`.
- [x] 2.3 Build `ESP32`, `ESP32-C3`, `ESP32-S3` and `ESP32-C6`; verify the four report `SUCCESS` and fit in the partition.

## 3. Checks on hardware against the test server

- [ ] 3.1 Connect a station and ask for `status` while it receives packets; verify the server accepts every signature and the key becomes trusted.
- [ ] 3.2 Send `nmc`, activate the password in the server and restart the station; verify it reconnects with the new password both times.
- [ ] 3.3 Make the server refuse every stored password; verify the station recovers the active one without restarting.
- [ ] 3.4 Repeat 3.1 on a board in Ethernet-only mode; verify WiFi is started when the key is created.
- [ ] 3.5 Record the minimum free memory and the free stack of the loop task during 3.1 to 3.3; verify there are no resets.
