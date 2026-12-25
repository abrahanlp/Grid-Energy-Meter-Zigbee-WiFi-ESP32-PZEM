idf_component_register(
    SRCS
        "zigbee_endpoint_energy.c"
        "zigbee_endpoint_rgb.c"
        "zigbee_ota.c"
        "ota_file_parser.c"
    INCLUDE_DIRS "."
    REQUIRES 
        espressif__esp-zigbee-lib
        app_update
)
