#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "board_config.h"
#include "esp_rgb_driver.h"

static const char *TAG = "MAIN";

extern "C" void app_main(void)
{
    esp_rgb_driver_init(board::LED_GPIO, board::LED_COUNT);

    uint8_t i = 0, j = 0, k = 0;
    esp_err_t err;

    do{
        vTaskDelay(pdMS_TO_TICKS(1000));
        err = esp_rgb_driver_set_color(0, i, j, k);
        j++;
    }while(err == ESP_OK);

}
