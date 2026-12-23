#ifndef ZIGBEE_ENDPOINT_ENERGY_H
#define ZIGBEE_ENDPOINT_ENERGY_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "esp_zigbee.h"

#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    float voltage;
    float current;
    float power;
    float energy;
    float frequency;
    float power_factor;
} zigbee_energy_data_t;

/* Add the energy monitor endpoint. Call before esp_zigbee_start(). */
esp_err_t zigbee_endpoint_energy_create(ezb_af_device_desc_t device, uint8_t ep_id);

/* Publish new readings. Call from an application task (takes the Zigbee lock). */
esp_err_t zigbee_endpoint_energy_update(const zigbee_energy_data_t *data);

/* True once after the network asked for an energy reset (On command). */
bool zigbee_endpoint_energy_take_reset_request(void);

/* Set the On/Off attribute back to Off after handling a reset. */
esp_err_t zigbee_endpoint_energy_reset_done(void);

/* Returns true if the message belonged to this endpoint. */
bool zigbee_endpoint_energy_handle_set_attr(const ezb_zcl_set_attr_value_message_t *msg);

#ifdef __cplusplus
}
#endif

#endif
