/*
  PasswordStore.cpp - Active and next MQTT passwords of the station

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

#include "PasswordStore.h"
#include <string.h>

namespace
{
  constexpr uint32_t FORMAT = 1;
  constexpr uint8_t REJECTIONS_TO_RECOVER = 2;
  constexpr uint32_t RECOVERY_INTERVAL = 60 * 60; // s
  constexpr uint32_t RECOVERY_BOOTS = 7;          // about an hour: it restarts after 8 or 9 minutes without connection

  void copyText(char *target, const char *source)
  {
    // Clears the rest too: nothing of a longer password must stay
    memset(target, 0, PasswordStore::TEXT_SIZE);
    strncpy(target, source, PasswordStore::TEXT_SIZE - 1);
  }

  void fill(PasswordStore::Slot &slot, uint32_t version, const char *password)
  {
    slot.version = version;
    copyText(slot.password, password);
  }

  bool isTerminated(const char *text)
  {
    return memchr(text, '\0', PasswordStore::TEXT_SIZE) != nullptr;
  }
}

bool PasswordStore::update(const Record &changed)
{
  if (!storage.save(changed))
    return false;
  record = changed;
  return true;
}

void PasswordStore::restartAttempts()
{
  useOther = false;
  activeRejections = 0;
  otherRejections = 0;
}

void PasswordStore::forget()
{
  record = Record();
  loaded = false;
  restartAttempts();
}

// Compares the record with the configuration, which may have changed: the web console, a new code or a promotion
// interrupted by a power cut
void PasswordStore::sync()
{
  const char *user = storage.user();
  const char *configured = storage.activePassword();
  if (!loaded)
  {
    if (!storage.load(record) || record.format != FORMAT || !isTerminated(record.user) ||
        !isTerminated(record.active.password) || !isTerminated(record.other.password))
      record = Record();
    loaded = true;
  }
  if (!user[0] || !configured[0])
    return;

  const bool sameUser = record.format == FORMAT && !strcmp(record.user, user);
  if (sameUser && !strcmp(record.active.password, configured))
    return;

  Record changed = record;
  if (!sameUser)
  {
    changed = Record();
    changed.format = FORMAT;
    copyText(changed.user, user);
    fill(changed.active, 0, configured);
  }
  else if (!strcmp(record.other.password, configured))
  {
    changed.active = record.other;
    changed.other = record.active;
  }
  else
  {
    // Changed by hand. A next password still has to wait for its activation; otherwise, keep the one that worked.
    if (!record.other.password[0] || record.other.version <= record.active.version)
      changed.other = record.active;
    fill(changed.active, 0, configured);
  }
  // If it cannot be saved it still works until the next boot, which will do this again
  if (!update(changed))
    record = changed;
  restartAttempts();
}

const char *PasswordStore::password()
{
  sync();
  return useOther ? record.other.password : storage.activePassword();
}

bool PasswordStore::rejected()
{
  uint8_t &rejections = useOther ? otherRejections : activeRejections;
  if (rejections < UINT8_MAX)
    rejections++;
  useOther = !useOther && record.other.password[0];
  return useOther;
}

bool PasswordStore::accepted()
{
  const bool promote = useOther;
  restartAttempts();
  if (!promote)
    return false;

  // First the configuration. If the power fails before saving the record, sync() finishes the exchange.
  Record changed = record;
  changed.active = record.other;
  changed.other = record.active;
  if (!storage.saveActivePassword(changed.active.password))
    return false;
  if (!update(changed))
    record = changed;
  return true;
}

PasswordStore::Result PasswordStore::check(uint32_t version)
{
  sync();
  if (version <= record.active.version)
    return OLD_VERSION;
  if (!record.other.password[0] || version > record.other.version)
    return STORED;
  return version == record.other.version ? ALREADY_STORED : OLD_VERSION;
}

PasswordStore::Result PasswordStore::offer(uint32_t version, const char *password)
{
  const Result result = check(version);
  if (result != STORED)
    return result;
  Record changed = record;
  // The same password may have been written by hand before
  if (!strcmp(password, record.active.password))
    changed.active.version = version;
  else
    fill(changed.other, version, password);
  return update(changed) ? STORED : NOT_SAVED;
}

bool PasswordStore::needsRecovery(uint32_t now, uint32_t boot)
{
  if (activeRejections < REJECTIONS_TO_RECOVER || (record.other.password[0] && otherRejections < REJECTIONS_TO_RECOVER))
    return false;
  if (!record.recoveryBoot && !record.recoveryTime)
    return true;
  // A clock that went back must not block the recovery
  if (now && record.recoveryTime)
    return now < record.recoveryTime || now - record.recoveryTime >= RECOVERY_INTERVAL;
  return boot < record.recoveryBoot || boot - record.recoveryBoot >= RECOVERY_BOOTS;
}

bool PasswordStore::recoveryStarted(uint32_t now, uint32_t boot)
{
  Record changed = record;
  changed.recoveryTime = now;
  changed.recoveryBoot = boot;
  return update(changed);
}

PasswordStore::Result PasswordStore::recovered(uint32_t version, const char *password)
{
  sync();
  Record changed = record;
  Result result = STORED;
  if (!strcmp(password, record.active.password))
  {
    changed.active.version = version;
    result = ALREADY_STORED;
  }
  else
  {
    if (!strcmp(password, record.other.password))
      result = ALREADY_STORED;
    fill(changed.other, version, password);
  }
  if (!update(changed))
    return NOT_SAVED;
  restartAttempts();
  useOther = strcmp(password, record.active.password) != 0;
  return result;
}

uint32_t PasswordStore::activeVersion()
{
  sync();
  return record.active.version;
}

uint32_t PasswordStore::otherVersion()
{
  sync();
  return record.other.version;
}

bool PasswordStore::hasNext()
{
  sync();
  return record.other.password[0] && record.other.version > record.active.version;
}
