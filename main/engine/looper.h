#ifndef ENGINE_LOOPER_H
#define ENGINE_LOOPER_H

#include <stdbool.h>
#include <stdint.h>

#include "domain/looper.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The looper service around the domain core: the audio task owns the core
 * and its PSRAM track buffers; the application sends commands through a
 * lock-free queue (applied at the next block) and reads coherent snapshots.
 * Control calls are single-producer (application task). A full queue rejects
 * the command with ESP_ERR_NO_MEM.
 */

typedef struct {
    uint32_t command_queue_high_water;
    uint32_t command_rejected;
    uint32_t command_depth;
    uint32_t max_command_latency_blocks;
    uint32_t snapshot_reader_retries;
    uint32_t snapshot_publish_skipped;
    uint32_t max_process_us;
    uint32_t process_over_budget;
} synth_looper_diagnostics_t;

/* The audio-frame clock shared by loops and the live beat. frame is at most
 * one audio block old. loop_anchor_frame is position 0 of the first loop. */
typedef struct {
    uint32_t sample_rate_hz;
    uint64_t frame;
    bool has_loop;
    uint64_t loop_anchor_frame;
    uint32_t loop_length_frames;
} synth_looper_clock_t;

esp_err_t synth_looper_init(uint32_t sample_rate_hz);
/* Audio task: applies queued commands, then mixes and records one block. */
void synth_looper_process_audio(int16_t *block, const int16_t *record_block, uint32_t frames, uint8_t channels);
/* Audio task: the frame index of the next block to be processed. */
uint64_t synth_looper_next_block_frame(void);
void synth_looper_record_process_time(uint32_t process_us, uint32_t audio_block_budget_us);

esp_err_t synth_looper_click(uint16_t bpm);
/* A running beat's grid: anchor_frame is the audio frame of its step 0.
 * Recordings armed while it runs start on its bar (bar mode) or beat (free
 * length), so loops and the live beat share one grid. */
esp_err_t synth_looper_set_beat_grid(bool running, uint64_t anchor_frame, uint16_t bpm);
esp_err_t synth_looper_select_track(int8_t steps);
esp_err_t synth_looper_set_track_volume(uint8_t track, uint8_t percent);
esp_err_t synth_looper_toggle_track_mute(uint8_t track);
esp_err_t synth_looper_toggle_track_solo(uint8_t track);
esp_err_t synth_looper_toggle_metronome(uint16_t bpm);
esp_err_t synth_looper_toggle_record_metronome(uint16_t bpm);
esp_err_t synth_looper_set_metronome_bpm(uint16_t bpm);
esp_err_t synth_looper_adjust_bars(int8_t steps);
esp_err_t synth_looper_toggle_pause(void);
esp_err_t synth_looper_clear_all(void);

bool synth_looper_current_track_is_waiting(void);
/* True during a count-in, a sync wait or a recording: the player's hands are
 * on the chords, so the joystick must not navigate the looper. */
bool synth_looper_take_in_progress(void);
void synth_looper_get_snapshot(synth_looper_snapshot_t *snapshot);
void synth_looper_get_clock(synth_looper_clock_t *clock);
void synth_looper_get_diagnostics(synth_looper_diagnostics_t *diagnostics);

#ifdef __cplusplus
}
#endif

#endif
