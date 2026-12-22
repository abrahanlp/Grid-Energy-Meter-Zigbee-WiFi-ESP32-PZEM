#ifndef ESP_RGB_DRIVER_H
#define ESP_RGB_DRIVER_H

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t esp_rgb_driver_init(int led_pin, uint32_t led_count);
esp_err_t esp_rgb_driver_deinit(void);
esp_err_t esp_rgb_driver_set_color(uint32_t index, uint32_t red, uint32_t green, uint32_t blue);
esp_err_t esp_rgb_driver_turn_on(void);
esp_err_t esp_rgb_driver_turn_off(void);

#ifdef __cplusplus
}
#endif

#endif
