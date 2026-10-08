#ifndef APP_UI_H
#define APP_UI_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The OLED user interface: a model of what to show, built from the app
 * state (synth_app_ui_render), drawn by its own task. */

typedef enum {
    PLAY_UI_SCREEN_HOME = 0,
    PLAY_UI_SCREEN_KEY,
    PLAY_UI_SCREEN_SOUND,
    PLAY_UI_SCREEN_MODE,
    PLAY_UI_SCREEN_LOOPER,
} play_ui_screen_t;

/* Draws on the board's OLED from its own task. */
esp_err_t play_ui_start(void);

#ifdef __cplusplus
}
#endif

#endif
