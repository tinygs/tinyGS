/*
  StationIdentity.h - Own key of the station and its registration

  Copyright (C) 2020 -2021 @G4lile0, @gmag12 and @dev_4m1g0

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

#ifndef STATION_IDENTITY_H
#define STATION_IDENTITY_H

#include <Arduino.h>
#include <atomic>
#include "ServerKey.h"

// The key lives in its own NVS namespace, not in the configuration: a firmware without it ignores
// the namespace, and erasing the configuration keeps the identity of the board.
class StationIdentity
{
public:
  static StationIdentity &getInstance()
  {
    static StationIdentity instance;
    return instance;
  }
  static constexpr bool isEnabled() { return STATION_IDENTITY_ENABLED; }

  // Loads the key, or creates it the first time. Call it in every connection, with the WiFi on: the hardware
  // random number generator needs the radio.
  void begin();
  // Appends the authentication fields to a JSON object. Leaves it as it was if there is no key.
  bool sign(String &json, const char *topic);
  // Registers the key, and checks once a day that the server still trusts it. Call it only while connected to MQTT:
  // the server compares the address of both connections. True when the server has just accepted the key.
  bool loop();
  // One-time proof received with the credentials: the owner has just added this station.
  void saveTicket(const char *ticket);
  // The server does not know the key of this station: register it again soon, without waiting for the daily check.
  void requestRegistration();

  bool isReady() const { return ready; }
  bool isBusy() const { return running; }
  uint32_t getBootCount() const { return bootCount; }
  // Whether this key id is the one of the server key of this firmware
  bool isServerKey(const char *id);
  // Decrypts a password that the server sent to this station. The output has dataLength - SEAL_LENGTH bytes.
  bool decryptPassword(const char *user, uint32_t version, const uint8_t *salt, const uint8_t *iv, const uint8_t *data,
                       size_t dataLength, uint8_t *output);
  // HTTPS request to the server API. It blocks: call it from a task. Returns the HTTP code, negative if it failed.
  static int post(const char *path, const String &body, String &answer);

private:
  enum Outcome : int { OUTCOME_NONE = 0, OUTCOME_TRUSTED = 1, OUTCOME_PENDING = 2 }; // otherwise, the HTTP code

  StationIdentity() {}
  bool loadKey();
  String owner();
  bool buildRegistration(String &body);
  bool startRegistration();
  void finishRegistration(int result);
  static bool readPrivateKey(uint8_t *privateKey);
  static void registrationTask(void *body);
  static int postRegistration(const String &body);

  bool started = false;
  bool ready = false;
  bool registered = false;
  String registeredOwner;
  uint8_t publicKey[StationAuth::PUBLIC_KEY_LENGTH];
  uint8_t authKey[StationAuth::AUTH_KEY_LENGTH];
  char keyId[StationAuth::KEY_ID_SIZE] = "";
  uint32_t bootCount = 0;
  uint32_t messageCount = 0;

  std::atomic<bool> running{false};
  std::atomic<int> outcome{OUTCOME_NONE};
  unsigned long lastAttempt = 0;
  unsigned long waitTime = 0;
};

#endif
