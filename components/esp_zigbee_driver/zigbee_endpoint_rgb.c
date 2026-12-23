#include "zigbee_endpoint_rgb.h"

#include <math.h>
#include "ezbee/zha.h"

#define CL_ON_OFF      0x0006
#define CL_LEVEL       0x0008
#define CL_COLOR       0x0300

#define AT_ON_OFF      0x0000
#define AT_LEVEL       0x0000
#define AT_HUE         0x0000
#define AT_SATURATION  0x0001
#define AT_X           0x0003
#define AT_Y           0x0004

static uint8_t s_ep;
static zigbee_rgb_cb_t s_cb;

static struct {
    bool on;
    uint8_t level, hue, sat;
    uint16_t x, y;
    bool use_xy;            // which color command came last
} s_light = {
    .level = 254,
    .x = 0x616B,            // ZCL default color
    .y = 0x607D,
    .use_xy = true,
};

static void xy_to_rgb(float *r, float *g, float *b)
{
    float x = s_light.x / 65536.0f;
    float y = fmaxf(s_light.y / 65536.0f, 0.001f);
    float X = x / y;                  /* with Y = 1 */
    float Z = (1.0f - x - y) / y;

    *r = fmaxf( 3.2406f * X - 1.5372f - 0.4986f * Z, 0);
    *g = fmaxf(-0.9689f * X + 1.8758f + 0.0415f * Z, 0);
    *b = fmaxf( 0.0557f * X - 0.2040f + 1.0570f * Z, 0);

    float max = fmaxf(*r, fmaxf(*g, *b));
    if(max > 0){
        *r /= max;
        *g /= max;
        *b /= max;
    }
}

static void hs_to_rgb(float *r, float *g, float *b)
{
    float h = fmodf(s_light.hue * 6.0f / 254.0f, 6.0f);
    float s = fminf(s_light.sat / 254.0f, 1.0f);
    float x = 1.0f - fabsf(fmodf(h, 2.0f) - 1.0f);

    const float table[6][3] = {
        {1, x, 0}, {x, 1, 0}, {0, 1, x}, {0, x, 1}, {x, 0, 1}, {1, 0, x},
    };

    int i = (int)h;
    *r = 1.0f - s + s * table[i][0];
    *g = 1.0f - s + s * table[i][1];
    *b = 1.0f - s + s * table[i][2];
}

esp_err_t zigbee_endpoint_rgb_create(ezb_af_device_desc_t device, uint8_t ep_id, zigbee_rgb_cb_t cb)
{
    if(cb == NULL){
        return ESP_ERR_INVALID_ARG;
    }

    ezb_zha_color_dimmable_light_config_t cfg = EZB_ZHA_COLOR_DIMMABLE_LIGHT_CONFIG();
    ezb_af_ep_desc_t ep = ezb_zha_create_color_dimmable_light(ep_id, &cfg);

    if(ezb_af_device_add_endpoint_desc(device, ep) != EZB_ERR_NONE){
        return ESP_FAIL;
    }

    s_ep = ep_id;
    s_cb = cb;

    return ESP_OK;
}

bool zigbee_endpoint_rgb_handle_set_attr(const ezb_zcl_set_attr_value_message_t *msg)
{
    if(msg->info.dst_ep != s_ep){
        return false;
    }

    uint16_t attr = msg->in.attribute.id;
    const void *value = msg->in.attribute.data.value;

    if(!value){
        return true;
    }

    switch(msg->info.cluster_id){
        case CL_ON_OFF:
            if (attr != AT_ON_OFF) return true;
            s_light.on = *(const uint8_t *)value;
            break;

        case CL_LEVEL:
            if (attr != AT_LEVEL) return true;
            s_light.level = *(const uint8_t *)value;
            break;

        case CL_COLOR:
            if(attr == AT_X){
                s_light.x = *(const uint16_t *)value;
                s_light.use_xy = true;
            }else if(attr == AT_Y){
                s_light.y = *(const uint16_t *)value;
                s_light.use_xy = true;
            }else if(attr == AT_HUE){
                s_light.hue = *(const uint8_t *)value;
                s_light.use_xy = false;
            }else if (attr == AT_SATURATION){
                s_light.sat = *(const uint8_t *)value;
                s_light.use_xy = false;
            }else{
                return true;
            }
            break;

        default:
            return true;
    }

    float r, g, b;

    if(s_light.use_xy){
        xy_to_rgb(&r, &g, &b);
    }else{
        hs_to_rgb(&r, &g, &b);
    }

    float scale = fminf(s_light.level, 254) * 255.0f / 254.0f;

    s_cb(s_light.on, (uint8_t)(r * scale), (uint8_t)(g * scale), (uint8_t)(b * scale));

    return true;
}
