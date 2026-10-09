#ifndef DOMAIN_LOOPER_H
#define DOMAIN_LOOPER_H

#include <stdbool.h>
#include <stdint.h>

#include "domain/looper_take.h"
#include "domain/looper_track.h"
#include "domain/metronome.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The looper core: six mono tracks on one audio-frame clock. Track 1 sets
 * the loop length (bars or free), later tracks record exactly one loop.
 * Commands change state between blocks; process() mixes playback and the
 * metronomes into each block and feeds the take that records the synth bus.
 * Pure and allocation-free; the engine owns the instance, the buffers and
 * the threads around it.
 */

#define SYNTH_LOOPER_TRACKS_PER_PAGE 2
#define SYNTH_LOOPER_MAX_BARS 8
/* Track 1 length in bars at power-up; 0 would be free length. */
#define SYNTH_LOOPER_DEFAULT_BARS 4
#define SYNTH_LOOPER_MAX_SECONDS 20
#define SYNTH_LOOPER_MESSAGE_CHARS 21 /* one OLED text row */

typedef enum {
    SYNTH_LOOPER_COMMAND_CLICK = 0,
    SYNTH_LOOPER_COMMAND_SELECT_TRACK,
    SYNTH_LOOPER_COMMAND_SET_TRACK_VOLUME,
    SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_MUTE,
    SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_SOLO,
    SYNTH_LOOPER_COMMAND_TOGGLE_METRONOME,
    SYNTH_LOOPER_COMMAND_TOGGLE_RECORD_METRONOME,
    SYNTH_LOOPER_COMMAND_SET_METRONOME_BPM,
    SYNTH_LOOPER_COMMAND_ADJUST_BARS,
    SYNTH_LOOPER_COMMAND_TOGGLE_PAUSE,
    SYNTH_LOOPER_COMMAND_CLEAR_ALL,
    SYNTH_LOOPER_COMMAND_SET_BEAT_GRID,
} synth_looper_command_type_t;

/* Packed to 16 bytes so a queued command (plus its submit block) stays at 24. */
typedef struct {
    uint64_t frame;
    int16_t value;
    uint16_t bpm;
    uint8_t type; /* synth_looper_command_type_t */
    uint8_t track;
} synth_looper_command_t;

typedef enum {
    SYNTH_LOOPER_MESSAGE_EMPTY = 0,
    SYNTH_LOOPER_MESSAGE_CLEARED,
    SYNTH_LOOPER_MESSAGE_WAITING,
    SYNTH_LOOPER_MESSAGE_SYNC_WAIT,
    SYNTH_LOOPER_MESSAGE_COUNT_IN,
    SYNTH_LOOPER_MESSAGE_RECORDING,
    SYNTH_LOOPER_MESSAGE_PLAYING,
    SYNTH_LOOPER_MESSAGE_TOO_SHORT,
    SYNTH_LOOPER_MESSAGE_OFF,
    SYNTH_LOOPER_MESSAGE_TRACK,
    SYNTH_LOOPER_MESSAGE_TRACK_VOLUME,
    SYNTH_LOOPER_MESSAGE_TRACK_MUTE,
    SYNTH_LOOPER_MESSAGE_TRACK_ON,
    SYNTH_LOOPER_MESSAGE_TRACK_SOLO_ON,
    SYNTH_LOOPER_MESSAGE_TRACK_SOLO_OFF,
    SYNTH_LOOPER_MESSAGE_METRONOME_ON,
    SYNTH_LOOPER_MESSAGE_METRONOME_OFF,
    SYNTH_LOOPER_MESSAGE_RECORD_METRONOME_ON,
    SYNTH_LOOPER_MESSAGE_RECORD_METRONOME_OFF,
    SYNTH_LOOPER_MESSAGE_FREE_LENGTH,
    SYNTH_LOOPER_MESSAGE_BARS,
    SYNTH_LOOPER_MESSAGE_PAUSED,
    SYNTH_LOOPER_MESSAGE_RESUMED,
    SYNTH_LOOPER_MESSAGE_NO_LOOP,
    SYNTH_LOOPER_MESSAGE_ENDS_AT_LOOP,
} synth_looper_message_code_t;

/* Coherent state published after every block (frames). */
typedef struct {
    synth_looper_track_state_t track_state[SYNTH_LOOPER_TRACK_COUNT];
    uint32_t track_length_frames[SYNTH_LOOPER_TRACK_COUNT];
    uint32_t track_position_frames[SYNTH_LOOPER_TRACK_COUNT];
    uint8_t track_volume_percent[SYNTH_LOOPER_TRACK_COUNT];
    uint8_t mute_mask;
    uint8_t solo_mask;
    uint64_t global_frame;
    uint32_t master_length_frames;
    /* Audio frame of loop position 0 of the first loop; valid with a master. */
    uint64_t master_anchor_frame;
    uint32_t target_record_frames;
    uint64_t record_start_frame;
    uint32_t count_in_beat_frames;
    uint32_t audio_block;
    uint8_t current_track;
    uint8_t bar_count;
    synth_looper_message_code_t message_code;
    uint8_t message_arg0;
    uint8_t message_arg1;
    bool paused;
    bool metronome_enabled;
    bool record_metronome_enabled;
    bool record_metronome_active;
    bool current_track_armed;
    bool waiting_for_sync;
} synth_looper_view_t;

/* The view in milliseconds and words, for the UI. */
typedef struct {
    synth_looper_track_state_t track_state[SYNTH_LOOPER_TRACK_COUNT];
    uint32_t track_ms[SYNTH_LOOPER_TRACK_COUNT];
    uint32_t track_position_ms[SYNTH_LOOPER_TRACK_COUNT];
    uint8_t track_volume_percent[SYNTH_LOOPER_TRACK_COUNT];
    bool track_muted[SYNTH_LOOPER_TRACK_COUNT];
    bool track_soloed[SYNTH_LOOPER_TRACK_COUNT];
    uint8_t current_track;
    uint8_t page;
    uint8_t bar_count;
    bool paused;
    bool metronome_enabled;
    bool record_metronome_enabled;
    bool record_metronome_active;
    bool solo_active;
    uint32_t master_ms;
    uint32_t progress_ms;
    uint32_t progress_total_ms;
    uint32_t wait_ms;
    uint32_t max_seconds;
    bool current_track_armed;
    bool waiting_for_sync;
    char message[SYNTH_LOOPER_MESSAGE_CHARS + 1];
} synth_looper_snapshot_t;

typedef struct {
    synth_looper_track_t tracks[SYNTH_LOOPER_TRACK_COUNT];
    uint32_t sample_rate_hz;
    uint32_t capacity_frames;
    uint64_t global_frame;
    uint32_t master_length_frames;
    uint64_t master_anchor_frame;
    uint8_t current_track;
    uint8_t bar_count;
    /* At most one take records at a time; it may outlive the track's
     * RECORDING state by the latency, finishing the loop body after
     * playback has begun. */
    synth_looper_take_t take;
    uint8_t take_track;
    uint64_t take_anchor_frame;
    /* Grid of the live drum beat, which plays on its own bus. */
    bool beat_grid_valid;
    uint64_t beat_anchor_frame;
    bool paused;
    uint16_t bpm;
    synth_metronome_t global_metronome;
    synth_metronome_t record_metronome;
    bool record_metronome_enabled;
    uint8_t mute_mask;
    uint8_t solo_mask;
    synth_looper_message_code_t message_code;
    uint8_t message_arg0;
    uint8_t message_arg1;
} synth_looper_core_t;

/* buffers: one capacity_frames mono buffer per track, owned by the caller. */
void synth_looper_core_init(synth_looper_core_t *core,
                            uint32_t sample_rate_hz,
                            int16_t *buffers[SYNTH_LOOPER_TRACK_COUNT],
                            uint32_t capacity_frames);
void synth_looper_core_apply(synth_looper_core_t *core, const synth_looper_command_t *command);
/* Mixes loop playback and clicks into block (interleaved) and records from
 * record_block (the synth bus, same layout). Advances the frame clock. */
void synth_looper_core_process(synth_looper_core_t *core,
                               int16_t *block,
                               const int16_t *record_block,
                               uint32_t frames,
                               uint8_t channels);
void synth_looper_core_view(const synth_looper_core_t *core, synth_looper_view_t *view);

void synth_looper_view_to_snapshot(uint32_t sample_rate_hz,
                                   const synth_looper_view_t *view,
                                   synth_looper_snapshot_t *snapshot);
const char *synth_looper_track_state_short_name(synth_looper_track_state_t state);

#ifdef __cplusplus
}
#endif

#endif
