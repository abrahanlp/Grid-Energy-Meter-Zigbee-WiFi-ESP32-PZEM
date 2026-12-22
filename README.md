# Grid-Energy-Meter-Zigbee-WiFi-ESP32-PZEM
Single phase grid power Zigbee meter based on the **PZEM Grid Monitor** and the **ESP32** platform. Developed on ESP-IDF platform using an ESP32-C6 device as example. _Home-Asisstant_ compatible.

## The reason

The main reason to develop this project is to have a **Grid Energy Monitor** that could be integrated via `WiFi` or `Zigbee` in a _Home Assistant_ setup.

[ESPHome](https://esphome.io/components/sensor/pzemac/) allows to have an eassy `PZEM Energy Meter` integration via `WiFi`. On the next image, there is an example using the _ESP32-C3_.

![ESP32-C3 metering via ESPHome](/Docu/ESP32-C3-PZEM-Installed.jpg)

By only replacing this device with the _ESP32-C6_, it is possible to have a **Grid Energy Monitor** able to be integrated via `WiFi`, `Zigbee` or even `Thread`.

## Hardware

## Firmware

