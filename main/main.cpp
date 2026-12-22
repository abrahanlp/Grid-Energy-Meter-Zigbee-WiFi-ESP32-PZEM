#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "board_config.h"
#include "esp_rgb_driver.h"
#include "esp_pzem_driver.h"

static const char *TAG = "MAIN";

extern "C" void app_main(void)
{
    esp_rgb_driver_init(board::LED_GPIO, board::LED_COUNT);
    esp_pzem_driver_init(board::PZEM_UART, board::PZEM_TX, board::PZEM_RX);

    uint8_t i = 0, j = 0, k = 0;
    esp_err_t err;

    do{
        vTaskDelay(pdMS_TO_TICKS(1000));
        
        PZEM_Data_t d;
        err = esp_pzem_driver_read(&d);
        if(err == ESP_OK){
            ESP_LOGI(TAG, "%.1f V  %.3f A  %.1f W  %.3f kWh  %.1f Hz  PF %.2f",
                     d.voltage, d.current, d.power, d.energy,
                     d.frequency, d.power_factor);
        }

        err = esp_rgb_driver_set_color(0, i, j, k);
        j++;
    }while(err == ESP_OK);

}
