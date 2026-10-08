#ifndef DOMAIN_DRUM_MODES_H
#define DOMAIN_DRUM_MODES_H

#include <stdbool.h>
#include <stdint.h>

#include "domain/beat.h"
#include "domain/drums.h"
#include "domain/input.h"
#include "domain/play.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Drum Mode (pads), Drum Loops (built-in beats) and Auto-Drum (pads that
 * repeat at a joystick-chosen rate). Results name the voices to play. */

#define SYNTH_DRUM_MODES_INITIALIZER \
    { \
        .loop = SYNTH_BEAT_TRANSPORT_INITIALIZER, \
    }

/* Audio-frame clock from the looper snapshot. With a recorded loop, its
 * position-0 frame anchors the beat so both stay on one grid. */
typedef struct {
    uint32_t sample_rate;
    uint64_t frame;
    bool has_loop_anchor;
    uint64_t loop_anchor_frame;
} synth_audio_clock_t;

typedef struct {
    bool handled;
    bool ui_dirty;
    uint8_t hits; /* voices (bit per synth_drum_voice_t) to play now, accented */
    const char *status;
    const char *label;
} synth_drum_result_t;

typedef struct {
    synth_beat_transport_t loop;
    uint8_t auto_mask;
    synth_rhythm_rate_t auto_rate[SYNTH_DRUM_VOICE_COUNT];
    uint32_t auto_step_index[SYNTH_DRUM_VOICE_COUNT];
    uint32_t auto_next_ms[SYNTH_DRUM_VOICE_COUNT];
} synth_drum_modes_t;

bool synth_drum_modes_use_buttons(synth_play_mode_t mode);
synth_drum_result_t synth_drum_modes_set_kit(synth_drum_modes_t *drums,
                                             uint8_t button);
synth_drum_result_t synth_drum_modes_press(synth_drum_modes_t *drums,
                                           synth_play_mode_t mode,
                                           uint8_t button,
                                           control_joystick_direction_t direction,
                                           uint16_t bpm,
                                           uint32_t now_ms,
                                           const synth_audio_clock_t *clock);
synth_drum_result_t synth_drum_modes_release(synth_drum_modes_t *drums,
                                             synth_play_mode_t mode,
                                             uint8_t button);
synth_drum_result_t synth_drum_modes_joystick(synth_drum_modes_t *drums,
                                              synth_play_mode_t mode,
                                              uint8_t held_mask,
                                              control_joystick_direction_t direction,
                                              uint32_t now_ms);
/* Follows tempo changes; returns the auto-drum voices due now. */
uint8_t synth_drum_modes_update(synth_drum_modes_t *drums,
                                uint16_t bpm,
                                uint32_t now_ms,
                                const synth_audio_clock_t *clock);
void synth_drum_modes_stop_auto(synth_drum_modes_t *drums);
void synth_drum_modes_stop_loop(synth_drum_modes_t *drums);
bool synth_drum_modes_loop_active(const synth_drum_modes_t *drums);
const char *synth_drum_modes_auto_rate_name(const synth_drum_modes_t *drums);

#ifdef __cplusplus
}
#endif

#endif
