#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app/internal.h"
#include "app/mic.h"
#include "app/playback.h"
#include "board/board.h"
#include "board/controls.h"
#include "engine/drum_kits.h"
#include "engine/engine.h"
#include "engine/looper.h"
#include "engine/mic.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "SYNTH_APP";

static const uint32_t MIC_SAMPLE_UI_MS = 100;

esp_err_t app_apply_mic_gain(uint8_t percent)
{
    float total_gain = synth_mic_gain_from_percent(percent);
    float requested_analog_db = total_gain > 1.0f ? 20.0f * log10f(total_gain) : 0.0f;
    float applied_analog_db = 0.0f;
    esp_err_t err = board_mic_set_gain_db(requested_analog_db, &applied_analog_db);
    if (err != ESP_OK) {
        return err;
    }

    synth_mic_gain_plan_t plan = {0};
    synth_mic_gain_plan(percent, applied_analog_db, &plan);
    g_app.mic_gain_percent = percent;
    g_app.mic_digital_gain = plan.digital_gain;
    ESP_LOGI(TAG,
             "mic gain=%.2fx analog=%.1fdB digital=%.3fx",
             (double)plan.total_gain,
             (double)plan.analog_gain_db,
             (double)plan.digital_gain);
    return ESP_OK;
}

static uint8_t slot_from_degree(uint8_t degree)
{
    return degree > 0 ? (uint8_t)(degree - 1) : 0;
}

static bool build_chord(uint8_t degree, synth_chord_t *chord)
{
    synth_chord_build_context_t context = {
        .key = g_app.key,
        .scale = g_app.scale,
        .global_octave_shift = g_app.global_octave_shift,
        .button_octave_shift = g_app.button_octave_shift,
        .modifier = g_app.modifier,
        .focus_slot = g_app.chords.focus_slot,
        .held_mask = g_app.chords.held_mask,
        .locked_modifier = g_app.chords.locked_modifier,
        .locked_key = g_app.chords.locked_key,
        .locked_octave = g_app.chords.locked_octave,
        .bass_mode = g_app.bass_mode,
        .slash_bass_slot = g_app.slash_bass_slot,
        .chord_inversion = g_app.chords.chord_inversion,
        .voice_leading_enabled = g_app.voice_leading_enabled,
        .voice_anchor = &g_app.chords.voice_anchor,
        .voice_anchor_valid = g_app.chords.voice_anchor_valid,
    };
    return synth_chord_build_for_degree(&context, degree, chord);
}

void app_warn_unimplemented_mode(synth_play_mode_t mode)
{
    ESP_LOGW(TAG, "play mode %s is visible in UI but not implemented yet", synth_play_mode_name(mode));
    app_set_status("WARN MODE TODO");
}

static bool build_play_layer(synth_chord_t *layer)
{
    uint8_t slash_bass_slot = synth_chord_bass_slot(UINT8_MAX,
                                                    g_app.chords.held_mask,
                                                    g_app.bass_mode,
                                                    g_app.slash_bass_slot);
    return synth_chord_build_layer(g_app.chords.held_chords,
                                   g_app.chords.held_chord_valid,
                                   g_app.chords.held_mask,
                                   g_app.bass_mode,
                                   slash_bass_slot,
                                   layer);
}

static void render_play_layer(void)
{
    synth_chord_t layer = {0};
    if (!build_play_layer(&layer)) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_chord_off(0));
        strlcpy(g_app.chord_name, "---", sizeof(g_app.chord_name));
        app_set_status("READY");
        app_update_ui();
        return;
    }

    esp_err_t err = synth_amy_chord_on(0, &layer);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to play layer: %s", esp_err_to_name(err));
        return;
    }
    synth_chord_pad_remember_voice_anchor(&g_app.chords, &layer);

    strlcpy(g_app.chord_name, layer.name, sizeof(g_app.chord_name));
    app_set_status(layer.note_count > 3 ? "LAYER" : "PLAYING");
    app_update_ui();
}

void app_play_degree(uint8_t degree)
{
    app_apply_pending_sound_now();

    synth_chord_t chord = {0};
    if (!build_chord(degree, &chord)) {
        ESP_LOGW(TAG, "failed to build chord degree=%u", degree);
        return;
    }

    uint8_t slot = slot_from_degree(degree);
    g_app.chords.held_chords[slot] = chord;
    g_app.chords.held_chord_valid[slot] = true;

    if (!synth_play_mode_is_implemented(g_app.mode)) {
        app_warn_unimplemented_mode(g_app.mode);
        strlcpy(g_app.chord_name, chord.name, sizeof(g_app.chord_name));
        app_update_ui();
        return;
    }

    if (g_app.mode == SYNTH_PLAY_MODE_ARPEGGIO) {
        synth_play_queue_arp_source(&g_app.play, slot, &chord, app_now_ms());
        strlcpy(g_app.chord_name, chord.name, sizeof(g_app.chord_name));
        app_set_status("ARP");
        app_update_ui();
        return;
    }

    if (g_app.mode == SYNTH_PLAY_MODE_STRUM) {
        strlcpy(g_app.chord_name, chord.name, sizeof(g_app.chord_name));
        synth_app_playback_start_strum(&g_app, slot, &chord);
        synth_chord_pad_remember_voice_anchor(&g_app.chords, &chord);
        app_update_ui();
        return;
    }

    if (g_app.mode == SYNTH_PLAY_MODE_LEAD) {
        synth_chord_t note = {0};
        synth_chord_root_note(&chord, &note);
        esp_err_t err = synth_amy_chord_on(slot, &note);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "failed to play lead note: %s", esp_err_to_name(err));
            return;
        }
        synth_chord_pad_remember_voice_anchor(&g_app.chords, &note);
        strlcpy(g_app.chord_name, note.name, sizeof(g_app.chord_name));
        app_set_status("LEAD");
        app_update_ui();
        return;
    }

    if (g_app.mode == SYNTH_PLAY_MODE_DRONE) {
        if (g_app.drone_active && g_app.drone_slot != slot) {
            ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_chord_off(g_app.drone_slot));
        }
        esp_err_t err = synth_amy_chord_on(slot, &chord);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "failed to play drone: %s", esp_err_to_name(err));
            return;
        }
        g_app.drone_active = true;
        g_app.drone_slot = slot;
        synth_chord_pad_remember_voice_anchor(&g_app.chords, &chord);
        strlcpy(g_app.chord_name, chord.name, sizeof(g_app.chord_name));
        app_set_status("DRONE");
        app_update_ui();
        return;
    }

    if (g_app.mode == SYNTH_PLAY_MODE_REPEAT) {
        synth_play_queue_repeat_source(&g_app.play, slot, app_now_ms());
        strlcpy(g_app.chord_name, chord.name, sizeof(g_app.chord_name));
        app_set_status("REPEAT");
        app_update_ui();
        return;
    }

    render_play_layer();
}

void app_refresh_held_chords(void)
{
    if (synth_drum_modes_use_buttons(g_app.mode)) {
        return;
    }
    for (uint8_t slot = 0; slot < SYNTH_CHORD_BUTTON_COUNT; ++slot) {
        if ((g_app.chords.held_mask & (1U << slot)) != 0) {
            app_play_degree((uint8_t)(slot + 1));
        }
    }
}

void app_apply_mixer_result(const synth_mixer_result_t *result)
{
    if (result == NULL || !result->handled) {
        return;
    }

    if (result->focus_track < SYNTH_LOOPER_TRACK_COUNT) {
        g_app.chords.focus_slot = result->focus_track;
    }

    switch (result->action) {
    case SYNTH_MIXER_ACTION_TOGGLE_METRONOME:
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_looper_toggle_metronome(app_current_bpm()));
        break;
    case SYNTH_MIXER_ACTION_TOGGLE_MUTE:
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_looper_toggle_track_mute(result->action_track));
        break;
    case SYNTH_MIXER_ACTION_TOGGLE_SOLO:
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_looper_toggle_track_solo(result->action_track));
        break;
    case SYNTH_MIXER_ACTION_TOGGLE_PAUSE:
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_looper_toggle_pause());
        break;
    case SYNTH_MIXER_ACTION_NONE:
    default:
        break;
    }

    if (result->status != NULL) {
        app_set_status(result->status);
    }
    if (result->ui_dirty) {
        app_update_ui();
    }
}

static bool handle_mixer_chord_event(const control_event_t *event, uint8_t degree)
{
    if (g_app.mode != SYNTH_PLAY_MODE_MIXER) {
        return false;
    }

    synth_mixer_result_t result =
        synth_mixer_button(&g_app.mixer, degree, event->type == CONTROL_EVENT_SWITCH_PRESSED);
    app_apply_mixer_result(&result);
    return result.handled;
}

void app_play_drum_hits(uint8_t hits)
{
    for (uint8_t voice = 0; voice < SYNTH_DRUM_VOICE_COUNT; ++voice) {
        if ((hits & (1U << voice)) == 0) {
            continue;
        }
        esp_err_t err = synth_drum_kit_play(g_app.drums.loop.kit,
                                            (synth_drum_voice_t)voice,
                                            synth_drums_default_velocity((synth_drum_voice_t)voice, true),
                                            0);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "drum hit failed voice=%u: %s", (unsigned)voice, esp_err_to_name(err));
        }
    }
}

void app_apply_drum_result(const synth_drum_result_t *result)
{
    if (result == NULL || !result->handled) {
        return;
    }
    app_play_drum_hits(result->hits);
    if (result->label != NULL) {
        strlcpy(g_app.chord_name, result->label, sizeof(g_app.chord_name));
    }
    if (result->status != NULL) {
        app_set_status(result->status);
    }
    if (result->ui_dirty) {
        app_update_ui();
    }
}

void app_release_degree(uint8_t degree)
{
    uint8_t slot = slot_from_degree(degree);
    bool was_held = (g_app.chords.held_mask & (1U << slot)) != 0;
    g_app.chords.held_mask &= (uint8_t)~(1U << slot);
    g_app.chords.held_chord_valid[slot] = false;
    synth_play_clear_arp_source(&g_app.play, slot);

    if (synth_drum_modes_use_buttons(g_app.mode)) {
        if (!was_held) {
            return;
        }
        synth_drum_result_t result = synth_drum_modes_release(&g_app.drums, g_app.mode, degree);
        app_apply_drum_result(&result);
        return;
    }

    if (g_app.slash_bass_slot == slot) {
        uint8_t replacement = synth_chord_pad_first_held_slot_except(g_app.chords.held_mask, UINT8_MAX);
        g_app.slash_bass_slot = replacement < SYNTH_CHORD_BUTTON_COUNT ? replacement : UINT8_MAX;
    }

    if (g_app.mode == SYNTH_PLAY_MODE_DRONE) {
        app_set_status(g_app.drone_active ? "DRONE" : "READY");
        app_update_ui();
        return;
    }

    if (g_app.mode == SYNTH_PLAY_MODE_PLAY) {
        render_play_layer();
        return;
    }

    if (g_app.mode == SYNTH_PLAY_MODE_STRUM && g_app.play.strum_slot == slot) {
        synth_app_playback_stop_strum(&g_app);
    } else if (g_app.mode == SYNTH_PLAY_MODE_ARPEGGIO) {
        if (g_app.chords.held_mask == 0) {
            synth_app_playback_stop_arp(&g_app);
        }
    } else if (g_app.mode == SYNTH_PLAY_MODE_REPEAT) {
        if (g_app.chords.held_mask == 0) {
            synth_app_playback_stop_repeat(&g_app);
        }
    } else {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_chord_off(slot));
    }

    if (g_app.chords.held_mask == 0) {
        synth_app_playback_stop_arp(&g_app);
        if (g_app.mode != SYNTH_PLAY_MODE_DRONE) {
            synth_app_playback_stop_repeat(&g_app);
        }
        app_set_status("READY");
    } else if (g_app.mode == SYNTH_PLAY_MODE_PLAY) {
        uint8_t next_slot = synth_chord_pad_active_valid_slot(&g_app.chords, g_app.chords.held_chord_valid);
        if (next_slot != SYNTH_PLAY_NO_SLOT) {
            app_play_degree((uint8_t)(next_slot + 1));
        }
    }
    app_update_ui();
}

static void sync_play_modifier_from_joystick(void)
{
    control_joystick_t joystick;
    controls_joystick_read(&joystick);

    g_app.joystick_direction = joystick.direction;
    g_app.last_play_direction = joystick.direction;

    synth_chord_modifier_t modifier =
        synth_chord_modifier_from_joystick(g_app.joystick_mode, joystick.direction);
    if (modifier == g_app.modifier) {
        return;
    }

    g_app.modifier = modifier;
    ESP_LOGI(TAG, "joystick modifier=%s", synth_chord_modifier_name(modifier));
}

void app_apply_sound_button_combo(uint8_t degree)
{
    app_apply_sound_immediately(synth_sound_quick_select(degree));
    app_set_status("SOUND SELECTED");
    app_refresh_held_chords();
    app_update_ui();
}

void app_apply_mode_button_combo(uint8_t degree)
{
    if (g_app.mode == SYNTH_PLAY_MODE_ARPEGGIO && degree <= 6) {
        g_app.play.arp_pattern = (synth_arp_pattern_t)(degree - 1);
        g_app.play.arp_step_index = 0;
        ESP_LOGI(TAG, "arp pattern=%s", synth_arp_pattern_name(g_app.play.arp_pattern));
        app_set_status(synth_arp_pattern_name(g_app.play.arp_pattern));
    } else if (g_app.mode == SYNTH_PLAY_MODE_ARPEGGIO && degree == 7) {
        g_app.play.arp_chord_mode = (synth_arp_chord_mode_t)((g_app.play.arp_chord_mode + 1U) %
                                                        SYNTH_ARP_CHORD_MODE_COUNT);
        ESP_LOGI(TAG, "arp chord mode=%s", synth_arp_chord_mode_name(g_app.play.arp_chord_mode));
        app_set_status(synth_arp_chord_mode_name(g_app.play.arp_chord_mode));
    } else if (g_app.mode == SYNTH_PLAY_MODE_DRUM_MODE) {
        synth_drum_result_t result = synth_drum_modes_set_kit(&g_app.drums, degree);
        app_apply_drum_result(&result);
    } else {
        synth_play_mode_t next = synth_play_mode_quick_select(degree);
        app_step_mode((int8_t)((int)next - (int)g_app.mode));
        if (synth_play_mode_is_implemented(g_app.mode)) {
            app_set_status(synth_play_mode_short_name(g_app.mode));
        }
    }
    app_update_ui();
}

void app_handle_chord_event(const control_event_t *event)
{
    uint8_t slot = 0;
    if (!control_switch_chord_slot(event->sw, &slot)) {
        return;
    }
    uint8_t degree = (uint8_t)(slot + 1U);

    if (degree == 1 && event->type != CONTROL_EVENT_SWITCH_PRESSED &&
        g_app.mic_record_button_down) {
        g_app.mic_record_button_down = false;
        if (synth_mic_sample_is_recording()) {
            synth_mic_sample_request_stop();
            app_set_status("MIC ANALYZE");
            app_update_ui();
        }
        return;
    }

    if (event->type == CONTROL_EVENT_SWITCH_PRESSED) {
        synth_chord_pad_note_press(&g_app.chords, slot, app_now_ms());
        if (controls_switch_is_pressed(CONTROL_SOUND_MENU)) {
            app_apply_sound_button_combo(degree);
            return;
        }
        if (controls_switch_is_pressed(CONTROL_MODE_MENU)) {
            app_apply_mode_button_combo(degree);
            return;
        }

        if (handle_mixer_chord_event(event, degree)) {
            return;
        }

        if (g_app.mode == SYNTH_PLAY_MODE_MIC_SAMPLE &&
            synth_play_mode_is_implemented(g_app.mode)) {
            if (degree != 1) {
                app_set_status("USE BUTTON 1");
                app_update_ui();
                return;
            }
            ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_musical_all_off());
            synth_chord_pad_clear_held(&g_app.chords);
            esp_err_t err = synth_mic_sample_begin(g_app.mic_digital_gain);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "mic capture start failed: %s", esp_err_to_name(err));
                app_set_status("MIC START FAILED");
            } else {
                g_app.mic_record_button_down = true;
                strlcpy(g_app.chord_name, "RECORDING", sizeof(g_app.chord_name));
                app_set_status("MIC RECORDING");
            }
            synth_mic_sample_snapshot(&g_app.mic_sample);
            app_update_ui();
            return;
        }

        if (synth_drum_modes_use_buttons(g_app.mode)) {
            g_app.chords.held_mask |= 1U << slot;
            g_app.chords.focus_slot = slot;
            synth_audio_clock_t clock = app_audio_clock();
            synth_drum_result_t result =
                synth_drum_modes_press(&g_app.drums,
                                       g_app.mode,
                                       degree,
                                       g_app.joystick_direction,
                                       app_current_bpm(),
                                       app_now_ms(),
                                       &clock);
            app_apply_drum_result(&result);
            app_publish_beat_grid();
            return;
        }

        if (g_app.bass_mode == SYNTH_BASS_MODE_SLASH &&
            g_app.chords.held_mask != 0 &&
            (g_app.chords.held_mask & (1U << slot)) == 0) {
            uint8_t bass_slot = synth_chord_pad_active_valid_slot(&g_app.chords, g_app.chords.held_chord_valid);
            if (bass_slot < SYNTH_CHORD_BUTTON_COUNT) {
                g_app.slash_bass_slot = bass_slot;
            }
        } else if (g_app.bass_mode == SYNTH_BASS_MODE_SLASH &&
                   g_app.chords.held_mask == 0) {
            g_app.slash_bass_slot = slot;
        }

        sync_play_modifier_from_joystick();
        g_app.chords.held_mask |= 1U << slot;
        g_app.chords.focus_slot = slot;
        app_play_degree(degree);
    } else {
        if (g_app.mode == SYNTH_PLAY_MODE_MIC_SAMPLE &&
            synth_play_mode_is_implemented(g_app.mode)) {
            return;
        }
        if (handle_mixer_chord_event(event, degree)) {
            return;
        }
        app_release_degree(degree);
    }
}

void app_update_mic_sample(void)
{
    synth_mic_sample_snapshot_t snapshot = {0};
    synth_mic_sample_snapshot(&snapshot);
    uint32_t now = app_now_ms();

    if (snapshot.state == SYNTH_MIC_SAMPLE_CAPTURED) {
        app_set_status("MIC ANALYZING");
        g_app.mic_sample = snapshot;
        app_update_ui();

        esp_err_t err = synth_app_mic_finalize(&g_app.mic_sample);

        if (err != ESP_OK) {
            ESP_LOGE(TAG, "mic sample finalization failed: %s", esp_err_to_name(err));
            app_set_status("MIC SAMPLE FAILED");
            app_update_ui();
            return;
        }

        app_apply_sound_immediately(SYNTH_SOUND_MIC_SAMPLE);
        app_step_mode((int8_t)((int)SYNTH_PLAY_MODE_LEAD - (int)g_app.mode));
        strlcpy(g_app.chord_name, "MIC", sizeof(g_app.chord_name));
        if (g_app.mic_sample.pitch.pitched) {
            snprintf(g_app.status,
                     sizeof(g_app.status),
                     "MIC %.1fHZ READY",
                     (double)g_app.mic_sample.pitch.frequency_hz);
        } else {
            app_set_status("MIC RAW READY");
        }
        ESP_LOGI(TAG,
                 "mic capture ready frames=%" PRIu32 " peak=%d clipped=%" PRIu32
                 " pitch=%s frequency=%.2fHz confidence=%.3f",
                 g_app.mic_sample.frames,
                 g_app.mic_sample.peak,
                 g_app.mic_sample.clipped_samples,
                 g_app.mic_sample.pitch.pitched ? "detected" : "raw",
                 (double)g_app.mic_sample.pitch.frequency_hz,
                 (double)g_app.mic_sample.pitch.confidence);
        app_update_ui();
        return;
    }

    if (snapshot.state == SYNTH_MIC_SAMPLE_RECORDING &&
        (int32_t)(now - g_app.mic_last_ui_ms) >= 0) {
        g_app.mic_sample = snapshot;
        g_app.mic_last_ui_ms = now + MIC_SAMPLE_UI_MS;
        app_update_ui();
    }
}
