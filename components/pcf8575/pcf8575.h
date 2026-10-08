#ifndef PCF8575_H
#define PCF8575_H

#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 16-bit quasi-bidirectional I/O expander. Port bit n is pin Pn (P00..P17).
 * Writing 1 to a pin enables its weak pull-up so it can be read as an input. */
typedef struct {
    i2c_master_dev_handle_t dev;
    uint32_t timeout_ms;
} pcf8575_t;

esp_err_t pcf8575_init(pcf8575_t *dev,
                       i2c_master_bus_handle_t bus,
                       uint8_t address,
                       uint32_t scl_speed_hz,
                       uint32_t timeout_ms);
esp_err_t pcf8575_read_port(const pcf8575_t *dev, uint16_t *value);
esp_err_t pcf8575_write_port(const pcf8575_t *dev, uint16_t value);

#ifdef __cplusplus
}
#endif

#endif
