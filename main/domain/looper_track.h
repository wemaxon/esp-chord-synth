#ifndef DOMAIN_LOOPER_TRACK_H
#define DOMAIN_LOOPER_TRACK_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* One looper track (mono int16 buffer, recording grid, playback position)
 * and the fixed-point mixing helpers. */

#define SYNTH_LOOPER_TRACK_COUNT 6

typedef enum {
    SYNTH_LOOPER_TRACK_EMPTY = 0,
    SYNTH_LOOPER_TRACK_WAITING,
    SYNTH_LOOPER_TRACK_RECORDING,
    SYNTH_LOOPER_TRACK_LOOPING,
    SYNTH_LOOPER_TRACK_OFF,
    SYNTH_LOOPER_TRACK_STATE_COUNT,
} synth_looper_track_state_t;

typedef struct {
    int16_t *samples;
    synth_looper_track_state_t state;
    bool record_armed;
    bool sync_to_master;
    uint32_t length_frames;
    uint32_t play_position;
    uint32_t record_position;
    uint64_t record_start_frame;
    uint32_t target_record_frames;
    uint32_t count_in_beat_frames;
    uint8_t volume_percent;
} synth_looper_track_t;

void synth_looper_track_reset(synth_looper_track_t *track, uint8_t default_volume_percent);
void synth_looper_track_start_recording(synth_looper_track_t *track, uint32_t target_frames);
/* Advances the recording grid by one frame (audio goes through the take).
 * Returns true when the target length or the capacity is reached. */
bool synth_looper_track_advance_recording(synth_looper_track_t *track, uint32_t capacity_frames);
void synth_looper_track_finish_recording(synth_looper_track_t *track, uint32_t length_frames);
bool synth_looper_track_mix_playback(synth_looper_track_t *track,
                                     bool audible,
                                     int32_t *mixed_sample);

int16_t synth_looper_dsp_encode_sample(int32_t sample);
int32_t synth_looper_dsp_apply_gain_q8(int32_t sample, uint16_t gain_q8);
int32_t synth_looper_dsp_apply_percent_gain(int32_t sample, uint8_t percent);
uint16_t synth_looper_dsp_bus_gain_q8(uint8_t active_tracks);

#ifdef __cplusplus
}
#endif

#endif
