#include "esp_rgb_driver.h"

#include "esp_log.h"

#include "led_strip.h"
#include <string.h>
#include <stdbool.h>

static esp_err_t esp_rgb_driver_onoff(bool onOff);

static const char *TAG = "RGB_DRV";

static led_strip_handle_t strip;
static led_strip_config_t strip_config;
static uint32_t pixel_count;

esp_err_t esp_rgb_driver_init(int led_pin, uint32_t led_count)
{
    if (led_count == 0) {
        return ESP_ERR_INVALID_ARG;
    }

    memset(&strip_config, 0, sizeof(strip_config));

    strip_config.strip_gpio_num = led_pin;
    strip_config.max_leds = led_count;
    strip_config.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
    strip_config.led_model = LED_MODEL_WS2812;

    led_strip_rmt_config_t rmt_config = {
        .resolution_hz = 10 * 1000 * 1000, // 10 MHz
        .flags.with_dma = false,
    };

    esp_err_t err = led_strip_new_rmt_device(&strip_config, &rmt_config, &strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NEW_RMT DEV %s", esp_err_to_name(err));
        return err;
    }

    err = led_strip_clear(strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "STRIP_CLEAR_INIT %s", esp_err_to_name(err));
        led_strip_del(strip);
        strip = NULL;
        return err;
    }

    pixel_count = led_count;
    return ESP_OK;
}

esp_err_t esp_rgb_driver_set_color(uint32_t index, uint32_t red, uint32_t green, uint32_t blue)
{
    if (strip == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    if (index >= pixel_count || red > UINT8_MAX || green > UINT8_MAX || blue > UINT8_MAX) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = led_strip_set_pixel(strip, index, red, green, blue);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SET_PIXEL %s", esp_err_to_name(err));
        return err;
    }

    err = led_strip_refresh(strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SET_REFRESH %s", esp_err_to_name(err));
    }

    return err;
}

esp_err_t esp_rgb_driver_turn_on(void)
{
    return esp_rgb_driver_onoff(true);
}

esp_err_t esp_rgb_driver_turn_off(void)
{
    return esp_rgb_driver_onoff(false);
}

esp_err_t esp_rgb_driver_deinit(void)
{
    esp_err_t err_clr = led_strip_clear(strip);
    esp_err_t err_del = led_strip_del(strip);
    
    strip = NULL;
    pixel_count = 0;

    if (err_clr != ESP_OK || err_del != ESP_OK) {
        return ESP_ERR_INVALID_RESPONSE;
    }

    return ESP_OK;
}

static esp_err_t esp_rgb_driver_onoff(bool onOff)
{
    if (strip == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    if (!onOff) {
        esp_err_t err = led_strip_clear(strip);
        if (err != ESP_OK) {
            return err;
        }

        return ESP_OK;
    }

    esp_err_t err = led_strip_refresh(strip);

    return err;
}
