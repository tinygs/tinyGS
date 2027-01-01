#include "tinygs_improv.h"
#include "../Logger/Logger.h"
#include <functional>

using namespace std;
using namespace placeholders;

// void TinyGSImprov::initImprovVersionInfo (uint32_t version) {
//     firmwareVersion = version;
// }

// void TinyGSImprov::onConnected (onConnected_t callback) {
//     onConnectedCb = callback;
// }

TinyGSImprov improvWiFi;

void TinyGSImprov::send_response (std::vector<uint8_t>& response) {
    std::vector<uint8_t> data = { 'I', 'M', 'P', 'R', 'O', 'V' };
    data.resize (9);
    data[6] = improv::IMPROV_SERIAL_VERSION;
    data[7] = improv::TYPE_RPC_RESPONSE;
    data[8] = response.size ();
    data.insert (data.end (), response.begin (), response.end ());

    uint8_t checksum = 0x00;
    for (uint8_t d : data)
        checksum += d;
    data.push_back (checksum);

    Serial.write (data.data (), data.size ());
}

void TinyGSImprov::set_state (improv::State state) {
    std::vector<uint8_t> data = { 'I', 'M', 'P', 'R', 'O', 'V' };
    data.resize (11);
    data[6] = improv::IMPROV_SERIAL_VERSION;
    data[7] = improv::TYPE_CURRENT_STATE;
    data[8] = 1;
    data[9] = state;

    uint8_t checksum = 0x00;
    for (uint8_t d : data)
        checksum += d;
    data[10] = checksum;

    Serial.write (data.data (), data.size ());
}

void TinyGSImprov::set_error (improv::Error error) {
    std::vector<uint8_t> data = { 'I', 'M', 'P', 'R', 'O', 'V' };
    data.resize (11);
    data[6] = improv::IMPROV_SERIAL_VERSION;
    data[7] = improv::TYPE_ERROR_STATE;
    data[8] = 1;
    data[9] = error;

    uint8_t checksum = 0x00;
    for (uint8_t d : data)
        checksum += d;
    data[10] = checksum;

    Serial.write (data.data (), data.size ());
}

std::vector<std::string> TinyGSImprov::getLocalUrl () {
    ConnectionManager& cm = ConnectionManager::getInstance();
    // Improv onboarding (WiFi connection and backend registration) relies on
    // the default console password, which is not a secret. If the console uses
    // another one (e.g. the one the server assigns when the station is
    // registered), announce the URL without a password so it is not exposed.
    const char* apPassword = globalConfigStore->getApPassword();
    String auth = "admin";
    if (strcmp (apPassword, DEFAULT_AP_PASSWORD) == 0) {
        auth += ":";
        auth += apPassword;
    }
    return {
      // URL where user can finish onboarding or use device
      // Recommended to use website hosted by device
      String ("http://" + auth + "@" + cm.getLocalIP().toString () + "/").c_str ()
    };
}

bool TinyGSImprov::connectWifi (std::string ssid, std::string password) {
    ConnectionManager& cm = ConnectionManager::getInstance();

    // Use ConnectionManager to connect WiFi via EthWiFiManager
    // Timeout = MAX_ATTEMPTS * 250ms
    unsigned long timeoutMs = (unsigned long)MAX_ATTEMPTS_WIFI_CONNECTION * 250;
    if (!cm.connectWiFi(ssid.c_str(), password.c_str(), timeoutMs)) {
        Serial.println("Failed to connect to wifi...");
        return false;
    }

    set_state (improv::STATE_PROVISIONED);

    // The console password must be set BEFORE announcing the URL over Improv:
    // getLocalUrl only includes it when it is the default one.
    char* apPassword = globalConfigStore->apPasswordBuffer();
    size_t apPasswordLength = globalConfigStore->apPasswordLen();
    if (apPassword[0] == '\0') {
        strncpy (apPassword, DEFAULT_AP_PASSWORD, apPasswordLength - 1);
        apPassword[apPasswordLength - 1] = '\0';
        Serial.println("AP password was empty");
    }
    if (strcmp (apPassword, DEFAULT_AP_PASSWORD) == 0) {
        Serial.printf ("AP password: %s\n", apPassword);
    } else {
        Serial.println ("AP password: <hidden>");
    }

    std::vector<uint8_t> data = improv::build_rpc_response (improv::WIFI_SETTINGS, getLocalUrl (), false);
    send_response (data);

    strncpy (globalConfigStore->wifiSSIDBuffer(), ssid.c_str (), globalConfigStore->wifiSSIDLen());
    strncpy (globalConfigStore->wifiPassBuffer(), password.c_str (), globalConfigStore->wifiPassLen());
    char* stationName = globalConfigStore->stationNameBuffer();
    int stationNameLength = globalConfigStore->stationNameLen();
    Serial.printf("Station name: %s\n", stationName);
    if (strncmp (stationName, "", stationNameLength) == 0) {
        strncpy (stationName, "TinyGS_Improv", stationNameLength);
        Serial.println("Station name was empty");
    }
    globalConfigStore->save();
    delay (100);
    ESP.restart ();

    return true;
}

void TinyGSImprov::getAvailableWifiNetworks () {
    ConnectionManager& cm = ConnectionManager::getInstance();
    int networkNum = cm.scanNetworks ();

    for (int id = 0; id < networkNum; ++id) {
        std::vector<uint8_t> data = improv::build_rpc_response (
            improv::GET_WIFI_NETWORKS, { cm.scannedSSID (id), String (cm.scannedRSSI (id)), (cm.scannedEncryptionType (id) == WIFI_AUTH_OPEN ? "NO" : "YES") }, false);
        send_response (data);
        delay (1);
    }
    //final response
    std::vector<uint8_t> data =
        improv::build_rpc_response (improv::GET_WIFI_NETWORKS, std::vector<std::string>{}, false);
    send_response (data);
    cm.scanDelete ();
}

bool TinyGSImprov::onCommandCallback (improv::ImprovCommand cmd) {
    switch (cmd.command) {
    case improv::Command::GET_CURRENT_STATE:
    {
        ConnectionManager& cm = ConnectionManager::getInstance();
        bool hasWifi    = (globalConfigStore->getWifiSSID() != nullptr &&
                           strlen(globalConfigStore->getWifiSSID()) > 0);
        bool onEth      = (cm.getActiveInterface() == ActiveInterface::ETHERNET);
        bool networkUp  = cm.isConnected();

        if (networkUp && (hasWifi || onEth)) {
            set_state (improv::State::STATE_PROVISIONED);
            std::vector<uint8_t> data = improv::build_rpc_response (improv::GET_CURRENT_STATE, getLocalUrl (), false);
            send_response (data);

        } else {
            set_state (improv::State::STATE_AUTHORIZED);
        }

        break;
    }
    case improv::Command::WIFI_SETTINGS:
    {
        if (cmd.ssid.length () == 0) {
            set_error (improv::Error::ERROR_INVALID_RPC);
            break;
        }

        set_state (improv::STATE_PROVISIONING);

        if (connectWifi (cmd.ssid, cmd.password)) {

            //TODO: Persist credentials here

            // set_state (improv::STATE_PROVISIONED);
            // std::vector<uint8_t> data = improv::build_rpc_response (improv::WIFI_SETTINGS, getLocalUrl (), false);
            // send_response (data);

        } else {
            set_state (improv::STATE_STOPPED);
            set_error (improv::Error::ERROR_UNABLE_TO_CONNECT);
        }

        break;
    }
    case improv::Command::GET_WIFI_NETWORKS:
    {
        getAvailableWifiNetworks ();
        break;
    }
    case improv::Command::GET_DEVICE_INFO: {
        std::string version = std::to_string (firmwareVersion);
        std::string platform = CONFIG_IDF_TARGET;
        std::transform(platform.begin(), platform.end(), platform.begin(), ::toupper);
        std::vector<std::string> infos = {
            // Firmware name
            "TinyGS",
            // Firmware version
            version,
            // Hardware chip/variant
            platform,
            // Device name
            "TinyGS"
            };
            std::vector<uint8_t> data = improv::build_rpc_response (improv::GET_DEVICE_INFO, infos, false);
            send_response (data);
            break;
    }
    default: {
        set_error (improv::ERROR_UNKNOWN_RPC);
        return false;
    }
    }

    return true;
}

void TinyGSImprov::onErrorCallback (improv::Error err) {
    Log::console(PSTR("[Improv] Error 0x%02X"), (uint8_t)err);
}

void TinyGSImprov::expirePartialFrame () {
    if (improvBufferPosition > 0 &&
        millis () - improvLastByteAt > PARTIAL_FRAME_TIMEOUT_MS) {
        improvBufferPosition = 0;
    }
}

void TinyGSImprov::handleImprovPacket () {
    while (Serial.available () > 0) {
        uint8_t b = Serial.read ();
        improvLastByteAt = millis ();

        if (parse_improv_serial_byte (improvBufferPosition, b, improvBuffer,
                                      std::bind (&TinyGSImprov::onCommandCallback, this, _1),
                                      std::bind (&TinyGSImprov::onErrorCallback, this, _1)) &&
            (improvBufferPosition < IMPROV_BUFFER_SIZE)) { // Avoid buffer overflow
                improvBuffer[improvBufferPosition++] = b;
                // frame complete (10 bytes header+checksum plus payload): reset and
                // hand the remaining bytes back to the serial dispatcher
                if (improvBufferPosition >= 10 &&
                    improvBufferPosition == 10 + improvBuffer[8]) {
                    improvBufferPosition = 0;
                    break;
                }
        } else if (b == 'I') {
            improvBuffer[0] = b; // frame aborted mid-way: resync on a fresh magic byte
            improvBufferPosition = 1;
        } else {
            improvBufferPosition = 0;
            break; // not part of an improv frame: let the dispatcher handle it
        }
    }
}