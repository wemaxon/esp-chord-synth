#include "app/diag.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "board/board.h"
#include "board/controls.h"
#include "board/display.h"
#include "board/joystick_cal.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "domain/timing.h"

typedef enum {
    CAL_IDLE = 0,
    CAL_CAPTURE_RANGE,
    CAL_SAVED,
    CAL_RESET,
    CAL_ERROR,
} cal_state_t;

typedef enum {
    PAGE_CONTROLS = 0,
    PAGE_MIC,
} diagnostic_page_t;

#define MIC_BLOCK_FRAMES 256U

typedef struct {
    uint16_t ui_peak[2];
    uint16_t log_peak[2];
    uint32_t total_frames;
    uint32_t read_errors;
    TickType_t next_log;
} mic_meter_t;

static const char *TAG = "DIAG_UI";
static const char *MIC_TAG = "DIAG_MIC";
static const TickType_t UI_REFRESH_TICKS = pdMS_TO_TICKS(100);
static const TickType_t PAGE_TIMEOUT_TICKS = pdMS_TO_TICKS(25);
static const char *const CAL_STATE_NAMES[] = {"IDLE", "RANGE", "SAVED", "RESET", "ERROR"};

static int16_t s_mic_block[MIC_BLOCK_FRAMES * 2U];

static void pressed_line(uint32_t mask, char *line, size_t line_size)
{
    char chord[8];
    for (unsigned i = 0; i < 7; ++i) {
        chord[i] = (mask & (1UL << (CONTROL_CHORD_1 + i))) ? (char)('1' + i) : '.';
    }
    chord[7] = '\0';
    snprintf(line, line_size, "SW %s %c%c%c%c",
             chord,
             (mask & (1UL << CONTROL_KEY_MENU)) ? 'K' : '.',
             (mask & (1UL << CONTROL_MODE_MENU)) ? 'M' : '.',
             (mask & (1UL << CONTROL_SOUND_MENU)) ? 'S' : '.',
             (mask & (1UL << CONTROL_JOYSTICK_CLICK)) ? 'J' : '.');
}

static uint32_t peak_percent(uint16_t peak)
{
    return ((uint32_t)peak * 100U) / 32768U;
}

static void mic_meter_reset(mic_meter_t *meter, TickType_t now)
{
    memset(meter, 0, sizeof(*meter));
    meter->next_log = now + pdMS_TO_TICKS(1000);
}

static void mic_meter_read(mic_meter_t *meter)
{
    size_t bytes_read = 0;
    esp_err_t err = i2s_channel_read(board_i2s_rx(), s_mic_block, sizeof(s_mic_block), &bytes_read,
                                     pdMS_TO_TICKS(20));
    if (err != ESP_OK || bytes_read == 0 || (bytes_read % (2U * sizeof(s_mic_block[0]))) != 0) {
        ++meter->read_errors;
        return;
    }

    uint32_t frames = (uint32_t)(bytes_read / (2U * sizeof(s_mic_block[0])));
    meter->total_frames += frames;
    for (uint32_t frame = 0; frame < frames; ++frame) {
        for (uint8_t channel = 0; channel < 2U; ++channel) {
            int32_t sample = s_mic_block[(frame * 2U) + channel];
            uint16_t magnitude = (uint16_t)(sample < 0 ? -sample : sample);
            if (magnitude > meter->ui_peak[channel]) {
                meter->ui_peak[channel] = magnitude;
            }
            if (magnitude > meter->log_peak[channel]) {
                meter->log_peak[channel] = magnitude;
            }
        }
    }
}

static void mic_meter_log(mic_meter_t *meter, TickType_t now)
{
    if (!synth_time_reached(now, meter->next_log)) {
        return;
    }
    ESP_LOGI(MIC_TAG,
             "input left_peak=%u left=%lu%% right_peak=%u right=%lu%% frames=%" PRIu32 " read_errors=%" PRIu32,
             (unsigned)meter->log_peak[0],
             (unsigned long)peak_percent(meter->log_peak[0]),
             (unsigned)meter->log_peak[1],
             (unsigned long)peak_percent(meter->log_peak[1]),
             meter->total_frames,
             meter->read_errors);
    meter->log_peak[0] = 0;
    meter->log_peak[1] = 0;
    meter->next_log = now + pdMS_TO_TICKS(1000);
}

static void draw_mic_page(pocket_oled_t *display, mic_meter_t *meter)
{
    pocket_oled_draw_text_row(display, 0, "DIAG MIC INPUT");
    display_rowf(display, 1, "LEFT  %05u %3lu%%",
                 (unsigned)meter->ui_peak[0], (unsigned long)peak_percent(meter->ui_peak[0]));
    display_rowf(display, 2, "RIGHT %05u %3lu%%",
                 (unsigned)meter->ui_peak[1], (unsigned long)peak_percent(meter->ui_peak[1]));
    display_rowf(display, 3, "CAPTURE SELECT %s", BOARD_MIC_CHANNEL == 1 ? "RIGHT" : "LEFT");
    display_rowf(display, 4, "FRAMES %" PRIu32, meter->total_frames);
    display_rowf(display, 5, "RX ERR %" PRIu32, meter->read_errors);
    pocket_oled_draw_text_row(display, 6, "RAW ADC, NO DIG GAIN");
    pocket_oled_draw_text_row(display, 7, "MODE = CONTROLS");
    meter->ui_peak[0] = 0;
    meter->ui_peak[1] = 0;
}

static void draw_controls_page(pocket_oled_t *display, cal_state_t cal_state)
{
    control_joystick_t joystick;
    controls_joystick_read(&joystick);

    char line[POCKET_OLED_TEXT_COLUMNS + 1];
    pocket_oled_draw_text_row(display, 0, "DIAG INPUT");
    pressed_line(controls_pressed_mask(), line, sizeof(line));
    pocket_oled_draw_text_row(display, 1, line);
    display_rowf(display, 2, "X %05d %+04d", joystick.x.raw, (int)(joystick.x.value * 100.0f));
    display_rowf(display, 3, "Y %05d %+04d", joystick.y.raw, (int)(joystick.y.value * 100.0f));
    display_rowf(display, 4, "DIR %s", control_joystick_direction_name(joystick.direction));
    display_rowf(display, 5, "CAL JOY %s", CAL_STATE_NAMES[cal_state]);
    display_rowf(display, 6, "ENC %" PRId32, controls_wheel_position());
    pocket_oled_draw_text_row(display, 7, "M=mic J=cal S/K");
}

static void draw(diagnostic_page_t page, cal_state_t cal_state, mic_meter_t *meter)
{
    pocket_oled_t *display = board_display();
    pocket_oled_clear(display);
    if (page == PAGE_MIC) {
        draw_mic_page(display, meter);
    } else {
        draw_controls_page(display, cal_state);
    }
    esp_err_t err = display_flush(display, PAGE_TIMEOUT_TICKS);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "OLED flush skipped: %s", esp_err_to_name(err));
    }
}

static cal_state_t handle_calibration_switch(control_switch_t sw, cal_state_t cal_state)
{
    if (sw == CONTROL_JOYSTICK_CLICK) {
        control_joystick_t joystick;
        controls_joystick_read(&joystick);
        joystick_cal_begin(joystick.x.raw, joystick.y.raw);
        return CAL_CAPTURE_RANGE;
    }
    if (sw == CONTROL_SOUND_MENU || sw == CONTROL_KEY_MENU) {
        bool save = sw == CONTROL_SOUND_MENU;
        esp_err_t err = save ? joystick_cal_save() : joystick_cal_reset();
        ESP_LOGI(TAG, "joystick calibration %s: %s", save ? "save" : "reset", esp_err_to_name(err));
        if (err != ESP_OK) {
            return CAL_ERROR;
        }
        return save ? CAL_SAVED : CAL_RESET;
    }
    return cal_state;
}

void diagnostic_ui_run(void)
{
    ESP_LOGI(TAG, "diagnostic UI started");

    diagnostic_page_t page = PAGE_CONTROLS;
    cal_state_t cal_state = CAL_IDLE;
    TickType_t next_refresh = 0;
    mic_meter_t meter;
    mic_meter_reset(&meter, xTaskGetTickCount());

    while (true) {
        TickType_t now = xTaskGetTickCount();

        control_event_t event;
        while (controls_pop_event(&event)) {
            ESP_LOGI(TAG, "%s %s", control_switch_name(event.sw),
                     event.type == CONTROL_EVENT_SWITCH_PRESSED ? "pressed" : "released");
            if (event.type != CONTROL_EVENT_SWITCH_PRESSED) {
                continue;
            }
            if (event.sw == CONTROL_MODE_MENU) {
                page = page == PAGE_CONTROLS ? PAGE_MIC : PAGE_CONTROLS;
                ESP_LOGI(TAG, "diagnostic page: %s", page == PAGE_MIC ? "microphone" : "controls");
                if (page == PAGE_MIC) {
                    mic_meter_reset(&meter, now);
                    ESP_LOGI(MIC_TAG, "raw stereo input meter started selected_capture_channel=%s sample_rate=%u",
                             BOARD_MIC_CHANNEL == 1 ? "right" : "left", BOARD_SAMPLE_RATE_HZ);
                    ESP_ERROR_CHECK_WITHOUT_ABORT(board_codec_dump_registers(MIC_TAG));
                }
            } else if (page == PAGE_CONTROLS) {
                cal_state = handle_calibration_switch(event.sw, cal_state);
            }
        }

        if (page == PAGE_MIC) {
            mic_meter_read(&meter);
            mic_meter_log(&meter, now);
        } else if (cal_state == CAL_CAPTURE_RANGE) {
            control_joystick_t joystick;
            controls_joystick_read(&joystick);
            joystick_cal_observe(joystick.x.raw, joystick.y.raw);
        }

        if (synth_time_reached(now, next_refresh)) {
            draw(page, cal_state, &meter);
            next_refresh = now + UI_REFRESH_TICKS;
        }
        vTaskDelay(page == PAGE_MIC ? pdMS_TO_TICKS(1) : pdMS_TO_TICKS(20));
    }
}
