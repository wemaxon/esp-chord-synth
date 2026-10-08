#ifndef ENGINE_PROGRAMS_H
#define ENGINE_PROGRAMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "domain/chords.h"
#include "domain/sound.h"

#ifdef __cplusplus
extern "C" {
#endif

/* How each sound plays on AMY (raw oscillator, patch synth or PCM sample)
 * and how a chord maps onto the six musical voices. */

#define AMY_MUSICAL_VOICE_COUNT 6
#define AMY_STEREO_PAIR_OFFSET AMY_MUSICAL_VOICE_COUNT
#define AMY_PATCH_MAIN_SYNTH 0
#define AMY_PATCH_PAIR_SYNTH 1
/* Each patch sound runs twice: the main synth and its detuned stereo pair. */
#define AMY_PATCH_SYNTH_COUNT 2U
#define AMY_JUNO_OSCS_PER_VOICE 5
#define AMY_DX7_OSCS_PER_VOICE 8
#define AMY_PCM_OSCS_PER_VOICE 1

typedef enum {
    AMY_SOUND_BACKEND_RAW = 0,
    AMY_SOUND_BACKEND_PATCH,
    AMY_SOUND_BACKEND_PCM,
} amy_sound_backend_t;

typedef struct {
    uint8_t wave;
    float amp;
    float duty;
    float filter_cutoff_hz;
    float resonance;
    uint32_t attack_ms;
    uint32_t decay_ms;
    float sustain_level;
    uint32_t release_ms;
} amy_raw_profile_t;

typedef struct {
    amy_sound_backend_t backend;
    uint16_t patch_number;
    uint8_t patch_voices;
    uint8_t oscs_per_voice;
    int16_t pcm_preset;
    bool pcm_loop;
    float velocity;
    const char *patch_label;
    amy_raw_profile_t raw;
} amy_sound_runtime_t;

const amy_sound_runtime_t *amy_runtime_for_sound(synth_sound_t sound);
const char *amy_runtime_backend_name(amy_sound_backend_t backend);
uint8_t amy_runtime_voice_limit(const amy_sound_runtime_t *runtime, uint8_t requested_voice_limit);
bool amy_runtime_supports_stereo_pairs(const amy_sound_runtime_t *runtime, bool stereo_enabled);

typedef struct {
    bool enabled;
    uint8_t note;
} amy_voice_assignment_t;

float amy_voice_map_role_amp(uint8_t role);
float amy_voice_map_main_pan(uint8_t role);
const char *amy_voice_map_role_name(uint8_t role);
const uint8_t *amy_voice_map_role_priority(amy_sound_backend_t backend);
void amy_voice_map_build_assignment(const synth_chord_t *chord,
                                    amy_voice_assignment_t assignments[AMY_MUSICAL_VOICE_COUNT]);

#ifdef __cplusplus
}
#endif

#endif
