#include "esp_switch_driver.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SWITCH_SAMPLE_PERIOD_MS 10
#define SWITCH_DEBOUNCE_SAMPLES 3
#define SWITCH_TASK_STACK_SIZE 2048

static gpio_num_t s_pin;
static TickType_t s_long_press_ticks;
static esp_switch_event_callback_t s_callback;
static void *s_callback_arg;
static TaskHandle_t s_task;

static void switch_task(void *arg)
{
    int stable_level = gpio_get_level(s_pin);
    int candidate_level = stable_level;
    uint8_t candidate_samples = 0;
    bool pressed = false;
    bool long_press_reported = false;
    TickType_t press_started = 0;
    const TickType_t sample_period = pdMS_TO_TICKS(SWITCH_SAMPLE_PERIOD_MS);

    while(true){
        int level = gpio_get_level(s_pin);
        if(level == stable_level){
            candidate_level = stable_level;
            candidate_samples = 0;
        }else{
            if(level != candidate_level){
                candidate_level = level;
                candidate_samples = 1;
            }else if(++candidate_samples >= SWITCH_DEBOUNCE_SAMPLES){
                stable_level = candidate_level;
                candidate_samples = 0;

                if(stable_level == 0){
                    pressed = true;
                    long_press_reported = false;
                    press_started = xTaskGetTickCount();
                }else if (pressed){
                    if(!long_press_reported){
                        s_callback(s_pin, ESP_SWITCH_EVENT_SHORT_PRESS, s_callback_arg);
                    }
                    pressed = false;
                }
            }
        }

        if(pressed && !long_press_reported && (xTaskGetTickCount() - press_started) >= s_long_press_ticks){
            long_press_reported = true;
            s_callback(s_pin, ESP_SWITCH_EVENT_LONG_PRESS, s_callback_arg);
        }

        vTaskDelay(sample_period);
    }
}

esp_err_t esp_switch_driver_init(gpio_num_t pin, uint32_t long_press_ms, esp_switch_event_callback_t callback, void *arg)
{
    if(pin < 0 || pin >= GPIO_NUM_MAX || long_press_ms == 0 || callback == NULL){
        return ESP_ERR_INVALID_ARG;
    }
    if(s_task != NULL){
        return ESP_ERR_INVALID_STATE;
    }

    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    esp_err_t err = gpio_config(&config);
    if(err != ESP_OK){
        return err;
    }

    s_pin = pin;
    s_long_press_ticks = pdMS_TO_TICKS(long_press_ms);
    if(s_long_press_ticks == 0){
        s_long_press_ticks = 1;
    }

    s_callback = callback;
    s_callback_arg = arg;

    if(xTaskCreate(switch_task, "switch", SWITCH_TASK_STACK_SIZE, NULL, 4, &s_task) != pdPASS){
        s_task = NULL;
        gpio_reset_pin(pin);
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}
