idf_component_register(SRCS "esp_pzem_driver.c"
                    INCLUDE_DIRS "."
                    REQUIRES
                        esp_driver_uart
                        esp_driver_gpio
)
