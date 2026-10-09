#include "board/display.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>

#include "board/control_bus.h"

typedef struct {
    pocket_oled_t *display;
    uint8_t page;
} page_flush_t;

static esp_err_t flush_page(void *ctx)
{
    page_flush_t *flush = ctx;
    return pocket_oled_flush_page(flush->display, flush->page);
}

esp_err_t display_flush(pocket_oled_t *display, TickType_t page_timeout_ticks)
{
    for (uint8_t page = 0; page < POCKET_OLED_HEIGHT / 8; ++page) {
        page_flush_t flush = {
            .display = display,
            .page = page,
        };
        esp_err_t err = control_bus_call(CONTROL_BUS_LOW, flush_page, &flush, page_timeout_ticks);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

void display_rowf(pocket_oled_t *display, int row, const char *fmt, ...)
{
    char line[POCKET_OLED_TEXT_COLUMNS + 1];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    pocket_oled_draw_text_row(display, row, line);
}

void display_hline(pocket_oled_t *display, int x, int y, int width)
{
    for (int i = 0; i < width; ++i) {
        pocket_oled_set_pixel(display, x + i, y, true);
    }
}
