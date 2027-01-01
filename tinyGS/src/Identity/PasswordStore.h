/*
  PasswordStore.h - Active and next MQTT passwords of the station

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

#ifndef PASSWORD_STORE_H
#define PASSWORD_STORE_H

#include <stddef.h>
#include <stdint.h>

// Decides which MQTT password to use. It has no Arduino code, so it can be tested on a computer: see test/host.
//
// The active password stays in the configuration, where the web console and older firmware look for it. The other
// one, the next or the previous, is in a single record along with the versions: flash writes it whole or not at all.
class PasswordStore
{
public:
  static constexpr size_t TEXT_SIZE = 31; // same limit as the configuration, with the terminator
  static constexpr size_t MIN_LENGTH = 8;

  struct Slot
  {
    uint32_t version; // 0: unknown
    char password[TEXT_SIZE];
  };
  struct Record
  {
    uint32_t format;
    char user[TEXT_SIZE];
    Slot active; // copy of the configuration, to notice when somebody changes it
    Slot other;  // empty password: there is none
    uint32_t recoveryTime;
    uint32_t recoveryBoot;
  };

  class Storage
  {
  public:
    virtual ~Storage() {}
    virtual const char *user() = 0;
    virtual const char *activePassword() = 0;
    virtual bool saveActivePassword(const char *password) = 0;
    virtual bool load(Record &record) = 0;
    virtual bool save(const Record &record) = 0;
  };

  enum Result { STORED, ALREADY_STORED, OLD_VERSION, NOT_SAVED };

  explicit PasswordStore(Storage &storage) : storage(storage) {}

  // Password for the next connection
  const char *password();
  // The server refused the password. Network failures do not count. True if there is another one left to try.
  bool rejected();
  // Connected: if it was with the other password, it becomes the active one. True if it did.
  bool accepted();

  // Whether a password with this version is worth decrypting
  Result check(uint32_t version);
  // Keeps the next password without using it
  Result offer(uint32_t version, const char *password);

  // True when every password has been refused twice and the last recovery was over an hour ago.
  // now: seconds since 1970, or 0 if the clock is not set; then the boots are used instead.
  bool needsRecovery(uint32_t now, uint32_t boot);
  // Call it before the request: the board may restart before the answer. False: do not send it.
  bool recoveryStarted(uint32_t now, uint32_t boot);
  // The active password according to the server, to be tried in the next connection
  Result recovered(uint32_t version, const char *password);

  uint32_t activeVersion();
  uint32_t otherVersion();
  bool hasNext(); // the other password is newer than the active one
  void forget();  // after erasing the record

private:
  void sync();
  bool update(const Record &changed);
  void restartAttempts();

  Storage &storage;
  Record record = {};
  bool loaded = false;
  bool useOther = false;
  uint8_t activeRejections = 0;
  uint8_t otherRejections = 0;
};

#endif
