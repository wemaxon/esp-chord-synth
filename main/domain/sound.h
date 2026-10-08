#ifndef DOMAIN_SOUND_H
#define DOMAIN_SOUND_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The sound catalogue and the selection being browsed: browsing applies a
 * sound after a short pause unless playback needs it at once. */

typedef enum {
    SYNTH_SOUND_SAW = 0,
    SYNTH_SOUND_SINE,
    SYNTH_SOUND_TRIANGLE,
    SYNTH_SOUND_SQUARE,
    SYNTH_SOUND_FM_EPIANO,
    SYNTH_SOUND_FM_BELL,
    SYNTH_SOUND_FM_HX7,
    SYNTH_SOUND_STRINGS,
    SYNTH_SOUND_FLUTE,
    SYNTH_SOUND_BRASS,
    SYNTH_SOUND_CLARINET,
    SYNTH_SOUND_WURLI,
    SYNTH_SOUND_VOX_AHH,
    SYNTH_SOUND_VIBRAPHONE,
    SYNTH_SOUND_ACOUSTIC,
    SYNTH_SOUND_HARP,
    SYNTH_SOUND_HUMMING,
    SYNTH_SOUND_ROBBO,
    SYNTH_SOUND_SHUTTER,
    SYNTH_SOUND_JUNO_POLY,
    SYNTH_SOUND_OCEAN_PAD,
    SYNTH_SOUND_SAWSQUARE,
    SYNTH_SOUND_MIC_SAMPLE,
    SYNTH_SOUND_USER_SAMPLE,
    SYNTH_SOUND_COUNT,
} synth_sound_t;

typedef enum {
    SYNTH_ENGINE_ANALOG = 0,
    SYNTH_ENGINE_JUNO,
    SYNTH_ENGINE_DX7,
    SYNTH_ENGINE_PCM,
    SYNTH_ENGINE_SPECIAL,
} synth_engine_t;

const char *synth_sound_name(synth_sound_t sound);
const char *synth_sound_engine_name(synth_sound_t sound);
synth_engine_t synth_sound_engine(synth_sound_t sound);
synth_sound_t synth_sound_step(synth_sound_t sound, int8_t steps);
synth_sound_t synth_sound_quick_select(uint8_t chord_button);

#define SYNTH_SOUND_SELECTION_INITIALIZER(initial_sound) \
    { \
        .current = (initial_sound), \
        .pending = (initial_sound), \
    }

typedef struct {
    synth_sound_t current;
    synth_sound_t pending;
    bool apply_pending;
    uint32_t apply_due_ms;
} synth_sound_selection_t;

synth_sound_t synth_sound_selection_current(const synth_sound_selection_t *sound);
synth_sound_t synth_sound_selection_pending(const synth_sound_selection_t *sound);
bool synth_sound_selection_has_pending(const synth_sound_selection_t *sound);
void synth_sound_selection_apply(synth_sound_selection_t *sound, synth_sound_t selected);
void synth_sound_selection_schedule(synth_sound_selection_t *sound,
                                    synth_sound_t selected,
                                    uint32_t now_ms,
                                    uint32_t delay_ms);
bool synth_sound_selection_due(const synth_sound_selection_t *sound, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif
