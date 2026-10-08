#ifndef ESP_CHORD_SYNTH_ES8390_H
#define ESP_CHORD_SYNTH_ES8390_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    i2c_master_dev_handle_t dev;
    uint32_t timeout_ms;
    uint32_t sample_rate_hz;
    uint8_t bits_per_sample;
} es8390_t;

esp_err_t es8390_init(es8390_t *codec,
                      i2c_master_bus_handle_t bus,
                      uint8_t address,
                      uint32_t scl_speed_hz,
                      uint32_t timeout_ms,
                      uint32_t sample_rate_hz,
                      uint8_t bits_per_sample);
esp_err_t es8390_start(es8390_t *codec);
esp_err_t es8390_set_volume(es8390_t *codec, uint8_t volume_percent);
esp_err_t es8390_configure_rin1_input(es8390_t *codec);
esp_err_t es8390_set_rin1_gain_db(es8390_t *codec, float requested_db, float *applied_db);
esp_err_t es8390_dump_registers(es8390_t *codec, const char *tag);

#ifdef __cplusplus
}
#endif

#endif
