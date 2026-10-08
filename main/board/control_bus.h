#ifndef BOARD_CONTROL_BUS_H
#define BOARD_CONTROL_BUS_H

#include "esp_err.h"
#include "freertos/FreeRTOS.h"

#ifdef __cplusplus
extern "C" {
#endif

/* All control-bus I2C traffic runs on one task. High-priority jobs (input
 * scans) always go before queued low-priority jobs (display pages). */
typedef esp_err_t (*control_bus_op_t)(void *ctx);

typedef enum {
    CONTROL_BUS_LOW = 0,
    CONTROL_BUS_HIGH,
} control_bus_priority_t;

esp_err_t control_bus_start(void);
/* Runs op(ctx) on the bus task and returns its result; called from the bus
 * task itself it runs inline. */
esp_err_t control_bus_call(control_bus_priority_t priority,
                           control_bus_op_t op,
                           void *ctx,
                           TickType_t queue_timeout_ticks);

#ifdef __cplusplus
}
#endif

#endif
