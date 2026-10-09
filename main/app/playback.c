#include "app/playback.h"

#include <stdio.h>

#include "app/internal.h"
#include "domain/chord_pad.h"
#include "domain/play.h"
#include "engine/engine.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_random.h"

static const char *TAG = "SYNTH_APP";

/* Plays a strum, arpeggio or repeat action on the engine. */
static esp_err_t apply(const synth_play_action_t *action)
{
    if (action->release_slot != SYNTH_PLAY_NO_SLOT) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_chord_off(action->release_slot));
    }
    switch (action->kind) {
    case SYNTH_PLAY_ACTION_CHORD_ON:
        return synth_amy_chord_on(action->slot, &action->chord);
    case SYNTH_PLAY_ACTION_VOICE_ON:
        return synth_amy_chord_voice_on(action->slot, &action->chord, action->voice);
    case SYNTH_PLAY_ACTION_CHORD_OFF:
        ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_chord_off(action->slot));
        return ESP_OK;
    case SYNTH_PLAY_ACTION_NONE:
    default:
        return ESP_OK;
    }
}

void app_playback_stop_strum(void)
{
    synth_play_action_t release = synth_play_stop_strum(&g_app.play);
    apply(&release);
}

void app_playback_start_strum(uint8_t slot, const synth_chord_t *chord)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_musical_all_off());
    synth_play_start_strum(&g_app.play, slot, chord, app_now_ms());
    snprintf(g_app.status, sizeof(g_app.status), "%s", "STRUM");
}

void app_playback_stop_arp(void)
{
    synth_play_action_t release = synth_play_stop_arp(&g_app.play);
    apply(&release);
}

void app_playback_stop_repeat(void)
{
    synth_play_action_t release = synth_play_stop_repeat(&g_app.play);
    apply(&release);
}

static void update_strum(uint32_t now)
{
    synth_play_action_t action = synth_play_strum_tick(&g_app.play, g_app.chords.held_mask, now);
    esp_err_t err = apply(&action);
    if (action.kind != SYNTH_PLAY_ACTION_VOICE_ON) {
        return;
    }
    /* NOT_FOUND / NOT_SUPPORTED: the chord has no further voice. */
    if (err != ESP_OK && err != ESP_ERR_NOT_FOUND && err != ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "failed to strum voice %u: %s", action.voice, esp_err_to_name(err));
    }
    synth_play_strum_result(&g_app.play, err == ESP_OK, now);
}

static void update_arp(uint32_t now)
{
    uint8_t slot = synth_chord_pad_active_valid_slot(&g_app.chords, g_app.play.arp_chord_valid);
    uint32_t random = g_app.play.arp_pattern == SYNTH_ARP_PATTERN_RANDOM ? esp_random() : 0;
    synth_play_action_t action = synth_play_arp_tick(&g_app.play, slot, now, random);
    esp_err_t err = apply(&action);
    if (action.kind != SYNTH_PLAY_ACTION_CHORD_ON) {
        return;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to play arp step: %s", esp_err_to_name(err));
        return;
    }
    synth_chord_pad_remember_voice_anchor(&g_app.chords, &action.chord);
    synth_play_arp_played(&g_app.play, slot, synth_tempo_bpm(&g_app.tempo), now);
}

static void update_repeat(uint32_t now)
{
    uint8_t slot = synth_chord_pad_active_valid_slot(&g_app.chords, g_app.chords.held_chord_valid);
    uint16_t bpm = synth_tempo_bpm(&g_app.tempo);
    synth_play_action_t action = synth_play_repeat_tick(&g_app.play, slot, g_app.chords.held_chords, bpm, now);
    esp_err_t err = apply(&action);
    if (action.kind != SYNTH_PLAY_ACTION_CHORD_ON) {
        return;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to repeat chord: %s", esp_err_to_name(err));
        return;
    }
    synth_chord_pad_remember_voice_anchor(&g_app.chords, &action.chord);
    synth_play_repeat_played(&g_app.play, bpm, now);
}

void app_playback_update(void)
{
    uint32_t now = app_now_ms();
    if (g_app.mode == SYNTH_PLAY_MODE_STRUM) {
        update_strum(now);
    } else if (g_app.mode == SYNTH_PLAY_MODE_ARPEGGIO) {
        update_arp(now);
    } else if (g_app.mode == SYNTH_PLAY_MODE_REPEAT) {
        update_repeat(now);
    }
}
