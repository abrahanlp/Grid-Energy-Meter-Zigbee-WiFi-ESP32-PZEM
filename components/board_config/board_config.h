#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "driver/gpio.h"
#include "driver/uart.h"

namespace board {
    // RGB WS2818
    constexpr gpio_num_t LED_GPIO = GPIO_NUM_8;
    constexpr int LED_COUNT = 1;
    
    // PZEM Energy Monitor
    constexpr gpio_num_t PZEM_RX = GPIO_NUM_2;
    constexpr gpio_num_t PZEM_TX = GPIO_NUM_3;
    constexpr uart_port_t PZEM_UART = UART_NUM_1;

}

#endif
