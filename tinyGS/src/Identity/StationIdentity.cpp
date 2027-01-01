/*
  StationIdentity.cpp - Own key of the station and its registration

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

#include "StationIdentity.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <esp_random.h>
#include <mbedtls/base64.h>
#include <mbedtls/platform_util.h>
#include "../ConfigManager/ConfigManager.h"
#include "../Logger/Logger.h"
#include "../certs.h"

#if TEST_API==1
static const char *API_URL = "https://api-test.tinygs.com";
#else
static const char *API_URL = "https://api.tinygs.com";
#endif
static const char *REGISTRATION_PATH = "/v3/station-key";
static const char *REGISTRATION_TOPIC = "POST /v3/station-key";
static const char *PROOF_CONTEXT = "station-key";
static const char *PASSWORD_CONTEXT = "tinygs nmc v1";

// NVS namespace and keys, 15 characters at most
static const char *NVS_NAMESPACE = "station_id";
static const char *NVS_PRIVATE_KEY = "priv";
static const char *NVS_BOOTS = "boots";
static const char *NVS_REGISTERED = "registered";
static const char *NVS_TICKET = "ticket";

static const unsigned long FIRST_WAIT = 15 * 1000;       // the server has to process the welcome first
static const unsigned long NOT_READY_WAIT = 60 * 1000;
static const unsigned long MIN_WAIT = 2 * 60 * 1000;
static const unsigned long MAX_WAIT = 60 * 60 * 1000;
static const unsigned long UNTIL_REBOOT = 0xFFFFFFFF;
// A registered key is sent again now and then: the server loses it if the station is deleted there. The boards that
// restart or sleep often do not reach a day, so they count boots instead.
static const unsigned long CHECK_INTERVAL = 24 * 60 * 60 * 1000;
static const uint32_t CHECK_BOOTS = 20;
static const uint32_t TASK_STACK = 8192;
// A second TLS connection needs about 45 kB. Below this, wait instead of breaking the MQTT one.
static const uint32_t MIN_FREE_HEAP = 60 * 1024;
static const uint32_t MIN_FREE_BLOCK = 20 * 1024;

static int hardwareRandom(void *, unsigned char *output, size_t length)
{
  esp_fill_random(output, length);
  return 0;
}

void StationIdentity::begin()
{
  if (!isEnabled())
    return;
  if (started)
  {
    // The user may have been changed in the web console since the last connection
    if (registered && registeredOwner != owner())
    {
      registered = false;
      waitTime = FIRST_WAIT;
      lastAttempt = millis();
    }
    return;
  }
  started = true;

  const unsigned long start = millis();
  ready = loadKey();
  if (!ready)
  {
    Log::error(PSTR("Station identity not available, messages will not be signed"));
    return;
  }
  waitTime = registered && bootCount % CHECK_BOOTS ? CHECK_INTERVAL : FIRST_WAIT;
  lastAttempt = millis();
  Log::debug(PSTR("Station key %s ready in %lu ms, boot %u, %s"), keyId, millis() - start, bootCount,
             registered ? "registered" : "not registered");
}

bool StationIdentity::loadKey()
{
  Preferences store;
  if (!store.begin(NVS_NAMESPACE, false))
    return false;

  uint8_t privateKey[StationAuth::PRIVATE_KEY_LENGTH];
  bool ok;
  if (store.isKey(NVS_PRIVATE_KEY))
  {
    // Never replaced if it cannot be read: a new key needs the approval of the owner
    ok = store.getBytes(NVS_PRIVATE_KEY, privateKey, sizeof(privateKey)) == sizeof(privateKey);
  }
  else
  {
    uint8_t saved[StationAuth::PRIVATE_KEY_LENGTH];
    ok = StationAuth::generateKey(privateKey, hardwareRandom) &&
         store.putBytes(NVS_PRIVATE_KEY, privateKey, sizeof(privateKey)) == sizeof(privateKey) &&
         store.getBytes(NVS_PRIVATE_KEY, saved, sizeof(saved)) == sizeof(saved) &&
         memcmp(privateKey, saved, sizeof(saved)) == 0;
    mbedtls_platform_zeroize(saved, sizeof(saved));
    store.remove(NVS_REGISTERED);
    if (ok)
      Log::console(PSTR("New station key created"));
  }

  // The server rejects a counter that does not grow, so a boot that cannot be saved does not sign
  bootCount = store.getUInt(NVS_BOOTS, 0) + 1;
  ok = ok && store.putUInt(NVS_BOOTS, bootCount) == sizeof(bootCount) &&
       StationAuth::publicKey(privateKey, publicKey, hardwareRandom) &&
       StationAuth::keyId(publicKey, keyId) &&
       StationAuth::authKey(privateKey, SERVER_PUBLIC_KEY, authKey, hardwareRandom);
  mbedtls_platform_zeroize(privateKey, sizeof(privateKey));

  registeredOwner = store.isKey(NVS_REGISTERED) ? store.getString(NVS_REGISTERED, "") : String();
  registered = registeredOwner.length() && registeredOwner == owner();
  store.end();
  return ok;
}

// The server keeps the key in the station of the user: with another one, it has to be registered again
String StationIdentity::owner()
{
  ConfigManager &configManager = ConfigManager::getInstance();
  return String(configManager.getMqttUser()) + "/" + configManager.getThingName();
}

bool StationIdentity::sign(String &json, const char *topic)
{
  if (!ready || !json.endsWith("}"))
    return false;

  char fields[80];
  snprintf(fields, sizeof(fields), ",\"kid\":\"%s\",\"bc\":%u,\"mc\":%u", keyId, bootCount, ++messageCount);
  String text;
  // The signature covers the text up to here, so it always goes last
  if (!text.reserve(json.length() + strlen(fields) + StationAuth::TAG_SIZE + 12))
    return false;
  text.concat(json.c_str(), json.length() - 1);
  text += fields;

  char tag[StationAuth::TAG_SIZE];
  if (!StationAuth::tag(authKey, sizeof(authKey), topic, text.c_str(), text.length(), tag))
    return false;
  text += ",\"sig\":\"";
  text += tag;
  text += "\"}";
  json = text;
  return true;
}

void StationIdentity::saveTicket(const char *ticket)
{
  Preferences store;
  if (!isEnabled() || !ticket || strlen(ticket) != 32 || !store.begin(NVS_NAMESPACE, false))
    return;
  store.putString(NVS_TICKET, ticket);
  store.remove(NVS_REGISTERED);
  store.end();
  registered = false;
  waitTime = FIRST_WAIT;
  lastAttempt = millis();
}

void StationIdentity::requestRegistration()
{
  // Without the mark the registration is already on its way, or being tried again
  if (!ready || !registered)
    return;
  Preferences store;
  if (store.begin(NVS_NAMESPACE, false))
  {
    store.remove(NVS_REGISTERED);
    store.end();
  }
  registered = false;
  waitTime = FIRST_WAIT + random(3 * FIRST_WAIT); // the server may ask many stations at the same time
  lastAttempt = millis();
  Log::console(PSTR("The server asks for the station key, registering it again"));
}

bool StationIdentity::loop()
{
  if (!ready || running)
    return false;

  const int result = outcome.exchange(OUTCOME_NONE);
  if (result != OUTCOME_NONE)
  {
    const bool before = registered;
    finishRegistration(result);
    if (registered && !before)
      return true;
  }

  if (millis() - lastAttempt < waitTime)
    return false;
  lastAttempt = millis();
  if (!startRegistration())
    waitTime = MIN_WAIT;
  return false;
}

bool StationIdentity::buildRegistration(String &body)
{
  ConfigManager &configManager = ConfigManager::getInstance();
  uint64_t chipId = ESP.getEfuseMac();
  char mac[13];
  sprintf(mac, "%04X%08X", (uint16_t)(chipId >> 32), (uint32_t)chipId);

  char pub[45];
  size_t length = 0;
  if (mbedtls_base64_encode((unsigned char *)pub, sizeof(pub), &length, publicKey, sizeof(publicKey)) != 0)
    return false;

  char ticket[33] = "";
  Preferences store;
  if (store.begin(NVS_NAMESPACE, true))
  {
    if (store.isKey(NVS_TICKET))
      store.getString(NVS_TICKET, ticket, sizeof(ticket));
    store.end();
  }

  StaticJsonDocument<384> doc;
  doc["v"] = 1;
  doc["user"] = configManager.getMqttUser();
  doc["station"] = (const char *)configManager.getThingName();
  doc["mac"] = (const char *)mac;
  doc["pub"] = (const char *)pub;
  doc["kid"] = (const char *)keyId;
  doc["bc"] = bootCount;
  doc["mc"] = ++messageCount;
  if (ticket[0] != '\0')
    doc["ticket"] = (const char *)ticket;
  if (doc.overflowed() || !serializeJson(doc, body))
    return false;
  body.remove(body.length() - 1); // closing brace

  char tag[StationAuth::TAG_SIZE];
  const char *password = configManager.getMqttPass();
  if (!StationAuth::tag((const uint8_t *)password, strlen(password), PROOF_CONTEXT, body.c_str(), body.length(), tag))
    return false;
  body += ",\"proof\":\"";
  body += tag;
  body += "\"";
  if (!StationAuth::tag(authKey, sizeof(authKey), REGISTRATION_TOPIC, body.c_str(), body.length(), tag))
    return false;
  body += ",\"sig\":\"";
  body += tag;
  body += "\"}";
  return true;
}

bool StationIdentity::startRegistration()
{
  if (ESP.getFreeHeap() < MIN_FREE_HEAP || ESP.getMaxAllocHeap() < MIN_FREE_BLOCK)
  {
    Log::debug(PSTR("Station key registration delayed, free memory: %u"), ESP.getFreeHeap());
    return false;
  }

  String *body = new String();
  if (!body || !buildRegistration(*body))
  {
    delete body;
    return false;
  }

  // In its own task: the TLS handshake takes seconds and the radio cannot wait
  running = true;
  if (xTaskCreate(registrationTask, "StationKey", TASK_STACK, body, 1, NULL) != pdPASS)
  {
    running = false;
    delete body;
    return false;
  }
  return true;
}

void StationIdentity::registrationTask(void *parameter)
{
  String *body = static_cast<String *>(parameter);
  StationIdentity &identity = getInstance();
  identity.outcome = postRegistration(*body);
  delete body;
  Log::debugAsync(PSTR("Station key request finished, free stack: %u, minimum free memory: %u"),
                  uxTaskGetStackHighWaterMark(NULL), ESP.getMinFreeHeap());
  identity.running = false;
  vTaskDelete(NULL);
}

int StationIdentity::post(const char *path, const String &body, String &answer)
{
  WiFiClientSecure client;
#if TEST_API==1
  client.setInsecure(); // same reason as in MQTT_credentials.cpp
#else
  client.setCACert(ISRGroot_CA);
#endif
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);
  if (!http.begin(client, String(API_URL) + path))
    return HTTPC_ERROR_CONNECTION_REFUSED;
  http.addHeader("Content-Type", "application/json");
  const int code = http.POST((uint8_t *)body.c_str(), body.length());
  if (code == HTTP_CODE_OK)
    answer = http.getString();
  http.end();
  return code;
}

int StationIdentity::postRegistration(const String &body)
{
  String answer;
  const int code = post(REGISTRATION_PATH, body, answer);
  if (code != HTTP_CODE_OK)
    return code;
  StaticJsonDocument<128> doc;
  const bool trusted = !deserializeJson(doc, answer) && doc["state"] == "trusted";
  return trusted ? OUTCOME_TRUSTED : OUTCOME_PENDING;
}

bool StationIdentity::readPrivateKey(uint8_t *privateKey)
{
  Preferences store;
  if (!store.begin(NVS_NAMESPACE, true))
    return false;
  const bool ok = store.getBytes(NVS_PRIVATE_KEY, privateKey, StationAuth::PRIVATE_KEY_LENGTH) == StationAuth::PRIVATE_KEY_LENGTH;
  store.end();
  return ok;
}

bool StationIdentity::isServerKey(const char *id)
{
  uint8_t compressed[StationAuth::PUBLIC_KEY_LENGTH];
  char serverId[StationAuth::KEY_ID_SIZE];
  compressed[0] = 0x02 | (SERVER_PUBLIC_KEY[StationAuth::SERVER_PUBLIC_KEY_LENGTH - 1] & 1);
  memcpy(compressed + 1, SERVER_PUBLIC_KEY + 1, sizeof(compressed) - 1);
  return id && StationAuth::keyId(compressed, serverId) && !strcmp(id, serverId);
}

bool StationIdentity::decryptPassword(const char *user, uint32_t version, const uint8_t *salt, const uint8_t *iv,
                                      const uint8_t *data, size_t dataLength, uint8_t *output)
{
  uint8_t privateKey[StationAuth::PRIVATE_KEY_LENGTH];
  if (!ready || !readPrivateKey(privateKey))
    return false;
  uint64_t chipId = ESP.getEfuseMac();
  char additional[112];
  snprintf(additional, sizeof(additional), "%s\n%s\n%04X%08X\n%s\n%u", PASSWORD_CONTEXT, user, (unsigned)(uint16_t)(chipId >> 32),
           (unsigned)(uint32_t)chipId, keyId, (unsigned)version);
  const bool ok = StationAuth::decryptPassword(privateKey, SERVER_PUBLIC_KEY, salt, iv, additional, data, dataLength, output, hardwareRandom);
  mbedtls_platform_zeroize(privateKey, sizeof(privateKey));
  return ok;
}

void StationIdentity::finishRegistration(int result)
{
  lastAttempt = millis();
  if (result == OUTCOME_TRUSTED)
  {
    waitTime = CHECK_INTERVAL - random(CHECK_INTERVAL / 8);
    const bool known = registered && registeredOwner == owner();
    registered = true;
    registeredOwner = owner();
    Preferences store;
    if (!known && store.begin(NVS_NAMESPACE, false))
    {
      store.putString(NVS_REGISTERED, registeredOwner);
      if (store.isKey(NVS_TICKET))
        store.remove(NVS_TICKET);
      store.end();
    }
    if (!known)
      Log::console(PSTR("Station key accepted by the server"));
    return;
  }

  if (result == OUTCOME_PENDING && registered)
  {
    // Not trusted any more: go back to asking often, also after a restart
    registered = false;
    waitTime = MIN_WAIT;
    Preferences store;
    if (store.begin(NVS_NAMESPACE, false))
    {
      store.remove(NVS_REGISTERED);
      store.end();
    }
  }
  if (result == HTTP_CODE_CONFLICT)
    waitTime = NOT_READY_WAIT;
  else if (result == HTTP_CODE_TOO_MANY_REQUESTS)
    waitTime = MAX_WAIT;
  else if (result == HTTP_CODE_BAD_REQUEST)
  {
    // The same request would fail again
    waitTime = UNTIL_REBOOT;
    Log::error(PSTR("Station key rejected by the server as malformed"));
    return;
  }
  else
    waitTime = constrain(waitTime * 2, MIN_WAIT, MAX_WAIT);
  waitTime -= random(waitTime / 8); // many stations restart at the same time

  if (result == OUTCOME_PENDING)
    Log::debug(PSTR("Station key waiting for approval, next check in %lu s"), waitTime / 1000);
  else
    Log::debug(PSTR("Station key not registered (%d), next try in %lu s"), result, waitTime / 1000);
}
