idf_component_register(
    SRCS "grid_energy_meter_zigbee.c"
    INCLUDE_DIRS "."
    REQUIRES 
        board_config
        esp_pzem_driver
        esp_rgb_driver
        esp_switch_driver
        esp_zigbee_driver
        esp_switch_driver
        espressif__esp-zigbee-lib
        nvs_flash
        esp_timer
)