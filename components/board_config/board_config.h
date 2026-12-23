#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "driver/gpio.h"
#include "driver/uart.h"

// RGB WS2818
static const gpio_num_t BOARD_LED_GPIO      = GPIO_NUM_8;
static const int        BOARD_LED_COUNT     = 1;

// PZEM Energy Monitor
static const gpio_num_t BOARD_PZEM_RX       = GPIO_NUM_2;
static const gpio_num_t BOARD_PZEM_TX       = GPIO_NUM_3;
static const uart_port_t BOARD_PZEM_UART    = UART_NUM_1;

// ZIGBEE reset button
//static const gpio_num_t BOARD_ZB_RESET      = GPIO_NUM_9;

#endif
