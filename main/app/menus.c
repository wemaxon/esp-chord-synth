#include <string.h>

#include "app/internal.h"
#include "app/playback.h"
#include "board/controls.h"
#include "engine/engine.h"
#include "engine/looper.h"
#include "engine/mic.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "SYNTH_APP";

/* A chord must be held this long before Gray/Red/Yellow act on that button
 * (octave down/up, inversion/lock); sooner is read as a function+chord combo. */
static const uint32_t CHORD_SHORTCUT_MIN_HOLD_MS = 150;
static const int8_t CHORD_INVERSION_MIN = 0;
static const int8_t CHORD_INVERSION_MAX = SYNTH_CHORD_INVERSION_COUNT - 1;

static void apply_looper_result(const synth_looper_nav_result_t *result)
{
    if (result == NULL || (!result->ui_dirty && result->action == SYNTH_LOOPER_NAV_NONE)) {
        return;
    }

    esp_err_t err = ESP_OK;
    switch (result->action) {
    case SYNTH_LOOPER_NAV_CLICK:
        err = synth_looper_click(app_current_bpm());
        break;
    case SYNTH_LOOPER_NAV_CLEAR_ALL:
        err = synth_looper_clear_all();
        break;
    case SYNTH_LOOPER_NAV_SELECT_TRACK:
        err = synth_looper_select_track(result->action_steps);
        break;
    case SYNTH_LOOPER_NAV_ADJUST_BARS:
        err = synth_looper_adjust_bars(result->action_steps);
        break;
    case SYNTH_LOOPER_NAV_TOGGLE_PAUSE:
        err = synth_looper_toggle_pause();
        break;
    case SYNTH_LOOPER_NAV_TOGGLE_RECORD_METRONOME:
        err = synth_looper_toggle_record_metronome(app_current_bpm());
        break;
    case SYNTH_LOOPER_NAV_NONE:
    default:
        break;
    }

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "looper action failed: %s", esp_err_to_name(err));
        app_set_status("LOOPER ERR");
    } else if (result->status != NULL) {
        app_set_status(result->status);
    }
    if (result->ui_dirty) {
        app_update_ui();
    }
}

static bool step_key(int8_t semitones)
{
    synth_key_t next_key = g_app.key;
    int8_t next_octave = g_app.global_octave_shift;
    if (!synth_key_step_with_octave(g_app.key,
                                    g_app.global_octave_shift,
                                    semitones,
                                    &next_key,
                                    &next_octave)) {
        return false;
    }

    synth_chord_pad_pin_locks(&g_app.chords, (int8_t)(next_octave - g_app.global_octave_shift));
    g_app.key = next_key;
    g_app.global_octave_shift = next_octave;
    synth_chord_pad_clear_voice_anchor(&g_app.chords);
    ESP_LOGI(TAG, "key=%s octave=%d", synth_key_name(g_app.key), g_app.global_octave_shift);
    app_set_status("KEY CHANGED");
    app_refresh_held_chords();
    app_update_ui();
    return true;
}

static void step_global_octave(int8_t octaves)
{
    int8_t next = g_app.global_octave_shift;
    if (!synth_global_octave_step(g_app.global_octave_shift, octaves, &next)) {
        return;
    }

    g_app.global_octave_shift = next;
    synth_chord_pad_clear_voice_anchor(&g_app.chords);
    ESP_LOGI(TAG, "global octave=%d", g_app.global_octave_shift);
    app_set_status("OCTAVE CHANGED");
    app_refresh_held_chords();
    app_update_ui();
}

static void step_focused_button_octave(int8_t octaves)
{
    if ((g_app.chords.held_mask & (1U << g_app.chords.focus_slot)) == 0) {
        return;
    }

    int8_t next = g_app.button_octave_shift[g_app.chords.focus_slot];
    if (!synth_button_octave_step(g_app.button_octave_shift[g_app.chords.focus_slot],
                                  octaves,
                                  &next)) {
        return;
    }

    g_app.button_octave_shift[g_app.chords.focus_slot] = next;
    synth_chord_pad_clear_voice_anchor(&g_app.chords);
    ESP_LOGI(TAG, "chord %u octave=%d", (unsigned)(g_app.chords.focus_slot + 1), next);
    app_set_status("BUTTON OCTAVE");
    app_play_degree((uint8_t)(g_app.chords.focus_slot + 1));
    app_update_ui();
}

static void cycle_focused_chord_inversion(void)
{
    if (g_app.chords.held_mask == 0) {
        return;
    }

    uint8_t slot = synth_chord_pad_focused_slot(&g_app.chords);
    if (slot >= SYNTH_CHORD_BUTTON_COUNT) {
        return;
    }

    int8_t next = (int8_t)(g_app.chords.chord_inversion[slot] + 1);
    if (next > CHORD_INVERSION_MAX) {
        next = CHORD_INVERSION_MIN;
    }
    g_app.chords.chord_inversion[slot] = next;
    synth_chord_pad_clear_voice_anchor(&g_app.chords);
    ESP_LOGI(TAG,
             "chord %u inversion=%d",
             (unsigned)(slot + 1),
             g_app.chords.chord_inversion[slot]);
    app_set_status("INVERSION");
    app_play_degree((uint8_t)(slot + 1));
    app_update_ui();
}

static void toggle_focused_chord_lock(void)
{
    if (g_app.chords.held_mask == 0 || g_app.modifier == SYNTH_CHORD_MOD_NONE) {
        return;
    }

    uint8_t slot = synth_chord_pad_focused_slot(&g_app.chords);
    if (slot >= SYNTH_CHORD_BUTTON_COUNT) {
        return;
    }

    if (!synth_chord_pad_toggle_lock(&g_app.chords, slot, g_app.modifier, g_app.key)) {
        ESP_LOGI(TAG, "chord %u lock cleared", (unsigned)(slot + 1));
        app_set_status("LOCK OFF");
    } else {
        ESP_LOGI(TAG,
                 "chord %u lock=%s key=%s",
                 (unsigned)(slot + 1),
                 synth_chord_modifier_name(g_app.modifier),
                 synth_key_name(g_app.key));
        app_set_status("LOCKED");
    }
    app_play_degree((uint8_t)(slot + 1));
    app_update_ui();
}

static void step_bpm(int16_t delta)
{
    if (!synth_tempo_step(&g_app.tempo, delta)) {
        return;
    }

    ESP_LOGI(TAG, "bpm=%u", app_current_bpm());
    ESP_ERROR_CHECK_WITHOUT_ABORT(synth_looper_set_metronome_bpm(app_current_bpm()));
    if (g_app.fx.enabled[SYNTH_SETTING_DELAY]) {
        app_apply_delay_level();
    }
    app_set_status("BPM CHANGED");
    app_update_ui();
}

static void cycle_mode_param(void)
{
    switch (g_app.mode) {
    case SYNTH_PLAY_MODE_STRUM:
        g_app.play.strum_speed = (synth_strum_speed_t)((g_app.play.strum_speed + 1U) % SYNTH_STRUM_SPEED_COUNT);
        ESP_LOGI(TAG,
                 "strum speed=%s delay=%ums",
                 synth_strum_speed_name(g_app.play.strum_speed),
                 synth_strum_speed_delay_ms(g_app.play.strum_speed));
        app_set_status(synth_strum_speed_name(g_app.play.strum_speed));
        break;
    case SYNTH_PLAY_MODE_ARPEGGIO:
        g_app.play.arp_rate = (synth_rhythm_rate_t)((g_app.play.arp_rate + 1U) % SYNTH_RHYTHM_RATE_COUNT);
        g_app.play.arp_step_index = 0;
        ESP_LOGI(TAG, "arp rate=%s", synth_rhythm_rate_name(g_app.play.arp_rate));
        app_set_status(synth_rhythm_rate_name(g_app.play.arp_rate));
        break;
    case SYNTH_PLAY_MODE_REPEAT:
        g_app.play.repeat_rate = (synth_rhythm_rate_t)((g_app.play.repeat_rate + 1U) % SYNTH_RHYTHM_RATE_COUNT);
        g_app.play.repeat_next_ms = app_now_ms();
        ESP_LOGI(TAG, "repeat rate=%s", synth_rhythm_rate_name(g_app.play.repeat_rate));
        app_set_status(synth_rhythm_rate_name(g_app.play.repeat_rate));
        break;
    case SYNTH_PLAY_MODE_DRUM_MODE:
    case SYNTH_PLAY_MODE_AUTO_DRUM:
        g_app.drums.loop.kit = synth_drum_kit_step(g_app.drums.loop.kit, 1);
        ESP_LOGI(TAG, "drum kit=%s", synth_drum_kit_name(g_app.drums.loop.kit));
        app_set_status(synth_drum_kit_name(g_app.drums.loop.kit));
        break;
    case SYNTH_PLAY_MODE_DRUM_LOOPS:
        g_app.drums.loop.variation =
            synth_drum_loop_variation_step(g_app.drums.loop.variation, 1);
        ESP_LOGI(TAG,
                 "drum variation=%s",
                 synth_drum_loop_variation_name(g_app.drums.loop.variation));
        app_set_status(synth_drum_loop_variation_short_name(g_app.drums.loop.variation));
        break;
    default:
        if (!synth_play_mode_is_implemented(g_app.mode)) {
            app_warn_unimplemented_mode(g_app.mode);
        } else {
            app_set_status("NO PARAM");
        }
        break;
    }
    app_update_ui();
}

static synth_wheel_target_t current_wheel_target(uint32_t pressed)
{
    if ((pressed & (1UL << CONTROL_KEY_MENU)) != 0) {
        return SYNTH_WHEEL_TARGET_ATTACK;
    }
    if ((pressed & (1UL << CONTROL_SOUND_MENU)) != 0) {
        return SYNTH_WHEEL_TARGET_RELEASE;
    }
    if ((pressed & (1UL << CONTROL_MODE_MENU)) != 0) {
        return SYNTH_WHEEL_TARGET_FILTER;
    }
    if (g_app.mode == SYNTH_PLAY_MODE_MIXER &&
        synth_mixer_first_held_track(&g_app.mixer) < SYNTH_LOOPER_TRACK_COUNT) {
        return SYNTH_WHEEL_TARGET_LOOPER_TRACK;
    }
    if (g_app.mode == SYNTH_PLAY_MODE_MIC_SAMPLE &&
        synth_play_mode_is_implemented(g_app.mode)) {
        return synth_mic_sample_is_recording()
                   ? SYNTH_WHEEL_TARGET_NONE
                   : SYNTH_WHEEL_TARGET_MIC_GAIN;
    }
    return SYNTH_WHEEL_TARGET_VOLUME;
}

static bool current_wheel_target_percent(synth_wheel_target_t target,
                                         uint8_t *percent)
{
    if (percent == NULL) {
        return false;
    }

    switch (target) {
    case SYNTH_WHEEL_TARGET_ATTACK:
        *percent = synth_attack_wheel_percent(g_app.fx.attack_ms);
        return true;
    case SYNTH_WHEEL_TARGET_RELEASE:
        *percent = synth_release_wheel_percent(g_app.fx.release_ms);
        return true;
    case SYNTH_WHEEL_TARGET_FILTER:
        *percent = g_app.fx.filter_percent;
        return true;
    case SYNTH_WHEEL_TARGET_MIC_GAIN:
        *percent = g_app.mic_gain_percent;
        return true;
    case SYNTH_WHEEL_TARGET_LOOPER_TRACK: {
        uint8_t track = synth_mixer_first_held_track(&g_app.mixer);
        if (track >= SYNTH_LOOPER_TRACK_COUNT) {
            return false;
        }
        synth_looper_snapshot_t snapshot = {0};
        synth_looper_get_snapshot(&snapshot);
        *percent = snapshot.track_volume_percent[track];
        return true;
    }
    case SYNTH_WHEEL_TARGET_VOLUME:
        *percent = g_app.wheel.volume_percent;
        return true;
    case SYNTH_WHEEL_TARGET_NONE:
    default:
        return false;
    }
}

static void apply_wheel(int32_t delta, uint32_t pressed)
{
    synth_wheel_target_t target = current_wheel_target(pressed);
    uint8_t current = 0;
    if (!current_wheel_target_percent(target, &current)) {
        return;
    }
    uint8_t percent = synth_wheel_adjust_percent(current, delta, SYNTH_WHEEL_STEP_PERCENT);
    if (percent == current) {
        return;
    }

    if (target == SYNTH_WHEEL_TARGET_ATTACK) {
        synth_effects_set_attack_ms(&g_app.fx, synth_attack_ms_from_wheel(percent));
        app_apply_current_envelope();
        app_set_status("ATTACK");
    } else if (target == SYNTH_WHEEL_TARGET_RELEASE) {
        synth_effects_set_release_ms(&g_app.fx, synth_release_ms_from_wheel(percent));
        app_apply_current_envelope();
        app_set_status("RELEASE");
    } else if (target == SYNTH_WHEEL_TARGET_FILTER) {
        g_app.fx.filter_percent = percent;
        float cutoff_hz = synth_filter_cutoff_hz_from_wheel(percent);
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_set_filter_cutoff(cutoff_hz));
        ESP_LOGI(TAG,
                 "filter=%u%% cutoff=%.1fHz enabled=%s",
                 (unsigned)percent,
                 (double)cutoff_hz,
                 g_app.fx.enabled[SYNTH_SETTING_FILTER] ? "on" : "off");
        app_set_status("FILTER");
    } else if (target == SYNTH_WHEEL_TARGET_MIC_GAIN) {
        esp_err_t err = app_apply_mic_gain(percent);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "failed to set mic gain: %s", esp_err_to_name(err));
            app_set_status("MIC GAIN FAILED");
            return;
        }
        app_set_status("MIC GAIN");
    } else if (target == SYNTH_WHEEL_TARGET_LOOPER_TRACK) {
        uint8_t track = synth_mixer_first_held_track(&g_app.mixer);
        synth_mixer_mark_action(&g_app.mixer, track);
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_looper_set_track_volume(track, percent));
        app_set_status("LOOP VOL");
    } else {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_set_volume((float)percent / 100.0f));
        g_app.wheel.volume_percent = percent;
        ESP_LOGI(TAG, "master volume=%u%%", (unsigned)percent);
        app_set_status("VOLUME");
    }
}

void app_update_wheel(void)
{
    int32_t delta = synth_wheel_delta(&g_app.wheel, controls_wheel_position());
    if (delta != 0) {
        apply_wheel(delta, controls_pressed_mask());
        app_update_ui();
    }
}

void app_step_mode(int8_t steps)
{
    synth_play_mode_t previous = g_app.mode;
    synth_play_mode_t next = synth_play_mode_step(g_app.mode, steps);
    if (previous == next) {
        return;
    }

    if (previous == SYNTH_PLAY_MODE_MIC_SAMPLE &&
        synth_play_mode_is_implemented(previous)) {
        synth_mic_sample_cancel();
    }

    synth_app_playback_stop_strum(&g_app);
    synth_app_playback_stop_arp(&g_app);
    synth_app_playback_stop_repeat(&g_app);
    if (previous == SYNTH_PLAY_MODE_DRONE && g_app.drone_active) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_chord_off(g_app.drone_slot));
        g_app.drone_active = false;
        g_app.drone_slot = SYNTH_PLAY_NO_SLOT;
    }
    if ((previous == SYNTH_PLAY_MODE_DRUM_MODE || previous == SYNTH_PLAY_MODE_AUTO_DRUM) && previous != next) {
        synth_drum_modes_stop_auto(&g_app.drums);
    }
    if (synth_drum_modes_use_buttons(previous) && !synth_drum_modes_use_buttons(next)) {
        synth_chord_pad_clear_held(&g_app.chords);
    }
    if (previous == SYNTH_PLAY_MODE_MIXER) {
        synth_mixer_reset(&g_app.mixer);
    }
    synth_play_clear_arp_sources(&g_app.play, app_now_ms());

    g_app.mode = next;
    g_app.mode_bpm_submenu = false;
    app_apply_current_envelope_if_modified();
    if (g_app.mode == SYNTH_PLAY_MODE_MIXER) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_musical_all_off());
        synth_chord_pad_clear_held(&g_app.chords);
        synth_play_clear_arp_sources(&g_app.play, app_now_ms());
        synth_looper_nav_hide(&g_app.looper);
        app_set_status("MIXER");
    } else if (g_app.mode == SYNTH_PLAY_MODE_MIC_SAMPLE &&
               synth_play_mode_is_implemented(g_app.mode)) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_musical_all_off());
        synth_chord_pad_clear_held(&g_app.chords);
        strlcpy(g_app.chord_name, "MIC SAMPLE", sizeof(g_app.chord_name));
        app_set_status("HOLD BUTTON 1");
    } else if (g_app.mode == SYNTH_PLAY_MODE_ARPEGGIO) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_musical_all_off());
        synth_play_clear_arp_sources(&g_app.play, app_now_ms());
        app_refresh_held_chords();
    } else if (synth_drum_modes_use_buttons(g_app.mode)) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_musical_all_off());
        synth_chord_pad_clear_held(&g_app.chords);
        strlcpy(g_app.chord_name, synth_play_mode_short_name(g_app.mode), sizeof(g_app.chord_name));
        app_set_status(synth_drum_kit_name(g_app.drums.loop.kit));
    } else if (synth_play_mode_is_implemented(g_app.mode) && g_app.chords.held_mask != 0) {
        app_refresh_held_chords();
    } else if (!synth_play_mode_is_implemented(g_app.mode)) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_musical_all_off());
        app_warn_unimplemented_mode(g_app.mode);
    }

    ESP_LOGI(TAG, "mode=%s", synth_play_mode_name(g_app.mode));
    if (synth_play_mode_is_implemented(g_app.mode) && !synth_drum_modes_use_buttons(g_app.mode)) {
        app_set_status("MODE CHANGED");
    }
    app_update_ui();
}

static void handle_looper_click(void)
{
    synth_looper_nav_result_t result =
        synth_looper_nav_click(&g_app.looper, app_now_ms());
    apply_looper_result(&result);
}

static void handle_looper_clear_all(void)
{
    synth_looper_nav_result_t result = synth_looper_nav_clear_all();
    apply_looper_result(&result);
}

static void update_looper_joystick(control_joystick_direction_t direction)
{
    synth_looper_nav_result_t result =
        synth_looper_nav_handle_joystick(&g_app.looper,
                                         direction,
                                         synth_looper_current_track_is_waiting());
    apply_looper_result(&result);
}

void app_update_looper_periodic_ui(void)
{
    uint32_t now = app_now_ms();
    bool screen_visible = synth_looper_nav_visible(&g_app.looper) ||
                          g_app.mode == SYNTH_PLAY_MODE_MIXER;
    if (synth_looper_nav_periodic_due(&g_app.looper, screen_visible, now)) {
        app_update_ui();
    }
}

static void update_menu(synth_route_t route, control_joystick_direction_t direction)
{
    synth_menu_result_t result = synth_menu_update(
        route, direction, &g_app.last_menu_direction,
        g_app.chords.held_mask != 0, &g_app.mode_bpm_submenu);
    switch (result.action) {
    case SYNTH_MENU_KEY: step_key(result.steps); break;
    case SYNTH_MENU_GLOBAL_OCTAVE: step_global_octave(result.steps); break;
    case SYNTH_MENU_BUTTON_OCTAVE: step_focused_button_octave(result.steps); break;
    case SYNTH_MENU_SOUND: app_step_sound(result.steps); break;
    case SYNTH_MENU_EFFECT: app_step_effect(result.steps); break;
    case SYNTH_MENU_MODE: app_step_mode(result.steps); break;
    case SYNTH_MENU_BPM: step_bpm(result.steps); break;
    case SYNTH_MENU_CYCLE_PARAM: cycle_mode_param(); break;
    case SYNTH_MENU_ENTER_BPM:
    case SYNTH_MENU_LEAVE_BPM:
        app_set_status(result.action == SYNTH_MENU_ENTER_BPM ? "BPM" : "MODE MENU");
        app_update_ui();
        break;
    case SYNTH_MENU_NONE:
    default:
        break;
    }
}

void app_update_joystick(void)
{
    control_joystick_t joystick;
    controls_joystick_read(&joystick);
    g_app.joystick_direction = joystick.direction;

    uint32_t pressed = controls_pressed_mask();
    synth_route_t route = synth_route(
        (pressed & (1UL << CONTROL_KEY_MENU)) != 0,
        (pressed & (1UL << CONTROL_SOUND_MENU)) != 0,
        (pressed & (1UL << CONTROL_MODE_MENU)) != 0,
        /* While recording the stick plays (modifiers, key), never navigates. */
        synth_looper_nav_visible(&g_app.looper) && !synth_looper_take_in_progress(),
        g_app.mode,
        g_app.chords.held_mask != 0);

    if (route == SYNTH_ROUTE_KEY_MENU) {
        update_menu(route, joystick.direction);
        app_update_ui();
        return;
    }
    if (route == SYNTH_ROUTE_SOUND_MENU) {
        update_menu(route, joystick.direction);
        app_update_ui();
        return;
    }
    if (route == SYNTH_ROUTE_MODE_MENU) {
        update_menu(route, joystick.direction);
        app_update_ui();
        return;
    }
    g_app.last_menu_direction = CONTROL_JOYSTICK_CENTER;

    if (route == SYNTH_ROUTE_LOOPER) {
        update_looper_joystick(joystick.direction);
        g_app.last_play_direction = CONTROL_JOYSTICK_CENTER;
        return;
    }
    synth_looper_nav_reset_direction(&g_app.looper);

    if (route == SYNTH_ROUTE_MIXER) {
        g_app.last_play_direction = joystick.direction;
        if (g_app.modifier != SYNTH_CHORD_MOD_NONE) {
            g_app.modifier = SYNTH_CHORD_MOD_NONE;
            app_update_ui();
        }
        return;
    }

    if (route == SYNTH_ROUTE_DRUMS) {
        if (joystick.direction != g_app.last_play_direction) {
            synth_drum_result_t result =
                synth_drum_modes_joystick(&g_app.drums,
                                          g_app.mode,
                                          g_app.chords.held_mask,
                                          joystick.direction,
                                          app_now_ms());
            app_apply_drum_result(&result);
        }
        g_app.last_play_direction = joystick.direction;
        if (g_app.modifier != SYNTH_CHORD_MOD_NONE) {
            g_app.modifier = SYNTH_CHORD_MOD_NONE;
            app_update_ui();
        }
        return;
    }

    int8_t key_shift = synth_chord_key_shift(g_app.joystick_mode, joystick.direction);
    if (key_shift != 0) {
        /* Clear an earlier quality gesture before rebuilding held chords. */
        bool had_modifier = g_app.modifier != SYNTH_CHORD_MOD_NONE;
        g_app.modifier = SYNTH_CHORD_MOD_NONE;
        if (joystick.direction != g_app.last_play_direction) {
            if (!step_key(key_shift) && had_modifier) {
                app_refresh_held_chords();
                app_update_ui();
            }
        }
        g_app.last_play_direction = joystick.direction;
        return;
    }

    if (g_app.chords.held_mask == 0) {
        g_app.last_play_direction = joystick.direction;
        if (g_app.modifier != SYNTH_CHORD_MOD_NONE) {
            g_app.modifier = SYNTH_CHORD_MOD_NONE;
            app_update_ui();
        }
        return;
    }

    g_app.last_play_direction = joystick.direction;
    synth_chord_modifier_t modifier = synth_chord_modifier_from_joystick(g_app.joystick_mode, joystick.direction);
    if (modifier == g_app.modifier) {
        return;
    }

    g_app.modifier = modifier;
    ESP_LOGI(TAG, "joystick modifier=%s", synth_chord_modifier_name(modifier));
    app_refresh_held_chords();
    app_update_ui();
}

static void handle_mode_button_tap(void)
{
    synth_tempo_tap_result_t tap =
        synth_tempo_tap(&g_app.tempo, app_now_ms());
    if (!tap.changed) {
        return;
    }

    if (g_app.fx.enabled[SYNTH_SETTING_DELAY]) {
        app_apply_delay_level();
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(synth_looper_set_metronome_bpm(app_current_bpm()));
    ESP_LOGI(TAG, "tap tempo bpm=%u taps=%u", tap.bpm, tap.tap_count);
    app_set_status("TAP TEMPO");
    app_update_ui();
}

static void handle_mixer_joystick_click(void)
{
    synth_mixer_result_t result =
        synth_mixer_handle_joystick_click(&g_app.mixer);
    app_apply_mixer_result(&result);
}

void app_handle_menu_event(const control_event_t *event)
{
    if (event->type != CONTROL_EVENT_SWITCH_PRESSED) {
        if (event->sw == CONTROL_KEY_MENU) {
            synth_looper_nav_finish_menu_hold(&g_app.looper);
        }
        app_update_ui();
        return;
    }

    if (event->sw == CONTROL_JOYSTICK_CLICK) {
        if (controls_switch_is_pressed(CONTROL_SOUND_MENU)) {
            app_toggle_current_effect();
        } else if (controls_switch_is_pressed(CONTROL_MODE_MENU)) {
            app_set_status("MODE MENU");
            app_update_ui();
        } else if (controls_switch_is_pressed(CONTROL_KEY_MENU)) {
            if (synth_looper_nav_visible(&g_app.looper)) {
                synth_looper_nav_mark_menu_clear_used(&g_app.looper);
                handle_looper_clear_all();
            } else {
                app_set_status("KEY MENU");
                app_update_ui();
            }
        } else if (g_app.mode == SYNTH_PLAY_MODE_MIXER) {
            handle_mixer_joystick_click();
        } else {
            handle_looper_click();
        }
    } else if (event->sw == CONTROL_KEY_MENU ||
               event->sw == CONTROL_SOUND_MENU ||
               event->sw == CONTROL_MODE_MENU) {
        if (g_app.chords.held_mask != 0) {
            uint8_t slot = g_app.chords.focus_slot;
            if (!synth_chord_pad_held_since(&g_app.chords,
                                            slot,
                                            app_now_ms(),
                                            CHORD_SHORTCUT_MIN_HOLD_MS)) {
                /* Pressed together with the chord: the player meant the
                 * function+chord combo (Red: mode/arp, Yellow: sound), not a
                 * per-button octave/inversion/lock. Gray has no combo. */
                uint8_t degree = (uint8_t)(slot + 1U);
                if (event->sw == CONTROL_MODE_MENU) {
                    app_release_degree(degree);
                    app_apply_mode_button_combo(degree);
                } else if (event->sw == CONTROL_SOUND_MENU) {
                    app_release_degree(degree);
                    app_apply_sound_button_combo(degree);
                }
                return;
            }
            if (event->sw == CONTROL_KEY_MENU) {
                step_focused_button_octave(-1);
            } else if (event->sw == CONTROL_SOUND_MENU) {
                if (g_app.modifier != SYNTH_CHORD_MOD_NONE) {
                    toggle_focused_chord_lock();
                } else {
                    cycle_focused_chord_inversion();
                }
            } else if (event->sw == CONTROL_MODE_MENU) {
                step_focused_button_octave(1);
            }
            return;
        }

        if (event->sw == CONTROL_KEY_MENU && synth_looper_nav_visible(&g_app.looper)) {
            synth_looper_nav_begin_menu_hold(&g_app.looper);
        } else {
            synth_looper_nav_hide(&g_app.looper);
        }
        if (event->sw == CONTROL_MODE_MENU) {
            handle_mode_button_tap();
        }
        app_update_ui();
    }
}
