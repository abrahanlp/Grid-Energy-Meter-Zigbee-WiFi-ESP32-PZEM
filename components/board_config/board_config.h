#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

#include "driver/gpio.h"

namespace board {
    // RGB WS2818
    constexpr gpio_num_t LED_GPIO = GPIO_NUM_8;
    constexpr int LED_COUNT = 1;
}

#endif
