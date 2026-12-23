idf_component_register(
    SRCS
        "zigbee_endpoint_energy.c"
        "zigbee_endpoint_rgb.c"
    INCLUDE_DIRS "."
    REQUIRES 
        espressif__esp-zigbee-lib
)
