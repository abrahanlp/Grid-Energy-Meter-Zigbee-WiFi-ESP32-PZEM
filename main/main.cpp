#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "grid_energy_meter_zigbee.h"

extern "C" void app_main(void)
{
    ESP_ERROR_CHECK(grid_energy_meter_zigbee_init());
}
