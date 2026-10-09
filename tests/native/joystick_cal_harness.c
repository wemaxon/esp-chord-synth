#include "test_check.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "nvs.h"

/* One in-memory NVS key: board/joystick_cal.c is the subject. */
static uint8_t s_blob[64];
static size_t s_blob_size;
static bool s_blob_present;
static uint32_t s_commits;

esp_err_t nvs_open(const char *name, nvs_open_mode_t open_mode, nvs_handle_t *out_handle)
{
    (void)name;
    if (open_mode == NVS_READONLY && !s_blob_present) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    *out_handle = 1;
    return ESP_OK;
}

esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *out_value, size_t *length)
{
    (void)handle;
    (void)key;
    if (!s_blob_present) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    if (*length < s_blob_size) {
        return ESP_ERR_NVS_INVALID_LENGTH;
    }
    memcpy(out_value, s_blob, s_blob_size);
    *length = s_blob_size;
    return ESP_OK;
}

esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *value, size_t length)
{
    (void)handle;
    (void)key;
    memcpy(s_blob, value, length);
    s_blob_size = length;
    s_blob_present = true;
    return ESP_OK;
}

esp_err_t nvs_erase_key(nvs_handle_t handle, const char *key)
{
    (void)handle;
    (void)key;
    if (!s_blob_present) {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    s_blob_present = false;
    return ESP_OK;
}

esp_err_t nvs_commit(nvs_handle_t handle)
{
    (void)handle;
    ++s_commits;
    return ESP_OK;
}

void nvs_close(nvs_handle_t handle)
{
    (void)handle;
}

#include "board/joystick_cal.h"

static void clear_store(void)
{
    s_blob_present = false;
    s_blob_size = 0;
    s_commits = 0;
}

static int32_t milli(float value)
{
    return (int32_t)lroundf(value * 1000.0f);
}

/* Board defaults: center 16384 of 0..32767, both axes inverted. */
int32_t host_vector_defaults_without_saved_data(void)
{
    clear_store();
    joystick_cal_init();
    float x = 1.0f, y = 1.0f;
    joystick_cal_normalize(16384, 16384, &x, &y);
    if (x != 0.0f || y != 0.0f) return 0;
    joystick_cal_normalize(32767, 16384, &x, &y);
    return milli(x);
}

int32_t host_vector_deadzone_is_circular(void)
{
    clear_store();
    joystick_cal_init();
    float x = 1.0f, y = 1.0f;
    /* 0.06 of the travel on both axes: radius 0.086, inside the 0.10 band. */
    joystick_cal_normalize(16384 + 1000, 16384 - 1000, &x, &y);
    return x == 0.0f && y == 0.0f;
}

/* A 3.3 V stick reaches only ~26400 counts. While capturing, the stick reads
 * full travel at the extreme it just reached, before the other axis moved. */
int32_t host_vector_capture_reads_while_moving(void)
{
    clear_store();
    joystick_cal_init();
    joystick_cal_begin(13200, 13100);
    joystick_cal_observe(26000, 13100);
    float x = 0.0f, y = 0.0f;
    joystick_cal_normalize(26000, 13100, &x, &y);
    return milli(x);
}

int32_t host_vector_saved_calibration_round_trip(void)
{
    clear_store();
    joystick_cal_init();
    joystick_cal_begin(16000, 16000);
    joystick_cal_observe(0, 0);
    joystick_cal_observe(32000, 32000);
    if (joystick_cal_save() != ESP_OK) return 0;
    joystick_cal_reset();
    s_blob_present = true; /* reset erased it; restore what save wrote */
    joystick_cal_init();
    float x = 0.0f, y = 0.0f;
    joystick_cal_normalize(32000, 16000, &x, &y);
    return milli(x);
}

int32_t host_vector_degenerate_capture_not_saved(void)
{
    clear_store();
    joystick_cal_init();
    joystick_cal_begin(10000, 12000);
    esp_err_t err = joystick_cal_save();
    return err == ESP_ERR_INVALID_STATE && !s_blob_present;
}

int32_t host_vector_old_layout_rejected(void)
{
    clear_store();
    /* Version 1 blob size (magic, version, deadzone, 2 x 4 fields). */
    memset(s_blob, 0, sizeof(s_blob));
    s_blob_size = 28;
    s_blob_present = true;
    joystick_cal_init();
    float x = 0.0f, y = 0.0f;
    joystick_cal_normalize(32767, 16384, &x, &y);
    return milli(x);
}

int32_t host_vector_reset_without_saved_data(void)
{
    clear_store();
    return joystick_cal_reset() == ESP_OK && s_commits == 1;
}

int main(void)
{
    CHECK_VECTOR(host_vector_defaults_without_saved_data, -1000);
    CHECK_VECTOR(host_vector_deadzone_is_circular, 1);
    CHECK_VECTOR(host_vector_capture_reads_while_moving, -1000);
    CHECK_VECTOR(host_vector_saved_calibration_round_trip, -1000);
    CHECK_VECTOR(host_vector_degenerate_capture_not_saved, 1);
    CHECK_VECTOR(host_vector_old_layout_rejected, -1000);
    CHECK_VECTOR(host_vector_reset_without_saved_data, 1);
    return 0;
}
