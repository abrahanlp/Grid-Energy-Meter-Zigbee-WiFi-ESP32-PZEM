#include "zigbee_ota.h"

#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "ota_file_parser.h"

static const char *TAG = "ZB_OTA";

static const esp_partition_t    *s_part;
static esp_zb_ota_file_parser_t *s_parser;
static esp_ota_handle_t          s_handle;
static bool s_open;
static bool s_applied;

static void cleanup(void)
{
    if(s_open){
        esp_ota_abort(s_handle);
        s_open = false;
    }

    esp_zb_free_ota_file_parser(s_parser);
    s_parser = NULL;
}

static esp_err_t ota_begin(uint32_t image_size)
{
    cleanup();
    s_applied = false;
    s_part = esp_ota_get_next_update_partition(NULL);
    if(!s_part){
        return ESP_ERR_NOT_FOUND;
    }

    s_parser = esp_zb_create_ota_file_parser(image_size);
    if(!s_parser){
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = esp_ota_begin(s_part, OTA_WITH_SEQUENTIAL_WRITES, &s_handle);
    s_open = (err == ESP_OK);

    return err;
}

static esp_err_t ota_write(uint8_t *block, uint32_t size)
{
    if(!s_open || !s_parser){
        return ESP_ERR_INVALID_STATE;
    }

    esp_zb_ota_file_parser_setup(s_parser, size, block);
    esp_err_t ret;

    while((ret = esp_zb_ota_file_parser_process(s_parser)) == ESP_ERR_NOT_FINISHED){
        if (!esp_zb_ota_file_parser_is_element_value(s_parser) || s_parser->element.type != UPGRADE_IMAGE) {
            continue;
        }

        if(s_parser->element.total > s_part->size){
            return ESP_ERR_INVALID_SIZE;
        }

        esp_err_t err = esp_ota_write(s_handle, s_parser->element.val, s_parser->element.length);
        if(err != ESP_OK){
            return err;
        }
    }

    return ret;
}

static esp_err_t ota_apply(void)
{
    if(!s_open){
        return ESP_ERR_INVALID_STATE;
    }

    s_open = false;
    esp_err_t err = esp_ota_end(s_handle);
    if(err == ESP_OK){
        err = esp_ota_set_boot_partition(s_part);
    }

    s_applied = (err == ESP_OK);
    return err;
}

static void on_progress(ezb_zcl_ota_upgrade_client_progress_message_t *m)
{
    esp_err_t ret = ESP_OK;

    switch (m->in.progress) {
    case EZB_ZCL_OTA_UPGRADE_PROGRESS_START:
        ESP_LOGI(TAG, "Start: v0x%08lx, %lu bytes", (unsigned long)m->in.start.file_version, (unsigned long)m->in.start.image_size);
        ret = ota_begin(m->in.start.image_size);
        break;
    case EZB_ZCL_OTA_UPGRADE_PROGRESS_RECEIVING:
        ret = ota_write(m->in.receiving.block, m->in.receiving.block_size);
        break;
    case EZB_ZCL_OTA_UPGRADE_PROGRESS_CHECK:
        ret = esp_zb_ota_file_parser_check(s_parser);
        break;
    case EZB_ZCL_OTA_UPGRADE_PROGRESS_APPLY:
        ret = ota_apply();
        break;
    case EZB_ZCL_OTA_UPGRADE_PROGRESS_FINISH:
        if (s_applied) esp_restart();
        ret = ESP_FAIL;
        break;
    case EZB_ZCL_OTA_UPGRADE_PROGRESS_ABORT:
        ESP_LOGW(TAG, "Abort");
        cleanup();
        break;
    default:
        break;
    }

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "OTA Fail: %s", esp_err_to_name(ret));
        cleanup();
    }
    m->out.result = ret == ESP_OK ? EZB_ZCL_STATUS_SUCCESS : EZB_ZCL_STATUS_ABORT;
}

esp_err_t zb_ota_add_cluster(ezb_af_ep_desc_t ep_desc)
{
    ezb_zcl_ota_upgrade_cluster_client_config_t cfg = {
        .upgrade_server_id    = EZB_ZCL_OTA_UPGRADE_UPGRADE_SERVER_ID_DEFAULT_VALUE,
        .file_offset          = 0,
        .image_upgrade_status = EZB_ZCL_OTA_UPGRADE_IMAGE_UPGRADE_STATUS_DEFAULT_VALUE,
        .manufacturer_id      = ZB_OTA_MANUF_CODE,
        .image_type_id        = ZB_OTA_IMAGE_TYPE,
    };

    ezb_zcl_cluster_desc_t desc = ezb_zcl_ota_upgrade_create_cluster_desc(&cfg, EZB_ZCL_CLUSTER_CLIENT);

    uint32_t version = ZB_OTA_FILE_VERSION;
    ESP_ERROR_CHECK(ezb_zcl_ota_upgrade_cluster_desc_add_attr(desc, EZB_ZCL_ATTR_OTA_UPGRADE_CURRENT_FILE_VERSION_ID, &version));
    
    return esp_zigbee_err_to_esp(ezb_af_endpoint_add_cluster_desc(ep_desc, desc));
}

void zb_ota_start(uint8_t ep_id)
{
    ezb_zcl_ota_upgrade_set_download_block_size(ep_id, 223);
}

bool zb_ota_handle_action(ezb_zcl_core_action_callback_id_t id, void *message)
{
    switch (id) {
    case EZB_ZCL_CORE_OTA_UPGRADE_CLIENT_PROGRESS_CB_ID:
        on_progress(message);
        return true;
    case EZB_ZCL_CORE_OTA_UPGRADE_QUERY_NEXT_IMAGE_RSP_CB_ID: {
        ezb_zcl_ota_upgrade_query_next_image_rsp_message_t *m = message;
        m->out.result = EZB_ZCL_STATUS_SUCCESS;
        return true;
    }
    default:
        return false;
    }
}

void zb_ota_confirm_image(void)
{
    esp_ota_img_states_t state;
    
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
        state == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG, "Firmware checked");
    }
}
