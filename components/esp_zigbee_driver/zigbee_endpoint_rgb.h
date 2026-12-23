#ifndef ZIGBEE_ENDPOINT_RGB_H
#define ZIGBEE_ENDPOINT_RGB_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "esp_zigbee.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Called from the Zigbee task. r, g, b already include the brightness level. */
typedef void (*zigbee_rgb_cb_t)(bool on, uint8_t r, uint8_t g, uint8_t b);

/* Add the color dimmable light endpoint. Call before esp_zigbee_start(). */
esp_err_t zigbee_endpoint_rgb_create(ezb_af_device_desc_t device, uint8_t ep_id,
                                     zigbee_rgb_cb_t cb);

/* Returns true if the message belonged to this endpoint. */
bool zigbee_endpoint_rgb_handle_set_attr(const ezb_zcl_set_attr_value_message_t *msg);

#ifdef __cplusplus
}
#endif

#endif
