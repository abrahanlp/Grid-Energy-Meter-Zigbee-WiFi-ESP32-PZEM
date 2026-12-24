#include "zigbee_endpoint_energy.h"

#include <math.h>
#include <stdatomic.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

#include "ezbee/zha.h"
#include "ezbee/zcl/cluster/electrical_measurement.h"
#include "ezbee/zcl/cluster/metering.h"
#include "ezbee/zcl/zcl_type.h"

/* IDs from the Zigbee Cluster Library specification */
#define CL_ON_OFF              0x0006
#define CL_METERING            0x0702
#define CL_ELEC                0x0B04

#define AT_ON_OFF              0x0000

#define AT_SUMMATION           0x0000
#define AT_MET_MULTIPLIER      0x0301
#define AT_MET_DIVISOR         0x0302
#define AT_DEMAND              0x0400

#define AT_MEAS_TYPE           0x0000
#define AT_AC_FREQ             0x0300
#define AT_FREQ_MULT           0x0400
#define AT_FREQ_DIV            0x0401
#define AT_RMS_VOLTAGE         0x0505
#define AT_RMS_CURRENT         0x0508
#define AT_ACTIVE_POWER        0x050B
#define AT_POWER_FACTOR        0x0510
#define AT_VOLT_MULT           0x0600
#define AT_VOLT_DIV            0x0601
#define AT_CURR_MULT           0x0602
#define AT_CURR_DIV            0x0603
#define AT_POWER_MULT          0x0604
#define AT_POWER_DIV           0x0605

static const char *TAG = "ZB_E";
static uint8_t s_ep;
static atomic_bool s_reset_requested;

static esp_err_t enable_attr_reporting(ezb_zcl_cluster_desc_t cluster, uint16_t attr_id)
{
    ezb_zcl_attr_desc_t attr = ezb_zcl_cluster_get_attr_desc(cluster, attr_id, EZB_ZCL_STD_MANUF_CODE);

    if(attr == EZB_INVALID_ZCL_ATTR_DESC){
        ESP_LOGE(TAG, "Attribute 0x%04x not found", attr_id);
        return ESP_ERR_NOT_FOUND;
    }

    ezb_zcl_attr_access_t access = ezb_zcl_attr_desc_get_access(attr);

    access |= EZB_ZCL_ATTR_ACCESS_REPORTING;

    ezb_err_t err = ezb_zcl_attr_desc_set_access(attr, access);

    if(err != EZB_ERR_NONE){
        ESP_LOGE(TAG, "Cannot enable reporting for attribute 0x%04x (0x%x)", attr_id, err);
        return ESP_FAIL;
    }

    return ESP_OK;
}

static esp_err_t add_electrical_cluster(ezb_af_ep_desc_t ep)
{
    ezb_zcl_cluster_desc_t cl = ezb_zcl_electrical_measurement_create_cluster_desc(NULL, EZB_ZCL_CLUSTER_SERVER);

    /* The stack copies the initial values */
    uint16_t zero = 0, one = 1, ten = 10, hundred = 100;
    int16_t power = 0;
    int8_t pf = 0;
    const struct { uint16_t id; const void *value; } attrs[] = {
        { AT_RMS_VOLTAGE, &zero },  { AT_VOLT_MULT, &one },  { AT_VOLT_DIV, &ten },
        { AT_RMS_CURRENT, &zero },  { AT_CURR_MULT, &one },  { AT_CURR_DIV, &hundred },
        { AT_ACTIVE_POWER, &power },{ AT_POWER_MULT, &one }, { AT_POWER_DIV, &one },
        { AT_AC_FREQ, &zero },      { AT_FREQ_MULT, &one },  { AT_FREQ_DIV, &ten },
        { AT_POWER_FACTOR, &pf },
    };

    for(size_t i = 0; i < sizeof(attrs) / sizeof(attrs[0]); i++){
        // MeasurementType may already exist as a mandatory attribute
        ezb_err_t err = ezb_zcl_electrical_measurement_cluster_desc_add_attr(cl, attrs[i].id, attrs[i].value);

        if(err != EZB_ERR_NONE){
            ESP_LOGW(TAG, "electrical attr 0x%04x not added (0x%x)", attrs[i].id, err);
        }
    }

    const uint16_t reported[] = { AT_RMS_VOLTAGE, AT_RMS_CURRENT, AT_ACTIVE_POWER, AT_AC_FREQ, AT_POWER_FACTOR };

    for (size_t i = 0; i < sizeof(reported) / sizeof(reported[0]); i++) {
        if (enable_attr_reporting(cl, reported[i]) != ESP_OK) {
            ESP_LOGW(TAG, "No reporting for 0x%04x", reported[i]);
        }
    }

    return ezb_af_endpoint_add_cluster_desc(ep, cl) == EZB_ERR_NONE ? ESP_OK : ESP_FAIL;
}

static esp_err_t add_metering_cluster(ezb_af_ep_desc_t ep)
{
    ezb_zcl_metering_cluster_server_config_t cfg = {
        .current_summation_delivered = 0,
        .status = 0,
        .unit_of_measure = 0x00,
        .summation_formatting = 0xBB,
        .metering_device_type = 0x00,
    };

    ezb_zcl_cluster_desc_t cl = ezb_zcl_metering_create_cluster_desc(&cfg, EZB_ZCL_CLUSTER_SERVER);

    if(!cl){
        ESP_LOGE(TAG, "Could not create metering cluster");
        return ESP_FAIL;
    }

    // uint24 / int24 values are taken from the low bytes of 32-bit variables
    uint32_t multiplier = 1;
    uint32_t divisor = 1000;
    int32_t demand = 0;

    ezb_zcl_metering_cluster_desc_add_attr(cl, AT_MET_MULTIPLIER, &multiplier);
    ezb_zcl_metering_cluster_desc_add_attr(cl, AT_MET_DIVISOR, &divisor);
    ezb_zcl_metering_cluster_desc_add_attr(cl, AT_DEMAND, &demand);

    enable_attr_reporting(cl, AT_SUMMATION);
    enable_attr_reporting(cl, AT_DEMAND);

    return ezb_af_endpoint_add_cluster_desc(ep, cl) == EZB_ERR_NONE ? ESP_OK : ESP_FAIL;
}

esp_err_t zigbee_endpoint_energy_create(ezb_af_device_desc_t device, uint8_t ep_id)
{
    // On/Off will be used here as "reset kWh"
    ezb_zha_mains_power_outlet_config_t cfg = EZB_ZHA_MAINS_POWER_OUTLET_CONFIG();
    ezb_af_ep_desc_t ep = ezb_zha_create_mains_power_outlet(ep_id, &cfg);

    // ZCL strings start with their length
    ezb_zcl_cluster_desc_t basic = ezb_af_endpoint_get_cluster_desc(ep, EZB_ZCL_CLUSTER_ID_BASIC, EZB_ZCL_CLUSTER_SERVER);
    ezb_zcl_basic_cluster_desc_add_attr(basic, EZB_ZCL_ATTR_BASIC_MANUFACTURER_NAME_ID, "\x0D" "FaultyProject");
    ezb_zcl_basic_cluster_desc_add_attr(basic, EZB_ZCL_ATTR_BASIC_MODEL_IDENTIFIER_ID, "\x09" "FP-GEM-V0");

    esp_err_t err = add_electrical_cluster(ep);

    if(err == ESP_OK){
        err = add_metering_cluster(ep);
    }

    if(err == ESP_OK && ezb_af_device_add_endpoint_desc(device, ep) != EZB_ERR_NONE){
        err = ESP_FAIL;
    }

    if(err == ESP_OK){
        s_ep = ep_id;
    }

    return err;
}

static void set_attr(uint16_t cluster, uint16_t attr, void *value)
{
    ezb_zcl_status_t st = ezb_zcl_set_attr_value(s_ep, cluster, EZB_ZCL_CLUSTER_SERVER, attr, EZB_ZCL_STD_MANUF_CODE, value, false);
    if(st != EZB_ZCL_STATUS_SUCCESS){
        ESP_LOGW(TAG, "set 0x%04x/0x%04x failed (0x%x)", cluster, attr, st);
    }
}

esp_err_t zigbee_endpoint_energy_update(const zigbee_energy_data_t *data)
{
    if(!data || !s_ep){
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGD(TAG, "%.0f V  %.3f A  %.2f Hz  PF %.2f %.0f W  %.3f kWh  ",
                     data->voltage, data->current, data->frequency, 
                     data->power_factor, data->power, data->energy);

    uint16_t voltage = (uint16_t)lroundf(data->voltage * 10);
    uint16_t current = (uint16_t)lroundf(data->current * 100);
    int16_t  power   = (int16_t)lroundf(fminf(data->power, INT16_MAX));
    uint16_t freq    = (uint16_t)lroundf(data->frequency * 10);
    int8_t   pf      = (int8_t)lroundf(data->power_factor * 100);
    int32_t  demand  = (int32_t)lroundf(data->power);
    uint64_t energy  = (uint64_t)llroundf(data->energy * 1000);

    if(!esp_zigbee_lock_acquire(portMAX_DELAY)){
        return ESP_ERR_TIMEOUT;
    }

    uint32_t type = (1 << 0) | (1 << 3);
    set_attr(CL_ELEC, AT_MEAS_TYPE, &type);
    set_attr(CL_ELEC, AT_RMS_VOLTAGE, &voltage);
    set_attr(CL_ELEC, AT_RMS_CURRENT, &current);
    set_attr(CL_ELEC, AT_ACTIVE_POWER, &power);
    set_attr(CL_ELEC, AT_AC_FREQ, &freq);
    set_attr(CL_ELEC, AT_POWER_FACTOR, &pf);
    set_attr(CL_METERING, AT_DEMAND, &demand);
    set_attr(CL_METERING, AT_SUMMATION, &energy);
    
    esp_zigbee_lock_release();
    return ESP_OK;
}

bool zigbee_endpoint_energy_take_reset_request(void)
{
    return atomic_exchange(&s_reset_requested, false);
}

esp_err_t zigbee_endpoint_energy_reset_done(void)
{
    bool off = false;
    if(!esp_zigbee_lock_acquire(portMAX_DELAY)){
        return ESP_ERR_TIMEOUT;
    }
    set_attr(CL_ON_OFF, AT_ON_OFF, &off);
    esp_zigbee_lock_release();
    return ESP_OK;
}

bool zigbee_endpoint_energy_handle_set_attr(const ezb_zcl_set_attr_value_message_t *msg)
{
    if(msg->info.dst_ep != s_ep){
        return false;
    }

    if(msg->info.cluster_id == CL_ON_OFF && msg->in.attribute.id == AT_ON_OFF && *(const uint8_t *)msg->in.attribute.data.value){
        atomic_store(&s_reset_requested, true);
    }

    return true;
}
