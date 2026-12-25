#include "grid_energy_meter_zigbee.h"

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_zigbee.h"
#include "ezbee/app_signals.h"
#include "ezbee/bdb.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "board_config.h"
#include "esp_pzem_driver.h"
#include "esp_rgb_driver.h"
#include "esp_switch_driver.h"
#include "zigbee_endpoint_energy.h"
#include "zigbee_endpoint_rgb.h"
#include "zigbee_ota.h"

#define ENDPOINT_ENERGY 1
#define ENDPOINT_RGB    2
#define POLL_PERIOD_MS  5000
#define RETRY_US        (5 * 1000 * 1000)

static const char *TAG = "GEM_ZB";
static esp_timer_handle_t s_retry_timer;

static void factory_reset(void *arg)
{
    ESP_LOGW(TAG, "Forgetting Zigbee network and restarting");
    esp_zigbee_factory_reset();
}

static void on_switch_event(gpio_num_t pin, esp_switch_event_t event, void *arg)
{
    ESP_LOGD(TAG, "Switch %s press", event == ESP_SWITCH_EVENT_LONG_PRESS ? "long" : "short");

    switch(event)
    {
    case ESP_SWITCH_EVENT_SHORT_PRESS:
        /* code */
        break;
    
    case ESP_SWITCH_EVENT_LONG_PRESS:
    {
        esp_err_t err = esp_zigbee_task_queue_post(factory_reset, NULL);
        
        if(err != ESP_OK){
            ESP_LOGE(TAG, "Failed to queue Zigbee factory reset: %s", esp_err_to_name(err));
        }
        break;
    }
    default:
        break;
    }
}

/* ---------- RGB: Zigbee -> LED ---------- */

static void on_rgb_change(bool on, uint8_t r, uint8_t g, uint8_t b)
{
    esp_err_t err = ESP_OK;
    if(on){
        for(uint32_t i = 0; i < BOARD_LED_COUNT && err == ESP_OK; i++){
            err = esp_rgb_driver_set_color(i, r, g, b);
        }
        if(err == ESP_OK){
            err = esp_rgb_driver_turn_on();
        }
    }else{
        err = esp_rgb_driver_turn_off();
    }
    if(err != ESP_OK){
        ESP_LOGW(TAG, "RGB update failed: %s", esp_err_to_name(err));
    }
}

/* ---------- Zigbee callbacks ---------- */

static void zcl_action_handler(ezb_zcl_core_action_callback_id_t id, void *message)
{
    if(zb_ota_handle_action(id, message)){
        return;
    }

    if(id != EZB_ZCL_CORE_SET_ATTR_VALUE_CB_ID || !message){
        return;
    }

    const ezb_zcl_set_attr_value_message_t *msg = message;
    if(!zigbee_endpoint_rgb_handle_set_attr(msg)){
        zigbee_endpoint_energy_handle_set_attr(msg);
    }
}

static void steer(void)
{
    ezb_bdb_start_top_level_commissioning(EZB_BDB_MODE_NETWORK_STEERING);
}

static void retry_steering(void *arg)
{
    if(esp_zigbee_lock_acquire(portMAX_DELAY)){
        steer();
        esp_zigbee_lock_release();
    }
}

static bool app_signal_handler(const ezb_app_signal_t *signal)
{
    ezb_app_signal_type_t type = ezb_app_signal_get_type(signal);

    switch(type){
    case EZB_ZDO_SIGNAL_SKIP_STARTUP:
        ezb_bdb_start_top_level_commissioning(EZB_BDB_MODE_INITIALIZATION);
        return true;

    case EZB_BDB_SIGNAL_DEVICE_FIRST_START:
    case EZB_BDB_SIGNAL_DEVICE_REBOOT:
    {
        const ezb_bdb_signal_simple_params_t *p = ezb_app_signal_get_params(signal);
        if(p->status != EZB_BDB_STATUS_SUCCESS){
            ESP_LOGW(TAG, "Initialization failed (status %d)", p->status);
            ezb_bdb_start_top_level_commissioning(EZB_BDB_MODE_INITIALIZATION);
        }else if(type == EZB_BDB_SIGNAL_DEVICE_FIRST_START){
            steer();
        }else{
            zb_ota_confirm_image();
            ESP_LOGI(TAG, "Rejoined network");
        }
        return true;
    }

    case EZB_BDB_SIGNAL_STEERING: {
        const ezb_bdb_signal_simple_params_t *p = ezb_app_signal_get_params(signal);
        if(p->status == EZB_BDB_STATUS_SUCCESS){
            zb_ota_confirm_image();
            ESP_LOGI(TAG, "Joined network");
        }else{
            ESP_LOGW(TAG, "No network found, retrying");
            esp_timer_start_once(s_retry_timer, RETRY_US);
        }
        return true;
    }

    default:
        return false;
    }
}

/* ---------- Tasks ---------- */

static void zigbee_task(void *arg)
{
    const esp_zigbee_config_t config = {
        .device_config = {
            .device_type = EZB_NWK_DEVICE_TYPE_ROUTER,
            .install_code_policy = false,
            .zczr_config = { .max_children = 10 },
        },
        .platform_config = {
            .storage_partition_name = "zb_storage",
            .radio_config = { .radio_mode = ESP_ZIGBEE_RADIO_MODE_NATIVE },
        },
    };
    ESP_ERROR_CHECK(esp_zigbee_init(&config));

    // TODO Update to 2.1.1 Zigbee SDK
    //ezb_secur_set_kn_method_enabled(EZB_SECUR_KN_METHOD_ECSPEKE_CURVE25519_AESMMO, false);
    //ezb_secur_set_kn_method_enabled(EZB_SECUR_KN_METHOD_ECSPEKE_CURVE25519_SHA256, false);

    ezb_af_device_desc_t device = ezb_af_create_device_desc();
    ESP_ERROR_CHECK(zigbee_endpoint_energy_create(device, ENDPOINT_ENERGY));
    ESP_ERROR_CHECK(zigbee_endpoint_rgb_create(device, ENDPOINT_RGB, on_rgb_change));

    ESP_ERROR_CHECK(zb_ota_add_cluster(ezb_af_device_get_endpoint_desc(device, ENDPOINT_ENERGY)));

    ESP_ERROR_CHECK(esp_zigbee_err_to_esp(ezb_af_device_desc_register(device)));

    ezb_zcl_core_action_handler_register(zcl_action_handler);
    ESP_ERROR_CHECK(esp_zigbee_err_to_esp(ezb_app_signal_add_handler(app_signal_handler)));

    ESP_ERROR_CHECK(esp_zigbee_start(false));
    esp_zigbee_launch_mainloop();

    esp_zigbee_deinit();
    vTaskDelete(NULL);
}

/* The only task that touches the PZEM driver */
static void meter_task(void *arg)
{
    while (!esp_zigbee_is_started()) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    TickType_t last = xTaskGetTickCount();
    while(true){
        if(zigbee_endpoint_energy_take_reset_request()){
            esp_err_t err = esp_pzem_driver_resetkWh();
            ESP_LOGI(TAG, "Energy reset: %s", esp_err_to_name(err));
            zigbee_endpoint_energy_reset_done();
        }

        PZEM_Data_t pzem;
        esp_err_t err = esp_pzem_driver_read(&pzem);
        if(err == ESP_OK){
            const zigbee_energy_data_t data = {
                .voltage = pzem.voltage,
                .current = pzem.current,
                .power = pzem.power,
                .energy = pzem.energy,
                .frequency = pzem.frequency,
                .power_factor = pzem.power_factor,
            };
            zigbee_endpoint_energy_update(&data);
        } else {
            ESP_LOGW(TAG, "PZEM read failed: %s", esp_err_to_name(err));
        }
        vTaskDelayUntil(&last, pdMS_TO_TICKS(POLL_PERIOD_MS));
    }
}

esp_err_t grid_energy_meter_zigbee_init(void)
{
    ESP_RETURN_ON_ERROR(nvs_flash_init(), TAG, "nvs");
    ESP_RETURN_ON_ERROR(nvs_flash_init_partition("zb_storage"), TAG, "zb_storage");

    ESP_RETURN_ON_ERROR(esp_switch_driver_init(BOARD_SWITCH_0, 1000, on_switch_event, NULL), TAG, "switch");
    ESP_RETURN_ON_ERROR(esp_pzem_driver_init(BOARD_PZEM_UART, BOARD_PZEM_TX, BOARD_PZEM_RX), TAG, "pzem");
    ESP_RETURN_ON_ERROR(esp_rgb_driver_init(BOARD_LED_GPIO, BOARD_LED_COUNT), TAG, "rgb");

    const esp_timer_create_args_t timer_args = {
        .callback = retry_steering,
        .name = "zb_retry",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &s_retry_timer), TAG, "timer");

    if (xTaskCreate(zigbee_task, "zigbee", 8192, NULL, 5, NULL) != pdPASS ||
        xTaskCreate(meter_task, "meter", 4096, NULL, 4, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}
