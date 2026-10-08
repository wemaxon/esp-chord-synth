#ifndef DOMAIN_MENU_H
#define DOMAIN_MENU_H

#include <stdbool.h>
#include <stdint.h>

#include "domain/input.h"
#include "domain/play.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What the joystick and function buttons mean right now: input routing,
 * the Key/Sound/Mode menus and looper screen navigation. */

typedef enum {
    SYNTH_ROUTE_PLAY = 0,
    SYNTH_ROUTE_KEY_MENU,
    SYNTH_ROUTE_SOUND_MENU,
    SYNTH_ROUTE_MODE_MENU,
    SYNTH_ROUTE_LOOPER,
    SYNTH_ROUTE_MIXER,
    SYNTH_ROUTE_DRUMS,
} synth_route_t;

typedef enum {
    SYNTH_MENU_NONE,
    SYNTH_MENU_KEY,
    SYNTH_MENU_GLOBAL_OCTAVE,
    SYNTH_MENU_BUTTON_OCTAVE,
    SYNTH_MENU_SOUND,
    SYNTH_MENU_EFFECT,
    SYNTH_MENU_MODE,
    SYNTH_MENU_BPM,
    SYNTH_MENU_ENTER_BPM,
    SYNTH_MENU_LEAVE_BPM,
    SYNTH_MENU_CYCLE_PARAM,
} synth_menu_action_t;

typedef struct {
    synth_menu_action_t action;
    int8_t steps;
} synth_menu_result_t;

/* Menu direction changes are edge-triggered, shared across the three menus. */
synth_menu_result_t synth_menu_update(synth_route_t route,
                                      control_joystick_direction_t direction,
                                      control_joystick_direction_t *previous,
                                      bool chord_held,
                                      bool *bpm_submenu);

synth_route_t synth_route(bool key_menu_pressed,
                          bool sound_menu_pressed,
                          bool mode_menu_pressed,
                          bool looper_visible,
                          synth_play_mode_t mode,
                          bool chord_held);

#define SYNTH_LOOPER_NAV_INITIALIZER \
    { \
        .last_direction = CONTROL_JOYSTICK_CENTER, \
    }

typedef enum {
    SYNTH_LOOPER_NAV_NONE = 0,
    SYNTH_LOOPER_NAV_CLICK,
    SYNTH_LOOPER_NAV_CLEAR_ALL,
    SYNTH_LOOPER_NAV_SELECT_TRACK,
    SYNTH_LOOPER_NAV_ADJUST_BARS,
    SYNTH_LOOPER_NAV_TOGGLE_PAUSE,
    SYNTH_LOOPER_NAV_TOGGLE_RECORD_METRONOME,
} synth_looper_nav_action_t;

typedef struct {
    bool visible;
    bool menu_held;
    bool menu_clear_used;
    uint32_t next_ui_ms;
    control_joystick_direction_t last_direction;
} synth_looper_nav_t;

typedef struct {
    bool ui_dirty;
    synth_looper_nav_action_t action;
    int8_t action_steps;
    const char *status;
} synth_looper_nav_result_t;

bool synth_looper_nav_visible(const synth_looper_nav_t *looper);
void synth_looper_nav_hide(synth_looper_nav_t *looper);
void synth_looper_nav_reset_direction(synth_looper_nav_t *looper);
void synth_looper_nav_begin_menu_hold(synth_looper_nav_t *looper);
void synth_looper_nav_mark_menu_clear_used(synth_looper_nav_t *looper);
void synth_looper_nav_finish_menu_hold(synth_looper_nav_t *looper);
bool synth_looper_nav_periodic_due(synth_looper_nav_t *looper, bool screen_visible, uint32_t now_ms);
/* Opens the looper screen, or clicks the current track when it is open. */
synth_looper_nav_result_t synth_looper_nav_click(synth_looper_nav_t *looper, uint32_t now_ms);
synth_looper_nav_result_t synth_looper_nav_clear_all(void);
synth_looper_nav_result_t synth_looper_nav_handle_joystick(synth_looper_nav_t *looper,
                                                           control_joystick_direction_t direction,
                                                           bool current_track_waiting);

#ifdef __cplusplus
}
#endif

#endif
