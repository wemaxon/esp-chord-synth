#ifndef BOARD_DISPLAY_H
#define BOARD_DISPLAY_H

#include <stdbool.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "pocket_oled.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Sends the framebuffer page by page as low-priority control-bus jobs, so
 * input scans are never blocked for a whole frame. */
esp_err_t display_flush(pocket_oled_t *display, TickType_t page_timeout_ticks);
/* Rows hold POCKET_OLED_TEXT_COLUMNS characters; longer text is cut. */
void display_rowf(pocket_oled_t *display, int row, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));
void display_hline(pocket_oled_t *display, int x, int y, int width);

#ifdef __cplusplus
}
#endif

#endif
