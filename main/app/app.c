#include "app/app.h"

#include <stdatomic.h>
#include <string.h>

#include "app/internal.h"
#include "app/playback.h"
#include "app/ui.h"
#include "board/board.h"
#include "board/controls.h"
#include "engine/beat.h"
#include "engine/engine.h"
#include "engine/looper.h"
#include "engine/mic.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "SYNTH_APP";

synth_app_state_t g_app = {
    .key = SYNTH_KEY_C,
    .scale = SYNTH_SCALE_MAJOR,
    .global_octave_shift = SYNTH_GLOBAL_OCTAVE_DEFAULT,
    .modifier = SYNTH_CHORD_MOD_NONE,
    .joystick_mode = SYNTH_JOYSTICK_MODE_DEFAULT,
    .bass_mode = SYNTH_BASS_MODE_OFF,
    .voice_leading_enabled = false,
    .chords = SYNTH_CHORD_PAD_INITIALIZER,
    .sound = SYNTH_SOUND_SELECTION_INITIALIZER(SYNTH_SOUND_SAW),
    .mode = SYNTH_PLAY_MODE_PLAY,
    .tempo = SYNTH_TEMPO_INITIALIZER,
    .fx = SYNTH_EFFECTS_INITIALIZER,
    .play = SYNTH_PLAY_STATE_INITIALIZER,
    .wheel = SYNTH_WHEEL_INITIALIZER,
    .mic_gain_percent = 23,
    .mic_digital_gain = 1.0f,
    .last_menu_direction = CONTROL_JOYSTICK_CENTER,
    .last_play_direction = CONTROL_JOYSTICK_CENTER,
    .joystick_direction = CONTROL_JOYSTICK_CENTER,
    .slash_bass_slot = UINT8_MAX,
    .drone_slot = UINT8_MAX,
    .looper = SYNTH_LOOPER_NAV_INITIALIZER,
    .mixer = SYNTH_MIXER_INITIALIZER,
    .drums = SYNTH_DRUM_MODES_INITIALIZER,
    .lfo = SYNTH_MODULATION_INITIALIZER,
    .tremolo = SYNTH_MODULATION_INITIALIZER,
    .chord_name = "---",
    .status = "READY",
};

uint32_t app_now_ms(void)
{
    return pdTICKS_TO_MS(xTaskGetTickCount());
}

/* Bytes. AMY events are 876 bytes each and sound changes nest several frames
 * that hold one; 4096 overflowed on Juno<->DX7 changes. */
static const uint32_t APP_TASK_STACK_SIZE = 8192;
static const UBaseType_t APP_TASK_PRIORITY = 5;
static const BaseType_t APP_TASK_CORE = 0;
static const TickType_t APP_UPDATE_TICKS = pdMS_TO_TICKS(20);
static const uint8_t MIC_GAIN_UNITY_PERCENT = 23;

uint16_t app_current_bpm(void)
{
    return synth_tempo_bpm(&g_app.tempo);
}

/* Snapshot requests, served on the app task so the copy is consistent. */
static _Atomic(synth_app_snapshot_t *) s_snapshot_request;
static SemaphoreHandle_t s_snapshot_done;

esp_err_t synth_app_snapshot(synth_app_snapshot_t *snapshot, uint32_t timeout_ms)
{
    if (snapshot == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (s_snapshot_done == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    atomic_store_explicit(&s_snapshot_request, snapshot, memory_order_release);
    if (xSemaphoreTake(s_snapshot_done, pdMS_TO_TICKS(timeout_ms)) == pdTRUE) {
        return ESP_OK;
    }
    synth_app_snapshot_t *expected = snapshot;
    if (atomic_compare_exchange_strong(&s_snapshot_request, &expected, NULL)) {
        return ESP_ERR_TIMEOUT; /* withdrawn before the app task took it */
    }
    xSemaphoreTake(s_snapshot_done, portMAX_DELAY); /* taken: it is being written */
    return ESP_OK;
}

static void serve_snapshot_request(void)
{
    synth_app_snapshot_t *out = atomic_exchange_explicit(&s_snapshot_request, NULL, memory_order_acq_rel);
    if (out == NULL) {
        return;
    }
    uint8_t focus = g_app.chords.focus_slot;
    *out = (synth_app_snapshot_t){
        .mode = g_app.mode,
        .key = g_app.key,
        .scale = g_app.scale,
        .global_octave = g_app.global_octave_shift,
        .held_mask = g_app.chords.held_mask,
        .focus_slot = focus,
        .focused_chord_valid = focus < SYNTH_CHORD_BUTTON_COUNT &&
                               (g_app.chords.held_mask & (1U << focus)) != 0 &&
                               g_app.chords.held_chord_valid[focus],
        .modifier = g_app.modifier,
        .joystick_direction = g_app.joystick_direction,
        .joystick_mode = g_app.joystick_mode,
        .selected_setting = synth_effects_selected(&g_app.fx),
        .voice_leading = g_app.voice_leading_enabled,
        .bass_mode = g_app.bass_mode,
        .sound = synth_sound_selection_current(&g_app.sound),
        .bpm = app_current_bpm(),
        .stack_free_bytes = (uint32_t)uxTaskGetStackHighWaterMark(NULL),
    };
    memcpy(out->button_octave, g_app.button_octave_shift, sizeof(out->button_octave));
    strlcpy(out->chord_name, g_app.chord_name, sizeof(out->chord_name));
    strlcpy(out->status, g_app.status, sizeof(out->status));
    if (out->focused_chord_valid) {
        out->focused_chord = g_app.chords.held_chords[focus];
    }
    synth_beat_transport_config(&g_app.drums.loop, &out->beat);
    xSemaphoreGive(s_snapshot_done);
}

static play_ui_screen_t active_screen(void)
{
    if (controls_switch_is_pressed(CONTROL_KEY_MENU)) {
        return PLAY_UI_SCREEN_KEY;
    }
    if (controls_switch_is_pressed(CONTROL_SOUND_MENU)) {
        return PLAY_UI_SCREEN_SOUND;
    }
    if (controls_switch_is_pressed(CONTROL_MODE_MENU)) {
        return PLAY_UI_SCREEN_MODE;
    }
    if (synth_looper_nav_visible(&g_app.looper)) {
        return PLAY_UI_SCREEN_LOOPER;
    }
    if (g_app.mode == SYNTH_PLAY_MODE_MIXER) {
        return PLAY_UI_SCREEN_LOOPER;
    }
    return PLAY_UI_SCREEN_HOME;
}

void app_set_status(const char *status)
{
    if (status != NULL) {
        strlcpy(g_app.status, status, sizeof(g_app.status));
    }
}

void app_update_ui(void)
{
    synth_app_ui_render(active_screen());
}

/* The looper's audio-frame clock; a recorded loop anchors the beat grid. */
synth_audio_clock_t app_audio_clock(void)
{
    synth_looper_clock_t looper = {0};
    synth_looper_get_clock(&looper);
    return (synth_audio_clock_t){
        .sample_rate = looper.sample_rate_hz,
        .frame = looper.frame,
        .has_loop_anchor = looper.has_loop,
        .loop_anchor_frame = looper.loop_anchor_frame,
    };
}

/* The beat plays live on the drum bus and is not recorded; tell the looper
 * where its grid is so recordings start on its bars and stay in time. */
static bool beat_config_equal(const synth_beat_config_t *a, const synth_beat_config_t *b)
{
    return a->running == b->running && a->kit == b->kit && a->style == b->style &&
           a->variation == b->variation && a->origin_frame == b->origin_frame && a->bpm == b->bpm &&
           a->restart_id == b->restart_id;
}

void app_publish_beat_grid(void)
{
    /* The audio task plays the hits sample-accurately from this description. */
    synth_beat_config_t beat;
    synth_beat_transport_config(&g_app.drums.loop, &beat);
    if (!beat_config_equal(&beat, &g_app.beat_published)) {
        synth_beat_publish(&beat);
        g_app.beat_published = beat;
    }

    bool running = synth_drum_modes_loop_active(&g_app.drums);
    uint64_t origin = g_app.drums.loop.origin_frame;
    uint16_t bpm = app_current_bpm();
    if (running == g_app.beat_grid_sent &&
        (!running || (origin == g_app.beat_grid_origin && bpm == g_app.beat_grid_bpm))) {
        return;
    }
    if (synth_looper_set_beat_grid(running, origin, bpm) == ESP_OK) {
        g_app.beat_grid_sent = running;
        g_app.beat_grid_origin = origin;
        g_app.beat_grid_bpm = bpm;
    }
}

static void app_task(void *arg)
{
    (void)arg;

    ESP_LOGI(TAG, "chord synth app started key=%s", synth_key_name(g_app.key));

    while (true) {
        control_event_t event = {0};
        while (controls_pop_event(&event)) {
            app_handle_menu_event(&event);
            app_handle_chord_event(&event);
        }

        app_update_joystick();
        app_update_pending_sound();
        synth_app_playback_update_strum(&g_app);
        synth_app_playback_update_arp(&g_app);
        synth_app_playback_update_repeat(&g_app);
        app_update_mic_sample();
        synth_audio_clock_t clock = app_audio_clock();
        app_play_drum_hits(synth_drum_modes_update(&g_app.drums, app_current_bpm(), app_now_ms(), &clock));
        app_publish_beat_grid();
        app_update_lfo();
        app_update_tremolo();
        app_update_wheel();
        app_update_looper_periodic_ui();
        serve_snapshot_request();
        vTaskDelay(APP_UPDATE_TICKS);
    }
}

esp_err_t synth_app_start(void)
{
    if (g_app.task != NULL) {
        return ESP_OK;
    }

    ESP_RETURN_ON_ERROR(synth_amy_init(board_i2s_tx(), board_i2s_rx()), TAG, "AMY synth init failed");
    ESP_RETURN_ON_ERROR(synth_amy_set_volume((float)g_app.wheel.volume_percent / 100.0f), TAG, "volume setup failed");
    ESP_RETURN_ON_ERROR(app_apply_mic_gain(MIC_GAIN_UNITY_PERCENT), TAG, "mic gain setup failed");
    synth_mic_sample_snapshot(&g_app.mic_sample);
    ESP_RETURN_ON_ERROR(synth_amy_set_sound(synth_sound_selection_current(&g_app.sound)),
                        TAG,
                        "AMY sound setup failed");
    app_apply_current_glide();
    ESP_RETURN_ON_ERROR(play_ui_start(), TAG, "play UI start failed");
    app_update_ui();

    s_snapshot_done = xSemaphoreCreateBinary();
    if (s_snapshot_done == NULL) {
        return ESP_ERR_NO_MEM;
    }

    BaseType_t task_created = xTaskCreatePinnedToCore(
        app_task,
        "synth_app",
        APP_TASK_STACK_SIZE,
        NULL,
        APP_TASK_PRIORITY,
        &g_app.task,
        APP_TASK_CORE
    );

    return task_created == pdPASS ? ESP_OK : ESP_FAIL;
}
