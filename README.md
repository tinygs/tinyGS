<p align="center">
<img src="/doc/images/TinyGS_logo.png" width="600">
</p>

TinyGS is an open network of Ground Stations distributed around the world to receive and operate LoRa satellites, weather probes and other flying objects, using cheap and versatile modules.

# Hardware

This project is based on ESP32 boards and currently it is compatible with sx126x, sx127x, SX1280, LR1121 and LR2021 radio modules.

Currently we are officially supporting the following proven LoRa boards:

- **Heltec WiFi LoRa 32 V1 (433MHz &amp; 863-928MHz versions)**
- **Heltec WiFi LoRa 32 V2 (433MHz &amp; 863-928MHz versions)**
- **TTGO LoRa32 V1 (433MHz &amp; 868-915MHz versions)**
- **TTGO LoRa32 V2 (433MHz &amp; 868-915MHz versions)**
- **TTGO LoRa32 V2 (Manually swapped SX1267 to SX1278)**
- **T-BEAM + OLED (433MHz &amp; 868-915MHz versions)**
- **T-BEAM V1.0 + OLED**
- **FOSSA 1W Ground Station (433MHz &amp; 868-915MHz versions)**
- **ESP32 dev board + SX126X with crystal (Custom build, OLED optional)**
- **ESP32 dev board + SX126X with TCXO (Custom build, OLED optional)**
- **ESP32 dev board + SX127X (Custom build, OLED optional)**
- **ESP32-S3 150–960Mhz - HELTEC LORA32 V3 SX1262**
- **ESP32-S3 433Mhz Custom ESP32-S3 433MHz SX1278**

The firmware also includes the configuration of these boards:

- **LILYGO T3 V1.6.1 (433MHz &amp; 868-915MHz versions, also 868-915MHz with TCXO)**
- **T-BEAM V1.0 SX1268 (433MHz)**
- **ESP32 dev board + SX1280 (2.4GHz, custom build)**
- **ESP32-S3 - Heltec Wireless Stick Lite V3 SX1262 (150–960MHz, no OLED)**
- **ESP32-S3 - TTGO T-Beam Supreme SX1262 (433MHz)**
- **ESP32-S3 - LILYGO T3-S3 SX1280 (2.4GHz)**
- **ESP32-S3 - EBYTE EoRa-HUB LR1121**
- **ESP32-S3 - EBYTE EoRa-PI V1 SX1268 (433MHz)**
- **ESP32-S3 - Waveshare ESP32-S3-ETH + Pico-LoRa SX1262 (Ethernet, no OLED)**
- **ESP32-S3 dev board + LR2021 (433MHz, custom build)**
- **ESP32-C3 - Heltec HT-CT62 SX1262 (433MHz)**
- **ESP32-C3 dev board + SX1278 (433MHz, custom build)**

These boards have no radio of their own, so the radio module has to be configured using a template:

- **WT32-ETH01 / WT32-ETH02 (Ethernet)**
- **ESP32-S3 - Waveshare ESP32-S3-ETH (Ethernet)**
- **ESP32-C6 dev board**

However, any ESP32 board with one of the radio modules above can be configured using templates. You can find more info about them [here](https://github.com/G4lile0/tinyGS/wiki/Board-Templates).

# Install

------

#### Use our brand new web installer to setup your board for first time. Just go to https://installer.tinygs.com and follow the instructions there

-----

The first time you flash your board you can use the [web installer](https://installer.tinygs.com) using Google Chrome web browser on Linux, Windows or MacOS. Follow instructions there.

You can also download the latest [release](https://github.com/G4lile0/tinyGS/releases) and flash it with PlatformIO. If you dont know PlatformIO here you have our [PlatformIO guide](https://github.com/G4lile0/tinyGS/wiki/Platformio).

Later you can update your Ground Station via [local web OTA or auto update method](https://github.com/G4lile0/tinyGS/wiki/OTA-Update).

You can also use Arduino IDE, but is a longer and hard path, because you need to install all dependencies. [Arduino guide](https://github.com/G4lile0/tinyGS/wiki/Arduino-IDE)

# Configuration

Check our wiki [configuration page](https://github.com/G4lile0/tinyGS/wiki/Ground-Station-configuration)

# Main data website

All data received by TinyGS Ground Stations are showed at our TinyGS website

[https://tinygs.com/](https://tinygs.com/)

At this web you can see:

- Ground Stations list
- Supported satellites
- All data packets received by the community in real time

At your personal area you can edit some parameters of your Ground Stations remotely.

This is the main data recovery system, but we are developing an API to access data.

# Local data access

You can access to your Ground Station data and configuration via local website at your

<p align="center">
<img src="/doc/images/TinyGS_dashboard.png" width="300">
</p>

Also you can use the serial port of your board to see the basic console.

# TinyGS network architecture

<p align="center">
<img src="/doc/images/TinyGS_architecture.png" width="300">
</p>

# OTA update and Auto Tuning

Once your Ground Station is alive and connected it can be automagically updated with the last version by the server via [OTA](https://github.com/G4lile0/tinyGS/wiki/OTA-Update).

Also the Ground stations can be remote configured automagically ([Auto Tuning](https://github.com/G4lile0/tinyGS/wiki/Radio-Tuning-Guide)) to be able to hear the next satellite pass with the correct settings.

Both systems are optional and you can opt-out at your Ground Station configuration, for example if you want to only support one specific satellite. But we recommend activating both to maintain the network health.

# Community

We are using Telegram as the main communication channel for the project. There are also two channels where you can subscribe and be updated automátically whenever a new packet is received by the network from the Satellite.

- [Main community chat](https://t.me/joinchat/DmYSElZahiJGwHX6jCzB3Q)
- [Data channel](https://t.me/tinyGS_Telemetry) station status and received packets
- [Test channel](https://t.me/TinyGS_Test) RX packets by groundstations in test mode

# History

Initially TinyGS was born under the name ESP32 Fossa Groundstation, it was developed as a "weekend" project for the FossaSAT-1 LoRa satellite. We are passionate about space and created this project to be able to track and use the satellites and to learn and experiment about radio. Currently the network is open to any LoRa satellite and we also support other flying objects that have a compatible radio modulation with our hardware such as FSK, GFSK, MSK, GMSK, LoRa and OOK. And the project was renamed to TinyGS.

Even though we have no relation with the Fossa team, they inspired this project and we are excited to support their new launched satellites into our network.

This are the more important moments of the project:

- Nov 28, 2019 ESP32-OLED-Fossa-GroundStation project born.
- Dec 6, 2019 FossaSAT-1 deployed with an Electron rocket by Rocket Lab.
- Dec 10,2019 YL3CT&#39;s GS receive the fist LoRa packet from FossaSAT-1
- Sep 28,2020 6U Norby LoRa satellite is deployed with a Soyuz-2-1b launcher
- Oct 11, 2020 KA9ETC&#39;s GS receive the first LoRa packet from Norby
- Jan 24, 2021 3x V-R3x sat deployed with a Falcon-9
- Jan 25, 2021 KA9ETC&#39;S GS receive the first LoRa packet from V-R3x
- Feb 14, 2021 New name and web tinyGS.com with a new Beta firmware.

# Contribute

You can contribute to TinyGS by

- Providing Pull Requests (Features, Proof of Concepts, Language files or Fixes)
- Testing new released features and report issues
- Contributing missing documentation for features and devices templates

# Documentation

Check our [wiki](https://github.com/G4lile0/tinyGS/wiki)!

The MQTT commands and the station identity are described in [doc/mqtt-commands.md](doc/mqtt-commands.md). Each station creates its own key the first time it connects and uses it to sign its messages. It also lets the server change the MQTT password without any action from the owner. Updating the firmware or erasing the configuration keeps the key, but erasing the whole flash removes it; the station then creates a new one.

# Project dependencies

This project relies on several third party libraries:

- RadioLib
- ArduinoJson
- ESP8266\_SSD1306
- EthWiFiManager
- Improv
- AioP13

You might also want to check out the other parts of this project:
 * The web application: https://github.com/4m1g0/tinyGS-webapp
 * The decoder modules: https://github.com/4m1g0/tinygs-decoders

# TinyGS team

The main TinyGS developer team is:

- [4m1g0](https://github.com/4m1g0)
- [G4lile0](https://github.com/G4lile0)
- [gmag11](https://github.com/gmag11)

# Contributors
There are many people that contributed to this project in many different forms. We have a great active community in our Telegram group and we would really like to thank all the community support from contributions to the project to useful tips on the group. And, if your are still not part of it we would like to invite you to join it on [Telegram](https://t.me/joinchat/DmYSElZahiJGwHX6jCzB3Q).


# License

This program is licensed under GPL-3.0
