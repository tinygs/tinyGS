/*
  OTA.cpp - On The Air Update Class
  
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






#include "./OTA.h"

#if !defined(CONFIG_IDF_TARGET_ESP32)
  #include <Arduino.h>
  #include <WiFiClientSecure.h>
#endif


#include "../Network/ConfigStore.h"
#include "../Status.h"
#include "../Logger/Logger.h"
#include "../Mqtt/MQTT_Client.h"
#include <esp_heap_caps.h>

extern Status status;
bool usingNewCert = true;
const long MIN_TIME_BEFORE_UPDATE = random(60000, 20*60*1000);

std::atomic<bool> OTA::updateRequested{false};

// ESP.getFreeHeap() also counts the memory of the ESP32 that malloc() cannot use, about 35 kB
void OTA::logMemory(const char* moment)
{
  const uint32_t usable = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  LOG_INFO(PSTR("Memory %s: free %u, largest block %u, minimum free stack %u"), moment,
           heap_caps_get_free_size(usable), heap_caps_get_largest_free_block(usable), uxTaskGetStackHighWaterMark(NULL));
}

void OTA::update()
{
  logMemory("before the update");
#ifdef SECURE_OTA
  WiFiClientSecure client;
  client.setHandshakeTimeout(OTA_HANDSHAKE_TIMEOUT);
#if TEST_API==1
  client.setInsecure(); // same reason as in MQTT_credentials.cpp
#else
//  if (usingNewCert)
    client.setCACert(newRoot_CA);
//  else
//    client.setCACert(DSTroot_CA);
#endif
#else
  WiFiClient client;
#endif

  uint64_t chipId = ESP.getEfuseMac();
  char clientId[13];
  sprintf(clientId, "%04X%08X",(uint16_t)(chipId>>32), (uint32_t)chipId);

  ConfigStore& c = ConfigStore::getInstance();
  char url[255];
  sprintf_P(url, PSTR("%s?user=%s&name=%s&mac=%s&version=%d&rescue=%s"), OTA_URL, c.getMqttUser(), c.getThingName(), clientId, status.version, (c.isFailSafeActive()?"true":"false"));

  // Only when there is a firmware to download: its buffers do not fit next to the MQTT connection
  httpUpdate.onStart([]() {
    logMemory("with the MQTT connection");
    MQTT_Client::getInstance().releaseConnection();
    logMemory("without the MQTT connection");
  });

  LOG_DEBUG(PSTR("Checking for firmware Updates...  "));
  t_httpUpdate_return ret = httpUpdate.update(client, url, status.git_version);

  switch (ret) {
    case HTTP_UPDATE_FAILED:
      usingNewCert = !usingNewCert;
      LOG_INFO(PSTR("Update failed Error (%d): %s\n"), httpUpdate.getLastError(), httpUpdate.getLastErrorString().c_str());
      break;

    case HTTP_UPDATE_NO_UPDATES: // server 304
      LOG_INFO(PSTR("No updates required"));
      break;

    case HTTP_UPDATE_OK:
      LOG_INFO(PSTR("Update ok but ESP has not restarted!!! (This should never be printed)"));
      break;
  }
  logMemory("after the update");
}

unsigned static long lastUpdateTime = 0;
void OTA::loop()
{
  // Here and not in MQTT_Client::loop(), whose stack frame takes almost 2 kB
  if (updateRequested.exchange(false))
  {
    update();
    updateRequested = false; // the command may have arrived again meanwhile
  }

  if (millis() < MIN_TIME_BEFORE_UPDATE)
    return;

  if (millis() - lastUpdateTime > TIME_BETTWEN_UPDATE_CHECK)
  {
    lastUpdateTime = millis();
    update();
  }
}
