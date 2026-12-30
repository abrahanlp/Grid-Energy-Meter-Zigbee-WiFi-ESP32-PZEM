# Grid-Energy-Meter-Zigbee-WiFi-ESP32-PZEM

This project is a single-phase grid power _Zigbee_ meter based on the **PZEM Grid Monitor** and the **ESP32** platform. It is developed with _ESP-IDF_ using an **ESP32-C6** device.

The purpose of this project is to provide _Zigbee_ or _WiFi_ integration with `Home Assistant` through `Zigbee2MQTT`.

## Features/Requirements

Having a **Grid Energy Monitor** sensor in any _Home Assistant_ setup is the first step to enabling the features of the _Energy Panel_. To accomplish this, the project must provide:

 * A mains power supply.
 * Measurement of the main electrical grid parameters.
 * Measurement of power and energy consumption.
 * `WiFi` and `Zigbee` capabilities, although concurrency is not necessary.
   * **_Zigbee2MQTT_** compatible.
   * **_ESPHome_** compatible.
 * A button for manual factory reset.
 * _**OTA**_ updates.

## Hardware

With an _ESP32-C6_, it is possible to build a **Grid Energy Monitor** that integrates via `WiFi`, `Zigbee`, or `Thread`, besides powerful processing capabilities and _ROM_ enough for mirroring the application on _OTA_ updates.

![Grid Energy Monitor diagram](./Docu/HA_Diagram-Main.webp)

### ESP32-C6 connections table

|ESP32-C6|Peripheral|
|---|---|
| GPIO2 (UART1_RX) | PZEM TX |
| GPIO3 (UART1_TX) | PZEM RX |
| GPIO9 | BUTTON |
| GPIO8 | RGB |

![ESP32-C6 GEM prototype](/Docu/ESP32-C6-DevKit-PZEM-Connection.jpg)

## Grid-Energy-Meter-WiFi-ESP32-PZEM _(ESPHome)_

_ESPHome_'s [Peacefair PZEM-004T V3 Energy Monitor](https://esphome.io/components/sensor/pzemac/) component provides the simplest `PZEM Energy Meter` _WiFi_ integration.

Many devices are capable of both _WiFi_ and _UART_, so there is little need to add further information. On the image below, for example, it is showed a _PZEM_ with an _ESP32-C3_ prototype and a setup on a real placement to measure the mains energy.

![ESP32-C3 GEM prototype](/Docu/ESP32-C3-PZEM-Proto.jpg)

![ESP32-C3 metering via ESPHome](/Docu/ESP32-C3-PZEM-Installed.jpg)

The [./ESPHome/(TBD)]() folder contains a ready-to-use `.yaml` configuration.

Regarding the _OTA_ updates there no need to add any info, as all the process in this case will be managed by _ESPHome_ itself.

## Grid-Energy-Meter-Zigbee-ESP32-PZEM

![ESP32-C6 metering via Zigbee](/Docu/ESP32-C6-PZEM-Zigbee-installed.jpg)

### Firmware

The firmware is an _ESP-IDF_ application for the _ESP32-C6_. The `C++` entry point is in _main/main.cpp_ by calling `grid_energy_meter_zigbee_init()`.

```mermaid
flowchart TD
    APP["app_main()<br/>main/main.cpp"] --> GEM["grid_energy_meter_zigbee_init()<br/>grid_energy_meter_zigbee.c"]

    GEM --> SW["GPIO switch driver"]
    GEM --> PZEM["PZEM UART driver"]
    GEM --> RGB["RGB LED driver"]

    GEM --> ZBTASK["Zigbee task"]
    GEM --> METERTASK["Meter task"]

    ZBTASK --> ZBSTACK["ESP Zigbee stack"]
    ZBSTACK --> EP1["Endpoint 1<br/>Electrical meter"]
    ZBSTACK --> EP2["Endpoint 2<br/>Dimmable RGB light"]
    ZBSTACK --> OTA["OTA cluster client"]

    METERTASK -->|UART1 at 9600 baud| PZEM
    PZEM -->|Modbus RTU| DEVICE["PZEM-004T"]
    METERTASK --> EP1
    ZBTASK <-->|ZCL attribute callbacks| EP2
    EP2 --> RGB

    SW -->|short/long press| ZBTASK
    OTA -->|OTA image| FLASH["Inactive OTA partition"]
```

#### Startup and tasks

`grid_energy_meter_zigbee_init()` performs:

1. Initializes the default NVS partition and the dedicated `zb_storage` partition.
1. Configures GPIO9 with `esp_switch_driver`, which scans the button every 10 ms, applies debounce, and reports states. A 1-second long press is used for factory reset.
1. Configures UART1 for the PZEM-004T at 9600 baud, 8-N-1, using GPIO2 as RX and GPIO3 as TX.
1. Initializes the WS2812 RGB LED on GPIO8.
1. Creates a one-shot timer to retry Zigbee network steering.
1. Creates two FreeRTOS tasks:
   - `zigbee`, priority 5: owns the Zigbee stack and application callbacks.
   - `meter`, priority 4: is the only task that accesses the PZEM UART.

Board pin and peripheral constants are centralized in `components/board_config/board_config.h`.

#### Zigbee node and endpoints

The `zigbee_task` initializes the stack as a Zigbee router, creates the application device description, and registers:

- **Endpoint 1 — mains power outlet and energy meter:** exposes Electrical Measurement and Metering clusters, plus an On/Off cluster repurposed to request kWh reset.
- **Endpoint 2 — dimmable color light:** accepts On/Off, Level Control, Hue/Saturation, and XY color attributes. The firmware converts the last-selected XY or HS color representation to RGB and sends it to the WS2812 driver.
- **OTA client cluster:** attached to endpoint 1; it declares the current firmware version and handles Zigbee OTA downloads.

The Zigbee action callback dispatches OTA messages first. ZCL Set-Attribute messages for endpoint 2 update the RGB light, while messages for the energy endpoint are checked for the kWh reset command.

```mermaid
sequenceDiagram
    participant Z2M as Zigbee2MQTT / Coordinator
    participant ZBS as ESP Zigbee stack
    participant CB as ZCL callback
    participant METER as meter_task
    participant PZEM as PZEM-004T

    ZBS->>ZBS: Network initialization / steering
    Z2M->>ZBS: Write electrical/light attribute
    ZBS->>CB: Set-attribute callback
    CB->>METER: Record kWh reset request

    loop Every 5 seconds
        METER->>PZEM: Modbus read-input-registers request
        PZEM-->>METER: 10 register values + CRC
        METER->>ZBS: Update Zigbee electrical and metering attributes
        ZBS-->>Z2M: Attribute reports / pollable values
    end
```

#### PZEM measurement and kWh reset

`esp_pzem_driver.c` implements the _PZEM-004T Modbus RTU_ protocol directly over _ESP-IDF_ UART. It:

- Flushes UART input before each transaction.
- Sends function `0x04` to read 10 input registers.
- Reads the response frame, validates the Modbus CRC, and rejects timeout, invalid-response, and device-error frames.
- Decodes voltage, current, active power, energy, frequency, power factor, and alarm state.
- Uses function `0x42` to reset the PZEM accumulated energy.

The meter task starts only after the Zigbee stack is running and polls every 5 seconds. It converts PZEM engineering units into ZCL values before updating the endpoint attributes:

| ZCL cluster | Published value |
|---|---|
| Electrical Measurement | Voltage, RMS current, active power, frequency, power factor |
| Metering | Active demand and cumulative summation |

When a Zigbee On/Off write sets the reset attribute, `meter_task` consumes the atomic reset request, executes `esp_pzem_driver_resetkWh()`, and then clears the Zigbee On/Off attribute.

#### Commissioning and network recovery

The Zigbee task starts as an EZB router. On first startup it enters initialization and then network steering. On reboot it rejoins the previous network when available. If steering fails, a 5 second timer restarts the steering process. Every successful steering operation or reboot calls `zb_ota_confirm_image()` to confirm an OTA firmware image and cancel automatic rollback.

A long press on GPIO9 queues a Zigbee factory reset onto the Zigbee task queue. The callback calls `esp_zigbee_factory_reset()`, which forgets the network and restarts the device.

#### Zigbee OTA updates

The OTA implementation is in `components/esp_zigbee_driver/zigbee_ota.c`. It uses the OTA upgrade client progress callbacks to:

1. Open the next ESP-IDF OTA partition and create an OTA file parser.
1. Parse the Zigbee OTA container and write the upgrade-image element to the inactive partition.
1. Validate and mark the image for boot by setting the OTA boot partition.
1. Restart the ESP32-C6 after a successful finish callback.

The OTA client block size is 223 bytes, with an OTA download block size selected for the Zigbee network. The client advertises manufacturer ID `0x131B`, image type `0x0001`, and `ZB_OTA_FILE_VERSION` from `zigbee_ota.h`.

### Home-Assistant integration

By adding an External Converter `.mjs` it is possible to effectively integrate the _Grid Energy Meter_ on _Home-Assistant_.

![ESP32-C6 meter Zigbee Home-Assistant integration](/Docu/Zigbee2MQTT-external-converter.png)

The content of this External Converter can be found in [this file](FP-GEM-V0.mjs).

### _Zigbee_ OTA Updates

_OTA_ updates through _Zigbee_ requires:
 1. Generating an image which could be sent using this protocol.
 1. Sending the image via _Zigbee_ on _Zigbee2MQTT_.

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
