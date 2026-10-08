#ifndef BOARD_INTERNAL_H
#define BOARD_INTERNAL_H

#include "driver/i2c_master.h"
#include "esp_err.h"

/* Board files only: bring-up entry points board_init calls. */

/* Starts the controls task; the expander and ADC sit on bus. */
esp_err_t controls_start(i2c_master_bus_handle_t bus);

#endif
