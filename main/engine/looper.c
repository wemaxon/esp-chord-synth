#include "engine/looper.h"

#include <stdatomic.h>
#include <string.h>

#include "domain/handoff.h"
#include "engine/internal.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

static const char *TAG = "SYNTH_LOOPER";

/* Written only by the audio task after init. */
static synth_looper_core_t s_core;
static _Atomic uint32_t s_audio_block;
#define COMMAND_CAPACITY 32U

typedef struct {
    synth_looper_command_t command;
    uint32_t submitted_block; /* for the command latency statistic */
} queued_command_t;

_Static_assert(sizeof(queued_command_t) == 24, "queued looper command grew");
_Static_assert((COMMAND_CAPACITY & (COMMAND_CAPACITY - 1U)) == 0, "command capacity must be a power of two");

/* Application task -> audio task commands; audio task -> any task views. */
static queued_command_t s_command_storage[COMMAND_CAPACITY];
static synth_handoff_queue_t s_commands;
static synth_looper_view_t s_view_storage[SYNTH_HANDOFF_SLOTS];
static synth_handoff_store_t s_views;
static _Atomic uint32_t s_max_command_latency_blocks;
static _Atomic uint32_t s_max_process_us;
static _Atomic uint32_t s_process_over_budget;

static void publish_view(void)
{
    synth_looper_view_t view;
    synth_looper_core_view(&s_core, &view);
    view.audio_block = atomic_load_explicit(&s_audio_block, memory_order_relaxed);
    synth_handoff_store_publish(&s_views, &view);
}

esp_err_t synth_looper_init(uint32_t sample_rate_hz)
{
    uint32_t capacity_frames = sample_rate_hz * SYNTH_LOOPER_MAX_SECONDS;
    size_t buffer_bytes = (size_t)capacity_frames * sizeof(int16_t);
    int16_t *buffers[SYNTH_LOOPER_TRACK_COUNT];
    for (uint8_t track = 0; track < SYNTH_LOOPER_TRACK_COUNT; ++track) {
        buffers[track] = heap_caps_calloc(1, buffer_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        ESP_RETURN_ON_FALSE(buffers[track] != NULL, ESP_ERR_NO_MEM, TAG, "track buffer allocation failed");
    }

    synth_looper_core_init(&s_core, sample_rate_hz, buffers, capacity_frames);
    synth_handoff_queue_init(&s_commands, s_command_storage, sizeof(queued_command_t), COMMAND_CAPACITY);
    synth_looper_view_t view;
    synth_looper_core_view(&s_core, &view);
    synth_handoff_store_init(&s_views, s_view_storage, sizeof(view), &view);

    ESP_LOGI(TAG, "looper ready tracks=%u max_seconds=%u sample_rate=%lu bytes_per_track=%lu",
             (unsigned)SYNTH_LOOPER_TRACK_COUNT,
             (unsigned)SYNTH_LOOPER_MAX_SECONDS,
             (unsigned long)sample_rate_hz,
             (unsigned long)buffer_bytes);
    return ESP_OK;
}

void synth_looper_process_audio(int16_t *block, const int16_t *record_block, uint32_t frames, uint8_t channels)
{
    uint32_t audio_block = atomic_load_explicit(&s_audio_block, memory_order_relaxed);
    queued_command_t entry;
    while (synth_handoff_queue_pop(&s_commands, &entry)) {
        synth_handoff_stat_max(&s_max_command_latency_blocks, audio_block - entry.submitted_block);
        synth_looper_core_apply(&s_core, &entry.command);
    }
    synth_looper_core_process(&s_core, block, record_block, frames, channels);
    atomic_fetch_add_explicit(&s_audio_block, 1, memory_order_release);
    publish_view();
}

uint64_t synth_looper_next_block_frame(void)
{
    return s_core.global_frame;
}

void synth_looper_record_process_time(uint32_t process_us, uint32_t audio_block_budget_us)
{
    synth_handoff_stat_max(&s_max_process_us, process_us);
    if (process_us > audio_block_budget_us) {
        atomic_fetch_add_explicit(&s_process_over_budget, 1, memory_order_relaxed);
    }
}

static esp_err_t enqueue(synth_looper_command_t command)
{
    queued_command_t entry = {
        .command = command,
        .submitted_block = atomic_load_explicit(&s_audio_block, memory_order_acquire),
    };
    return synth_handoff_queue_push(&s_commands, &entry) ? ESP_OK : ESP_ERR_NO_MEM;
}

static esp_err_t enqueue_with_bpm(synth_looper_command_type_t type, uint16_t bpm)
{
    if (bpm == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    return enqueue((synth_looper_command_t){.type = type, .bpm = bpm});
}

static esp_err_t enqueue_for_track(synth_looper_command_type_t type, uint8_t track, int16_t value)
{
    if (track >= SYNTH_LOOPER_TRACK_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }
    return enqueue((synth_looper_command_t){.type = type, .track = track, .value = value});
}

esp_err_t synth_looper_click(uint16_t bpm)
{
    return enqueue_with_bpm(SYNTH_LOOPER_COMMAND_CLICK, bpm);
}

esp_err_t synth_looper_set_beat_grid(bool running, uint64_t anchor_frame, uint16_t bpm)
{
    if (bpm == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    return enqueue((synth_looper_command_t){
        .type = SYNTH_LOOPER_COMMAND_SET_BEAT_GRID,
        .value = running ? 1 : 0,
        .bpm = bpm,
        .frame = anchor_frame,
    });
}

esp_err_t synth_looper_select_track(int8_t steps)
{
    return enqueue((synth_looper_command_t){.type = SYNTH_LOOPER_COMMAND_SELECT_TRACK, .value = steps});
}

esp_err_t synth_looper_set_track_volume(uint8_t track, uint8_t percent)
{
    return enqueue_for_track(SYNTH_LOOPER_COMMAND_SET_TRACK_VOLUME, track, percent > 100 ? 100 : percent);
}

esp_err_t synth_looper_toggle_track_mute(uint8_t track)
{
    return enqueue_for_track(SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_MUTE, track, 0);
}

esp_err_t synth_looper_toggle_track_solo(uint8_t track)
{
    return enqueue_for_track(SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_SOLO, track, 0);
}

esp_err_t synth_looper_toggle_metronome(uint16_t bpm)
{
    return enqueue_with_bpm(SYNTH_LOOPER_COMMAND_TOGGLE_METRONOME, bpm);
}

esp_err_t synth_looper_toggle_record_metronome(uint16_t bpm)
{
    return enqueue_with_bpm(SYNTH_LOOPER_COMMAND_TOGGLE_RECORD_METRONOME, bpm);
}

esp_err_t synth_looper_set_metronome_bpm(uint16_t bpm)
{
    return enqueue_with_bpm(SYNTH_LOOPER_COMMAND_SET_METRONOME_BPM, bpm);
}

esp_err_t synth_looper_adjust_bars(int8_t steps)
{
    return enqueue((synth_looper_command_t){.type = SYNTH_LOOPER_COMMAND_ADJUST_BARS, .value = steps});
}

esp_err_t synth_looper_toggle_pause(void)
{
    return enqueue((synth_looper_command_t){.type = SYNTH_LOOPER_COMMAND_TOGGLE_PAUSE});
}

esp_err_t synth_looper_clear_all(void)
{
    return enqueue((synth_looper_command_t){.type = SYNTH_LOOPER_COMMAND_CLEAR_ALL});
}

static void read_view(synth_looper_view_t *view)
{
    synth_handoff_store_read(&s_views, view);
}

bool synth_looper_current_track_is_waiting(void)
{
    synth_looper_view_t view;
    read_view(&view);
    return view.track_state[view.current_track] == SYNTH_LOOPER_TRACK_WAITING;
}

bool synth_looper_take_in_progress(void)
{
    synth_looper_view_t view;
    read_view(&view);
    if (view.current_track_armed) {
        return true;
    }
    for (uint8_t track = 0; track < SYNTH_LOOPER_TRACK_COUNT; ++track) {
        if (view.track_state[track] == SYNTH_LOOPER_TRACK_RECORDING) {
            return true;
        }
    }
    return false;
}

void synth_looper_get_snapshot(synth_looper_snapshot_t *snapshot)
{
    synth_looper_view_t view;
    read_view(&view);
    synth_looper_view_to_snapshot(s_core.sample_rate_hz, &view, snapshot);
}

void synth_looper_get_clock(synth_audio_clock_t *clock)
{
    synth_looper_view_t view;
    read_view(&view);
    *clock = (synth_audio_clock_t){
        .sample_rate = s_core.sample_rate_hz,
        .frame = view.global_frame,
        .has_loop_anchor = view.master_length_frames > 0,
        .loop_anchor_frame = view.master_anchor_frame,
        .loop_length_frames = view.master_length_frames,
    };
}

void synth_looper_get_diagnostics(synth_looper_diagnostics_t *diagnostics)
{
    *diagnostics = (synth_looper_diagnostics_t){
        .command_queue_high_water = atomic_load_explicit(&s_commands.high_water, memory_order_relaxed),
        .command_rejected = atomic_load_explicit(&s_commands.rejected, memory_order_relaxed),
        .command_depth = synth_handoff_queue_depth(&s_commands),
        .max_command_latency_blocks = atomic_load_explicit(&s_max_command_latency_blocks, memory_order_relaxed),
        .snapshot_reader_retries = atomic_load_explicit(&s_views.reader_retries, memory_order_relaxed),
        .snapshot_publish_skipped = atomic_load_explicit(&s_views.publish_skipped, memory_order_relaxed),
        .max_process_us = atomic_load_explicit(&s_max_process_us, memory_order_relaxed),
        .process_over_budget = atomic_load_explicit(&s_process_over_budget, memory_order_relaxed),
    };
}
