#ifndef BOARD_BOARD_H
#define BOARD_BOARD_H

#include <stdbool.h>

#include "driver/i2s_std.h"
#include "esp_err.h"
#include "pocket_oled.h"

#ifdef __cplusplus
extern "C" {
#endif

/* WT0132P4-A1 (ESP32-P4): the only supported board. */
#define BOARD_SAMPLE_RATE_HZ 44100
/* The microphone (ES8390 RIN1/ADC2) arrives in the right I2S slot. */
#define BOARD_MIC_CHANNEL    1

/* Brings up the amplifier, codec, I2S, control bus, controls and display.
 * Every peripheral is required; a missing one fails startup. */
esp_err_t board_init(void);
i2s_chan_handle_t board_i2s_tx(void);
i2s_chan_handle_t board_i2s_rx(void);
/* Draw into it, then send it with display_flush (board/display.h). */
pocket_oled_t *board_display(void);
esp_err_t board_amp_set_enabled(bool enabled);
bool board_amp_is_enabled(void);
esp_err_t board_mic_set_gain_db(float requested_db, float *applied_db);
esp_err_t board_codec_dump_registers(const char *tag);

#ifdef __cplusplus
}
#endif

#endif
