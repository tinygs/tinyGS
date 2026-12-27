/*
  MqttPassword.cpp - Change of the MQTT password without intervention of the owner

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

#include "MqttPassword.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <mbedtls/base64.h>
#include <mbedtls/platform_util.h>
#include <time.h>
#include "StationIdentity.h"
#include "../ConfigManager/ConfigManager.h"
#include "../Logger/Logger.h"

static_assert(PasswordStore::TEXT_SIZE == MQTT_PASS_LENGTH && PasswordStore::TEXT_SIZE == MQTT_USER_LENGTH,
              "The stored texts must have the size of the configuration ones");

static const char *RECOVERY_PATH = "/v3/nmc";
static const char *RECOVERY_TOPIC = "POST /v3/nmc";

// Same NVS namespace as the identity, but this record is erased along with the configuration
static const char *NVS_NAMESPACE = "station_id";
static const char *NVS_PASSWORDS = "mqtt_pass";

static const size_t MAX_COMMAND = 512;
static const unsigned long MIN_COMMAND_INTERVAL = 5 * 1000; // each one takes tenths of a second to decrypt
static const unsigned long RECOVERY_SPREAD = 45 * 1000;     // many stations may lose the connection at once
static const uint32_t TASK_STACK = 8192;
static const uint32_t VALID_TIME = 1700000000;              // before this, the clock is not set

const char *MqttPassword::user() { return ConfigManager::getInstance().getMqttUser(); }
const char *MqttPassword::activePassword() { return ConfigManager::getInstance().getMqttPass(); }

bool MqttPassword::saveActivePassword(const char *password)
{
  ConfigManager &configManager = ConfigManager::getInstance();
  iotwebconf2::Parameter *parameter = configManager.getMqttPassParameter();
  strlcpy(parameter->valueBuffer, password, parameter->getLength());
  configManager.saveConfig();
  return true;
}

bool MqttPassword::load(PasswordStore::Record &record)
{
  Preferences nvs;
  if (!nvs.begin(NVS_NAMESPACE, true))
    return false;
  const bool ok = nvs.isKey(NVS_PASSWORDS) && nvs.getBytes(NVS_PASSWORDS, &record, sizeof(record)) == sizeof(record);
  nvs.end();
  return ok;
}

bool MqttPassword::save(const PasswordStore::Record &record)
{
  Preferences nvs;
  if (!nvs.begin(NVS_NAMESPACE, false))
    return false;
  PasswordStore::Record saved = {};
  const bool ok = nvs.putBytes(NVS_PASSWORDS, &record, sizeof(record)) == sizeof(record) &&
                  nvs.getBytes(NVS_PASSWORDS, &saved, sizeof(saved)) == sizeof(saved) &&
                  memcmp(&record, &saved, sizeof(saved)) == 0;
  mbedtls_platform_zeroize(&saved, sizeof(saved));
  nvs.end();
  if (!ok)
    Log::error(PSTR("The MQTT passwords could not be saved"));
  return ok;
}

void MqttPassword::erase()
{
  Preferences nvs;
  if (nvs.begin(NVS_NAMESPACE, false))
  {
    nvs.remove(NVS_PASSWORDS);
    nvs.end();
  }
  store.forget();
}

// Without identity the server cannot send any password: the configuration is used as always
const char *MqttPassword::get()
{
  return StationIdentity::isEnabled() ? store.password() : activePassword();
}

void MqttPassword::accepted()
{
  if (!StationIdentity::isEnabled())
    return;
  scheduled = false;
  if (store.accepted())
    Log::console(PSTR("The station now uses the MQTT password version %u"), store.activeVersion());
}

bool MqttPassword::rejected()
{
  return StationIdentity::isEnabled() && store.rejected();
}

String MqttPassword::versions(uint32_t active, bool next, uint32_t other)
{
  char text[64];
  snprintf(text, sizeof(text), "\"cv\":%u,\"nmpa\":%d,\"ncv\":%u", (unsigned)active, next ? 1 : 0, (unsigned)other);
  return String(text);
}

void MqttPassword::addVersions(String &json)
{
  if (!StationIdentity::getInstance().isReady() || !json.endsWith("}"))
    return;
  const bool next = store.hasNext();
  json.remove(json.length() - 1);
  json += ",";
  json += versions(store.activeVersion(), next, next ? store.otherVersion() : 0);
  json += "}";
}

void MqttPassword::receive(const uint8_t *payload, size_t length)
{
  if (!StationIdentity::getInstance().isReady() || length > MAX_COMMAND)
    return;
  // Only the last one matters
  command = "";
  command.concat(reinterpret_cast<const char *>(payload), length);
}

bool MqttPassword::process(String &answer)
{
  if (!command.length() || (lastCommand && millis() - lastCommand < MIN_COMMAND_INTERVAL))
    return false;
  lastCommand = millis();
  const String text = command;
  command = "";

  uint32_t version = 0;
  char password[PasswordStore::TEXT_SIZE] = "";
  int code = open(text.c_str(), text.length(), false, version, password);
  if (code == CODE_OK)
  {
    const PasswordStore::Result result = password[0] ? store.offer(version, password) : store.check(version);
    if (result == PasswordStore::OLD_VERSION)
      return false;
    if (result == PasswordStore::NOT_SAVED)
      code = CODE_NOT_SAVED;
    else if (result == PasswordStore::STORED)
      Log::console(PSTR("New MQTT password received, version %u. It will be used when the server activates it"), version);
  }
  mbedtls_platform_zeroize(password, sizeof(password));
  if (code != CODE_OK)
    Log::error(PSTR("New MQTT password not stored, version %u: code %d"), version, code);

  const bool next = store.hasNext();
  answer = "{";
  answer += versions(store.activeVersion(), next, code == CODE_OK ? (next ? store.otherVersion() : 0) : version);
  char result[16];
  snprintf(result, sizeof(result), ",\"rc\":%d}", code);
  answer += result;
  return true;
}

static bool decode(JsonVariantConst field, uint8_t *output, size_t size, size_t &length)
{
  const char *text = field.as<const char *>();
  return text && mbedtls_base64_decode(output, size, &length, reinterpret_cast<const unsigned char *>(text), strlen(text)) == 0;
}

// Leaves the password empty if this version does not need to be decrypted. In a recovery any version is good.
int MqttPassword::open(const char *text, size_t length, bool anyVersion, uint32_t &version, char *password)
{
  StaticJsonDocument<512> doc;
  if (deserializeJson(doc, text, length) || doc["v"] != 1 || !doc["cv"].is<uint32_t>() || !doc["skid"].is<const char *>())
    return CODE_MALFORMED;
  version = doc["cv"];
  if (!anyVersion && store.check(version) != PasswordStore::STORED)
    return CODE_OK;

  StationIdentity &identity = StationIdentity::getInstance();
  if (!identity.isServerKey(doc["skid"]))
    return CODE_OTHER_SERVER_KEY;

  uint8_t salt[StationAuth::SALT_LENGTH], iv[StationAuth::IV_LENGTH], data[PasswordStore::TEXT_SIZE - 1 + StationAuth::SEAL_LENGTH];
  size_t saltLength = 0, ivLength = 0, dataLength = 0;
  if (!decode(doc["salt"], salt, sizeof(salt), saltLength) || saltLength != sizeof(salt) ||
      !decode(doc["iv"], iv, sizeof(iv), ivLength) || ivLength != sizeof(iv) ||
      !decode(doc["ct"], data, sizeof(data), dataLength) || dataLength < PasswordStore::MIN_LENGTH + StationAuth::SEAL_LENGTH)
    return CODE_MALFORMED;

  if (!identity.decryptPassword(user(), version, salt, iv, data, dataLength, reinterpret_cast<uint8_t *>(password)))
  {
    password[0] = '\0';
    return CODE_NOT_DECRYPTED;
  }
  const size_t passwordLength = dataLength - StationAuth::SEAL_LENGTH;
  password[passwordLength] = '\0';
  if (strlen(password) != passwordLength)
  {
    password[0] = '\0';
    return CODE_MALFORMED;
  }
  return CODE_OK;
}

bool MqttPassword::loop(bool connected)
{
  if (!StationIdentity::isEnabled() || running)
    return false;
  if (requested && connected)
  {
    // One of the passwords worked meanwhile: the answer is not needed
    requested = false;
    request.answer = "";
  }
  if (connected)
    return false;
  if (requested && finishRecovery())
    return true;

  const time_t clock = time(nullptr);
  const uint32_t now = clock > (time_t)VALID_TIME ? (uint32_t)clock : 0;
  StationIdentity &identity = StationIdentity::getInstance();
  const uint32_t boot = identity.getBootCount();
  if (!store.needsRecovery(now, boot))
  {
    scheduled = false;
    return false;
  }
  if (!scheduled)
  {
    // The key may not be loaded yet if there has been no connection since the boot
    identity.begin();
    scheduled = true;
    scheduledAt = millis();
    recoveryDelay = random(RECOVERY_SPREAD);
    return false;
  }
  if (identity.isReady() && !identity.isBusy() && millis() - scheduledAt >= recoveryDelay)
  {
    scheduled = false;
    startRecovery(now, boot);
  }
  return false;
}

bool MqttPassword::startRecovery(uint32_t now, uint32_t boot)
{
  uint64_t chipId = ESP.getEfuseMac();
  char mac[13];
  sprintf(mac, "%04X%08X", (uint16_t)(chipId >> 32), (uint32_t)chipId);
  StaticJsonDocument<128> doc;
  doc["v"] = 1;
  doc["user"] = user();
  doc["mac"] = (const char *)mac;
  request.body = "";
  request.answer = "";
  request.status = 0;
  if (!serializeJson(doc, request.body) || !StationIdentity::getInstance().sign(request.body, RECOVERY_TOPIC) ||
      !store.recoveryStarted(now, boot))
    return false;

  Log::console(PSTR("The server refuses the MQTT passwords of the station, asking for the active one"));
  running = true;
  requested = true;
  if (xTaskCreate(recoveryTask, "MqttPassword", TASK_STACK, &request, 1, NULL) != pdPASS)
  {
    running = false;
    requested = false;
    return false;
  }
  return true;
}

void MqttPassword::recoveryTask(void *parameter)
{
  Request *request = static_cast<Request *>(parameter);
  request->status = StationIdentity::post(RECOVERY_PATH, request->body, request->answer);
  Log::debugAsync(PSTR("MQTT password request finished, free stack: %u"), uxTaskGetStackHighWaterMark(NULL));
  getInstance().running = false;
  vTaskDelete(NULL);
}

bool MqttPassword::finishRecovery()
{
  int code = request.status;
  uint32_t version = 0;
  char password[PasswordStore::TEXT_SIZE] = "";
  if (code == 200)
  {
    code = open(request.answer.c_str(), request.answer.length(), true, version, password);
    if (code == CODE_OK && store.recovered(version, password) == PasswordStore::NOT_SAVED)
      code = CODE_NOT_SAVED;
    mbedtls_platform_zeroize(password, sizeof(password));
  }
  requested = false;
  request.body = "";
  request.answer = "";
  if (code == CODE_OK)
    Log::console(PSTR("MQTT password recovered, version %u"), version);
  else
    Log::console(PSTR("The MQTT password could not be recovered (%d). Next try in an hour; you can also write it in the config panel"), code);
  return code == CODE_OK;
}
