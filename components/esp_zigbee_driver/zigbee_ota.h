#ifndef ZIGBEE_OTA_H
#define ZIGBEE_OTA_H

#include <stdbool.h>
#include "esp_err.h"
#include "esp_zigbee.h"
#include "ezbee/zcl/cluster/ota_upgrade.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ZB_OTA_MANUF_CODE   0x131B      // Espressif Systems CSA code
#define ZB_OTA_IMAGE_TYPE   0x0001
#define ZB_OTA_FILE_VERSION 0x00000001  // TODO UPDATE EVERY RELEASE

esp_err_t zb_ota_add_cluster(ezb_af_ep_desc_t ep_desc);

void zb_ota_start(uint8_t ep_id);

bool zb_ota_handle_action(ezb_zcl_core_action_callback_id_t id, void *message);

void zb_ota_confirm_image(void);

#ifdef __cplusplus
extern "C" {
#endif

#endif
