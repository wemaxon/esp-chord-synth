#include "domain/menu.h"

synth_menu_result_t synth_menu_update(synth_route_t route,
                                      control_joystick_direction_t direction,
                                      control_joystick_direction_t *previous,
                                      bool chord_held,
                                      bool *bpm_submenu)
{
    /* *previous is the last direction that acted, or CENTER once the stick has
     * returned. Diagonals are ignored without disarming, so wobbling between
     * Up and Up-Right while holding Up cannot step twice. */
    synth_menu_result_t result = {0};
    if (direction == CONTROL_JOYSTICK_CENTER) {
        *previous = CONTROL_JOYSTICK_CENTER;
        return result;
    }

    bool horizontal = direction == CONTROL_JOYSTICK_LEFT || direction == CONTROL_JOYSTICK_RIGHT;
    bool vertical = direction == CONTROL_JOYSTICK_UP || direction == CONTROL_JOYSTICK_DOWN;
    if ((!horizontal && !vertical) || direction == *previous) {
        return result;
    }
    *previous = direction;
    result.steps = (direction == CONTROL_JOYSTICK_RIGHT || direction == CONTROL_JOYSTICK_UP) ? 1 : -1;
    switch (route) {
    case SYNTH_ROUTE_KEY_MENU:
        result.action = horizontal ? SYNTH_MENU_KEY :
            (chord_held ? SYNTH_MENU_BUTTON_OCTAVE : SYNTH_MENU_GLOBAL_OCTAVE);
        break;
    case SYNTH_ROUTE_SOUND_MENU:
        result.action = horizontal ? SYNTH_MENU_SOUND : SYNTH_MENU_EFFECT;
        if (vertical) {
            result.steps = -result.steps;
        }
        break;
    case SYNTH_ROUTE_MODE_MENU:
        if (*bpm_submenu) {
            result.action = horizontal ? SYNTH_MENU_BPM : SYNTH_MENU_LEAVE_BPM;
            if (vertical) {
                *bpm_submenu = false;
            }
        } else if (horizontal) {
            result.action = SYNTH_MENU_MODE;
        } else if (direction == CONTROL_JOYSTICK_UP) {
            *bpm_submenu = true;
            result.action = SYNTH_MENU_ENTER_BPM;
        } else {
            result.action = SYNTH_MENU_CYCLE_PARAM;
        }
        break;
    default:
        break;
    }
    return result;
}

synth_route_t synth_route(bool key_menu_pressed,
                          bool sound_menu_pressed,
                          bool mode_menu_pressed,
                          bool looper_visible,
                          synth_play_mode_t mode,
                          bool chord_held)
{
    if (key_menu_pressed) {
        return SYNTH_ROUTE_KEY_MENU;
    }
    if (sound_menu_pressed) {
        return SYNTH_ROUTE_SOUND_MENU;
    }
    if (mode_menu_pressed) {
        return SYNTH_ROUTE_MODE_MENU;
    }
    if (looper_visible && !chord_held) {
        return SYNTH_ROUTE_LOOPER;
    }
    if (mode == SYNTH_PLAY_MODE_MIXER) {
        return SYNTH_ROUTE_MIXER;
    }
    if (mode == SYNTH_PLAY_MODE_DRUM_MODE ||
        mode == SYNTH_PLAY_MODE_DRUM_LOOPS ||
        mode == SYNTH_PLAY_MODE_AUTO_DRUM) {
        return SYNTH_ROUTE_DRUMS;
    }
    return SYNTH_ROUTE_PLAY;
}

#define LOOP_UI_REFRESH_MS 250U

static synth_looper_nav_result_t looper_result(synth_looper_nav_action_t action)
{
    synth_looper_nav_result_t result = {
        .ui_dirty = true,
        .action = action,
        .status = "LOOPER",
    };
    return result;
}

bool synth_looper_nav_visible(const synth_looper_nav_t *looper)
{
    return looper != NULL && looper->visible;
}

void synth_looper_nav_hide(synth_looper_nav_t *looper)
{
    if (looper == NULL) {
        return;
    }
    looper->visible = false;
    looper->menu_held = false;
    looper->menu_clear_used = false;
}

void synth_looper_nav_reset_direction(synth_looper_nav_t *looper)
{
    if (looper != NULL) {
        looper->last_direction = CONTROL_JOYSTICK_CENTER;
    }
}

void synth_looper_nav_begin_menu_hold(synth_looper_nav_t *looper)
{
    if (looper == NULL) {
        return;
    }
    looper->menu_held = true;
    looper->menu_clear_used = false;
}

void synth_looper_nav_mark_menu_clear_used(synth_looper_nav_t *looper)
{
    if (looper != NULL) {
        looper->menu_clear_used = true;
    }
}

void synth_looper_nav_finish_menu_hold(synth_looper_nav_t *looper)
{
    if (looper == NULL || !looper->menu_held) {
        return;
    }
    if (!looper->menu_clear_used) {
        looper->visible = false;
    }
    looper->menu_held = false;
    looper->menu_clear_used = false;
}

bool synth_looper_nav_periodic_due(synth_looper_nav_t *looper, bool screen_visible, uint32_t now_ms)
{
    if (looper == NULL || !screen_visible) {
        return false;
    }
    if ((int32_t)(now_ms - looper->next_ui_ms) < 0) {
        return false;
    }
    looper->next_ui_ms = now_ms + LOOP_UI_REFRESH_MS;
    return true;
}

static synth_looper_nav_result_t open_screen(synth_looper_nav_t *looper, uint32_t now_ms)
{
    if (looper == NULL) {
        return (synth_looper_nav_result_t){0};
    }
    looper->visible = true;
    looper->last_direction = CONTROL_JOYSTICK_CENTER;
    looper->next_ui_ms = now_ms;
    return looper_result(SYNTH_LOOPER_NAV_NONE);
}

synth_looper_nav_result_t synth_looper_nav_click(synth_looper_nav_t *looper, uint32_t now_ms)
{
    if (looper == NULL) {
        return (synth_looper_nav_result_t){0};
    }
    if (!looper->visible) {
        return open_screen(looper, now_ms);
    }
    return looper_result(SYNTH_LOOPER_NAV_CLICK);
}

synth_looper_nav_result_t synth_looper_nav_clear_all(void)
{
    synth_looper_nav_result_t result = looper_result(SYNTH_LOOPER_NAV_CLEAR_ALL);
    result.status = "LOOPER CLR";
    return result;
}

synth_looper_nav_result_t synth_looper_nav_handle_joystick(synth_looper_nav_t *looper,
                                                           control_joystick_direction_t direction,
                                                           bool current_track_waiting)
{
    if (looper == NULL || direction == looper->last_direction) {
        return (synth_looper_nav_result_t){0};
    }
    looper->last_direction = direction;

    synth_looper_nav_result_t result = looper_result(SYNTH_LOOPER_NAV_NONE);
    if (direction == CONTROL_JOYSTICK_CENTER) {
        result.status = NULL;
        return result;
    }

    switch (direction) {
    case CONTROL_JOYSTICK_LEFT:
        result.action = current_track_waiting ?
            SYNTH_LOOPER_NAV_ADJUST_BARS :
            SYNTH_LOOPER_NAV_SELECT_TRACK;
        result.action_steps = -1;
        break;
    case CONTROL_JOYSTICK_RIGHT:
        result.action = current_track_waiting ?
            SYNTH_LOOPER_NAV_ADJUST_BARS :
            SYNTH_LOOPER_NAV_SELECT_TRACK;
        result.action_steps = 1;
        break;
    case CONTROL_JOYSTICK_DOWN:
        result.action = SYNTH_LOOPER_NAV_TOGGLE_PAUSE;
        break;
    case CONTROL_JOYSTICK_UP:
        result.action = SYNTH_LOOPER_NAV_TOGGLE_RECORD_METRONOME;
        result.status = "REC MET";
        break;
    default:
        break;
    }
    return result;
}
