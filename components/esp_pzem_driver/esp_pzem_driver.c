/* PZEM-004T v3.0 driver (Modbus RTU, 9600 8N1) */
#include "esp_pzem_driver.h"

#include "esp_log.h"
#include "sdkconfig.h"

#define PZEM_ADDR          0xF8   // General address
#define CMD_READ_INPUT     0x04
#define CMD_RESET_ENERGY   0x42
#define ERROR_FLAG         0x80

#define REG_COUNT          10
#define READ_RESP_LEN      (3 + 2 * REG_COUNT + 2)
#define ERR_RESP_LEN       5
#define RESET_RESP_LEN     4
#define RX_BUF_SIZE        256

#define TIMEOUT_TICKS      ((200 * CONFIG_FREERTOS_HZ) / 1000)

static const char *TAG = "PZEM";

static uart_port_t s_uart;
static bool s_initialized;

static uint16_t crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFF;
    while(len--){
        crc ^= *data++;
        for(int i = 0; i < 8; i++){
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
        }
    }
    return crc;
}

static void append_crc(uint8_t *frame, size_t payload_len)
{
    uint16_t crc = crc16(frame, payload_len);
    frame[payload_len] = crc & 0xFF;
    frame[payload_len + 1] = crc >> 8;
}

static bool crc_ok(const uint8_t *frame, size_t len)
{
    uint16_t crc = crc16(frame, len - 2);
    return frame[len - 2] == (crc & 0xFF) && frame[len - 1] == (crc >> 8);
}

static esp_err_t receive(uint8_t *buf, size_t len)
{
    int n = uart_read_bytes(s_uart, buf, len, TIMEOUT_TICKS);
    if(n < 0){
        return ESP_FAIL;
    }
    return ((size_t)n == len) ? ESP_OK : ESP_ERR_TIMEOUT;
}

static esp_err_t transaction(const uint8_t *req, size_t req_len, uint8_t *resp, size_t resp_len)
{
    esp_err_t err = uart_flush_input(s_uart);
    if(err != ESP_OK){
        return err;
    }
    if(uart_write_bytes(s_uart, req, req_len) != (int)req_len){
        return ESP_FAIL;
    }
    err = uart_wait_tx_done(s_uart, TIMEOUT_TICKS);
    if(err != ESP_OK){
        return err;
    }

    /* The first 4 bytes tell us whether it is an error frame */
    err = receive(resp, 4);
    if(err != ESP_OK){
        return err;
    }

    bool is_error = resp[1] == (req[1] | ERROR_FLAG);
    size_t total = is_error ? ERR_RESP_LEN : resp_len;
    if(total > 4){
        err = receive(resp + 4, total - 4);
        if(err != ESP_OK){
            return err;
        }
    }

    if(!crc_ok(resp, total)){
        return ESP_ERR_INVALID_CRC;
    }

    if(is_error){
        ESP_LOGW(TAG, "Device error code 0x%02X", resp[2]);
        return ESP_FAIL;
    }
    return (resp[1] == req[1]) ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

esp_err_t esp_pzem_driver_init(uart_port_t uart_num, gpio_num_t tx_pin, gpio_num_t rx_pin)
{
    if(s_initialized){
        return ESP_ERR_INVALID_STATE;
    }

    const uart_config_t cfg = {
        .baud_rate = 9600,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t err = uart_driver_install(uart_num, RX_BUF_SIZE, 0, 0, NULL, 0);
    if(err != ESP_OK){
        return err;
    }
    err = uart_param_config(uart_num, &cfg);
    if(err == ESP_OK){
        err = uart_set_pin(uart_num, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    }
    if(err != ESP_OK){
        uart_driver_delete(uart_num);
        return err;
    }

    s_uart = uart_num;
    s_initialized = true;
    return ESP_OK;
}

esp_err_t esp_pzem_driver_deinit(void)
{
    esp_err_t err = ESP_OK;

    if(s_initialized){
        err = uart_driver_delete(s_uart);
        if(err == ESP_OK){
            s_initialized = false;
        }
    }

    return err;
}

static uint16_t reg(const uint8_t *resp, int i)
{
    return (uint16_t)((resp[3 + 2 * i] << 8) | resp[4 + 2 * i]);
}

static uint32_t reg32(const uint8_t *resp, int i)
{
    return ((uint32_t)reg(resp, i + 1) << 16) | reg(resp, i);
}

esp_err_t esp_pzem_driver_read(PZEM_Data_t *pzem_data)
{
    if(pzem_data == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    if(!s_initialized){
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t req[8] = {PZEM_ADDR, CMD_READ_INPUT, 0x00, 0x00, 0x00, REG_COUNT};
    append_crc(req, 6);
    uint8_t resp[READ_RESP_LEN];

    esp_err_t err = transaction(req, sizeof(req), resp, sizeof(resp));

    if(err != ESP_OK){
        return err;
    }

    if(resp[2] != 2 * REG_COUNT){
        return ESP_ERR_INVALID_RESPONSE;
    }

    pzem_data->voltage      = reg(resp, 0) / 10.0f;
    pzem_data->current      = reg32(resp, 1) / 1000.0f;
    pzem_data->power        = reg32(resp, 3) / 10.0f;
    pzem_data->energy       = reg32(resp, 5) / 1000.0f;   // Wh -> kWh
    pzem_data->frequency    = reg(resp, 7) / 10.0f;
    pzem_data->power_factor = reg(resp, 8) / 100.0f;
    pzem_data->alarm        = reg(resp, 9) == 0xFFFF;
    return ESP_OK;
}

esp_err_t esp_pzem_driver_resetkWh(void)
{
    if(!s_initialized){
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t req[4] = {PZEM_ADDR, CMD_RESET_ENERGY};
    append_crc(req, 2);
    uint8_t resp[ERR_RESP_LEN];

    esp_err_t err = transaction(req, sizeof(req), resp, RESET_RESP_LEN);

    return err;
}
