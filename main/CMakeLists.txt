idf_component_register(SRCS "main.cpp"
                    INCLUDE_DIRS "."
                    REQUIRES
                        board_config
                        esp_rgb_driver
                        esp_pzem_driver
)
