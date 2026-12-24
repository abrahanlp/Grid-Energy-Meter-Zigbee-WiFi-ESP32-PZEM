#ifndef ESP_SWITCH_DRIVER_H
#define ESP_SWITCH_DRIVER_H

#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum{
    ESP_SWITCH_EVENT_SHORT_PRESS,
    ESP_SWITCH_EVENT_LONG_PRESS,
}esp_switch_event_t;

typedef void (*esp_switch_event_callback_t)(gpio_num_t pin, esp_switch_event_t event, void *arg);

esp_err_t esp_switch_driver_init(gpio_num_t pin, uint32_t long_press_ms, esp_switch_event_callback_t callback, void *arg);

#ifdef __cplusplus
}
#endif

#endif