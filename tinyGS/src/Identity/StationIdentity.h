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

  // Loads the key, or creates it the first time. Call it with the WiFi on: the hardware
  // random number generator needs the radio.
  void begin();
  // Appends the authentication fields to a JSON object. Leaves it as it was if there is no key.
  bool sign(String &json, const char *topic);
  // Registers the key if the server does not trust it yet. Call it only while connected to MQTT:
  // the server compares the address of both connections.
  void loop();
  // One-time proof received with the credentials: the owner has just added this station.
  void saveTicket(const char *ticket);

private:
  enum Outcome : int { OUTCOME_NONE = 0, OUTCOME_TRUSTED = 1, OUTCOME_PENDING = 2 }; // otherwise, the HTTP code

  StationIdentity() {}
  bool loadKey();
  String owner();
  bool buildRegistration(String &body);
  bool startRegistration();
  void finishRegistration(int result);
  static void registrationTask(void *body);
  static int postRegistration(const String &body);

  bool started = false;
  bool ready = false;
  bool registered = false;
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
