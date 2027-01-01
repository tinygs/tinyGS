/*
  MqttPassword.h - Change of the MQTT password without intervention of the owner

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

#ifndef MQTT_PASSWORD_H
#define MQTT_PASSWORD_H

#include <Arduino.h>
#include <atomic>
#include "PasswordStore.h"

// Receives the next password through MQTT (cmnd/nmc), changes to it when the server refuses the current one and, if
// it refuses both, asks for the active one through HTTPS (POST /v3/nmc). All but the request runs in the main loop.
class MqttPassword : private PasswordStore::Storage
{
public:
  static MqttPassword &getInstance()
  {
    static MqttPassword instance;
    return instance;
  }

  const char *get();
  void accepted();
  // True if the next connection will use another stored password
  bool rejected();
  // Recovery when the server refuses all the passwords. True when it has just got the active one: connect at once.
  bool loop(bool connected);
  // Asking for the password: do not connect nor restart meanwhile
  bool isBusy() const { return running; }

  // Copies the command and returns at once: it comes from the MQTT callback
  void receive(const uint8_t *payload, size_t length);
  // Handles the copied command. True if there is an answer to publish, still not signed.
  bool process(String &answer);
  // Adds the versions to a JSON object
  void addVersions(String &json);
  // Erases the stored passwords, along with the configuration
  void erase();

private:
  enum Code : int { CODE_OK = 0, CODE_MALFORMED = 1, CODE_OTHER_SERVER_KEY = 2, CODE_NOT_DECRYPTED = 3, CODE_NOT_SAVED = 4 };
  struct Request
  {
    String body;
    String answer;
    int status = 0;
  };

  MqttPassword() : store(*this) {}
  static String versions(uint32_t active, bool next, uint32_t other);
  int open(const char *text, size_t length, bool anyVersion, uint32_t &version, char *password);
  bool startRecovery(uint32_t now, uint32_t boot);
  bool finishRecovery();
  static void recoveryTask(void *request);

  const char *user() override;
  const char *activePassword() override;
  bool saveActivePassword(const char *password) override;
  bool load(PasswordStore::Record &record) override;
  bool save(const PasswordStore::Record &record) override;

  PasswordStore store;
  String command;
  unsigned long lastCommand = 0;

  Request request;
  std::atomic<bool> running{false};
  bool requested = false;
  bool scheduled = false;
  unsigned long scheduledAt = 0;
  unsigned long recoveryDelay = 0;
};

#endif
