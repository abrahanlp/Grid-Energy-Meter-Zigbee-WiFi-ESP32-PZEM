idf_component_register(
    SRCS "esp_switch_driver.c"
    INCLUDE_DIRS "."
    REQUIRES
        esp_driver_gpio
)