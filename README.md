# Grid-Energy-Meter-Zigbee-WiFi-ESP32-PZEM

This project is a single-phase grid power _Zigbee_ meter based on the **PZEM Grid Monitor** and the **ESP32** platform. It is developed with _ESP-IDF_ using an **ESP32-C6** device.

The purpose of this project is to provide _Zigbee_ or _WiFi_ integration with `Home Assistant` through `Zigbee2MQTT`.

## Requirements

Having a **Grid Energy Monitor** sensor in any _Home Assistant_ setup is the first step to enabling the features of the _Energy Panel_. To accomplish this, the project must provide:

 * A mains power supply.
 * Measurement of the main electrical grid parameters.
 * Measurement of power and energy consumption.
 * _WiFi_ and _Zigbee_ capabilities, although concurrency is not necessary.
 * A button for manual factory reset.
 * OTA updates.

## Hardware

With an _ESP32-C6_, it is possible to build a **Grid Energy Monitor** that integrates via `WiFi`, `Zigbee`, or `Thread`, besides powerful proccesing capabilities and ROM enough for mirroring the application.

## Grid-Energy-Meter-WiFi-ESP32-PZEM

ESPHome's [Peacefair PZEM-004T V3 Energy Monitor](https://esphome.io/components/sensor/pzemac/) component provides the simplest `PZEM Energy Meter` _WiFi_ integration.

Many devices are capable of both _WiFi_ and _UART_, so there is little need to add further information.

The following image shows a _PZEM_ with an _ESP32-C3_ installed to measure mains energy.

![ESP32-C3 metering via ESPHome](/Docu/ESP32-C3-PZEM-Installed.jpg)

The [./ESPHome/]() folder contains a ready-to-use `.yaml` configuration.

## Grid-Energy-Meter-Zigbee-ESP32-PZEM

### Firmware

### OTA Updates

#### Image generation

Update `ZB_OTA_FILE_VERSION` in `zb_ota.h` (0x01000100), then compile:

The [esp-zigbee-sdk](https://github.com/espressif/esp-zigbee-sdk) repository includes a _Python_ script for generating _Zigbee OTA_ images. The script is located in the `./tools/image_builder_tool/` folder [([direct link to `image_builder_tool.py`](https://github.com/espressif/esp-zigbee-sdk/blob/main/tools/image_builder_tool/image_builder_tool.py))]. It has no dependencies, and a copy has been added to this repository in the `./tools/` folder.

Run:

```powershell
python tools/image_builder_tool.py -m MANUFACTURE_ID -i IMAGE_TYPE -v VERSION_ID --tag 0x0000 build/grid_energy_meter_zigbee.bin
```

For example:

```powershell
python tools/image_builder_tool.py -m 0x131B -i 0x0001 -v 0x01000100 --tag 0x0000 build/grid_energy_meter_zigbee.bin
```

This command generates:

> [!IMPORTANT]  
> `-v` must match `ZB_OTA_FILE_VERSION`.

Rename the `.bin` file if it differs from 

`MANUFACTURE_ID-IMAGE_TYPE-VERSION_ID-ota-file.zigbee`. 

For this example, the filename is 

`131B-0001-01000100-ota-file.zigbee`.

### Zigbee2MQTT

It is possible to manually upload the `*.zigbee` image from Zigbee2MQTT and thereby update the device.

![OTA Update button](./Docu/OTA-update-button.png)

![OTA image select](./Docu/OTA-select-image.png)

Data transmission through _Zigbee_ can take a considerable amount of time; for this energy meter, the process may take up to one hour.
