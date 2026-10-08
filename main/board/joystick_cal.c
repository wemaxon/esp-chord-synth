#include "board/joystick_cal.h"

#include <stdbool.h>

#include "board/pins.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "domain/input.h"
#include "nvs.h"

typedef struct {
    int16_t min_raw;
    int16_t center_raw;
    int16_t max_raw;
} axis_cal_t;

enum { AXIS_X = 0, AXIS_Y, AXIS_COUNT };

/* NVS layout version 2. Version 1 (with deadzone and invert fields) is
 * rejected; the joystick then uses the board defaults until recalibrated. */
typedef struct {
    uint32_t magic;
    uint16_t version;
    axis_cal_t axis[AXIS_COUNT];
} stored_cal_t;

static const char *TAG = "JOYSTICK_CAL";
static const char *NVS_NAMESPACE = "joy_cal";
static const char *NVS_KEY = "data";
static const uint32_t CAL_MAGIC = 0x4a43414c;
static const uint16_t CAL_VERSION = 2;
static const bool AXIS_INVERT[AXIS_COUNT] = {BOARD_JOYSTICK_X_INVERT, BOARD_JOYSTICK_Y_INVERT};

static axis_cal_t s_axis[AXIS_COUNT];
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

static void set_defaults(axis_cal_t axis[AXIS_COUNT])
{
    for (unsigned i = 0; i < AXIS_COUNT; ++i) {
        axis[i] = (axis_cal_t){
            .min_raw = BOARD_JOYSTICK_MIN_RAW,
            .center_raw = BOARD_JOYSTICK_CENTER_RAW,
            .max_raw = BOARD_JOYSTICK_MAX_RAW,
        };
    }
}

static bool axis_is_valid(const axis_cal_t *axis)
{
    return axis->min_raw < axis->center_raw && axis->center_raw < axis->max_raw;
}

static bool stored_is_valid(const stored_cal_t *stored)
{
    return stored->magic == CAL_MAGIC &&
           stored->version == CAL_VERSION &&
           axis_is_valid(&stored->axis[AXIS_X]) &&
           axis_is_valid(&stored->axis[AXIS_Y]);
}

static esp_err_t load(stored_cal_t *stored)
{
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        return err;
    }
    size_t size = sizeof(*stored);
    err = nvs_get_blob(handle, NVS_KEY, stored, &size);
    nvs_close(handle);
    if (err == ESP_OK && (size != sizeof(*stored) || !stored_is_valid(stored))) {
        err = ESP_ERR_INVALID_VERSION;
    }
    return err;
}

esp_err_t joystick_cal_init(void)
{
    axis_cal_t axis[AXIS_COUNT];
    set_defaults(axis);
    stored_cal_t stored = {0};
    esp_err_t err = load(&stored);
    if (err == ESP_OK) {
        axis[AXIS_X] = stored.axis[AXIS_X];
        axis[AXIS_Y] = stored.axis[AXIS_Y];
    } else if (err != ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "saved calibration not usable (%s); using board defaults", esp_err_to_name(err));
    }

    portENTER_CRITICAL(&s_lock);
    s_axis[AXIS_X] = axis[AXIS_X];
    s_axis[AXIS_Y] = axis[AXIS_Y];
    portEXIT_CRITICAL(&s_lock);

    ESP_LOGI(TAG, "joystick calibration %s x[%d,%d,%d] y[%d,%d,%d]",
             err == ESP_OK ? "loaded" : "defaults",
             axis[AXIS_X].min_raw, axis[AXIS_X].center_raw, axis[AXIS_X].max_raw,
             axis[AXIS_Y].min_raw, axis[AXIS_Y].center_raw, axis[AXIS_Y].max_raw);
    return ESP_OK;
}

void joystick_cal_normalize(int16_t raw_x, int16_t raw_y, float *x, float *y)
{
    axis_cal_t axis[AXIS_COUNT];
    portENTER_CRITICAL(&s_lock);
    axis[AXIS_X] = s_axis[AXIS_X];
    axis[AXIS_Y] = s_axis[AXIS_Y];
    portEXIT_CRITICAL(&s_lock);

    const int16_t raw[AXIS_COUNT] = {raw_x, raw_y};
    float value[AXIS_COUNT];
    float half_span_total = 0.0f;
    for (unsigned i = 0; i < AXIS_COUNT; ++i) {
        value[i] = input_axis_normalize(raw[i], axis[i].min_raw, axis[i].center_raw, axis[i].max_raw,
                                        AXIS_INVERT[i]);
        half_span_total += (float)(axis[i].max_raw - axis[i].min_raw);
    }
    /* The dead band is relative to the average half span of both axes. */
    float half_span = half_span_total / (2.0f * AXIS_COUNT);
    float deadzone = half_span > 0.0f ? (float)BOARD_JOYSTICK_DEADZONE_RAW / half_span : 0.0f;
    input_radial_deadzone(&value[AXIS_X], &value[AXIS_Y], deadzone);
    *x = value[AXIS_X];
    *y = value[AXIS_Y];
}

void joystick_cal_begin(int16_t raw_x, int16_t raw_y)
{
    portENTER_CRITICAL(&s_lock);
    s_axis[AXIS_X] = (axis_cal_t){.min_raw = raw_x, .center_raw = raw_x, .max_raw = raw_x};
    s_axis[AXIS_Y] = (axis_cal_t){.min_raw = raw_y, .center_raw = raw_y, .max_raw = raw_y};
    portEXIT_CRITICAL(&s_lock);
}

void joystick_cal_observe(int16_t raw_x, int16_t raw_y)
{
    const int16_t raw[AXIS_COUNT] = {raw_x, raw_y};
    portENTER_CRITICAL(&s_lock);
    for (unsigned i = 0; i < AXIS_COUNT; ++i) {
        if (raw[i] < s_axis[i].min_raw) {
            s_axis[i].min_raw = raw[i];
        }
        if (raw[i] > s_axis[i].max_raw) {
            s_axis[i].max_raw = raw[i];
        }
    }
    portEXIT_CRITICAL(&s_lock);
}

esp_err_t joystick_cal_save(void)
{
    stored_cal_t stored = {
        .magic = CAL_MAGIC,
        .version = CAL_VERSION,
    };
    portENTER_CRITICAL(&s_lock);
    stored.axis[AXIS_X] = s_axis[AXIS_X];
    stored.axis[AXIS_Y] = s_axis[AXIS_Y];
    portEXIT_CRITICAL(&s_lock);
    if (!stored_is_valid(&stored)) {
        return ESP_ERR_INVALID_STATE;
    }

    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_set_blob(handle, NVS_KEY, &stored, sizeof(stored));
    if (err == ESP_OK) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err;
}

esp_err_t joystick_cal_reset(void)
{
    axis_cal_t axis[AXIS_COUNT];
    set_defaults(axis);
    portENTER_CRITICAL(&s_lock);
    s_axis[AXIS_X] = axis[AXIS_X];
    s_axis[AXIS_Y] = axis[AXIS_Y];
    portEXIT_CRITICAL(&s_lock);

    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        return err;
    }
    err = nvs_erase_key(handle, NVS_KEY);
    if (err == ESP_OK || err == ESP_ERR_NVS_NOT_FOUND) {
        err = nvs_commit(handle);
    }
    nvs_close(handle);
    return err;
}
