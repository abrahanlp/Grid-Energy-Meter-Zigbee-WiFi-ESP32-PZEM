#ifndef ESP_PZEM_DRIVER_H
#define ESP_PZEM_DRIVER_H

#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/uart.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float voltage;
    float current;
    float power;
    float energy;
    float frequency;
    float power_factor;
    bool  alarm;
} PZEM_Data_t;

esp_err_t esp_pzem_driver_init(uart_port_t uart_num, gpio_num_t tx_pin, gpio_num_t rx_pin);
esp_err_t esp_pzem_driver_deinit(void);

esp_err_t esp_pzem_driver_read(PZEM_Data_t *pzem_data);
esp_err_t esp_pzem_driver_resetkWh(void);

#ifdef __cplusplus
}
#endif

#endif
