#ifndef DOMAIN_MIXER_H
#define DOMAIN_MIXER_H

#include <stdbool.h>
#include <stdint.h>

#include "domain/looper_track.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SYNTH_MIXER_NO_TRACK UINT8_MAX
#define SYNTH_MIXER_INITIALIZER {0}

typedef enum {
    SYNTH_MIXER_ACTION_NONE = 0,
    SYNTH_MIXER_ACTION_TOGGLE_METRONOME,
    SYNTH_MIXER_ACTION_TOGGLE_MUTE,
    SYNTH_MIXER_ACTION_TOGGLE_SOLO,
    SYNTH_MIXER_ACTION_TOGGLE_PAUSE,
} synth_mixer_action_t;

typedef struct {
    uint8_t held_mask;
    /* Tracks that got a wheel or solo action while held: no mute on release. */
    uint8_t action_mask;
} synth_mixer_t;

typedef struct {
    bool handled;
    bool ui_dirty;
    synth_mixer_action_t action;
    uint8_t action_track;
    uint8_t focus_track;
    const char *status;
} synth_mixer_result_t;

void synth_mixer_reset(synth_mixer_t *mixer);
uint8_t synth_mixer_first_held_track(const synth_mixer_t *mixer);
void synth_mixer_mark_action(synth_mixer_t *mixer, uint8_t track);
/* Mixer mode: buttons 1-6 select (press) and mute (tap) tracks, 7 toggles
 * the metronome. */
synth_mixer_result_t synth_mixer_button(synth_mixer_t *mixer, uint8_t degree, bool pressed);
synth_mixer_result_t synth_mixer_handle_joystick_click(synth_mixer_t *mixer);

#ifdef __cplusplus
}
#endif

#endif
