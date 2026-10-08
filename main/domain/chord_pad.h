#ifndef DOMAIN_CHORD_PAD_H
#define DOMAIN_CHORD_PAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "domain/chords.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The seven chord buttons: per-button octave, inversion and lock state,
 * held chords and voice-leading anchor, key and octave stepping, and chord
 * construction from a button press. */

/* Buttons are numbered 1..7 (scale degrees), slots 0..6. */
static inline uint8_t synth_chord_slot_from_degree(uint8_t degree)
{
    return degree > 0 ? (uint8_t)(degree - 1) : 0;
}

#define SYNTH_CHORD_PAD_INITIALIZER \
    { \
        .focus_slot = 0, \
    }

typedef struct {
    synth_chord_modifier_t locked_modifier[SYNTH_CHORD_BUTTON_COUNT];
    /* A lock stays in the key it was made in; locked_octave cancels the
     * global-octave carry of later B/C key steps so its pitch stays put. */
    synth_key_t locked_key[SYNTH_CHORD_BUTTON_COUNT];
    int8_t locked_octave[SYNTH_CHORD_BUTTON_COUNT];
    uint32_t pressed_ms[SYNTH_CHORD_BUTTON_COUNT];
    int8_t chord_inversion[SYNTH_CHORD_BUTTON_COUNT];
    uint8_t held_mask;
    uint8_t focus_slot;
    synth_chord_t held_chords[SYNTH_CHORD_BUTTON_COUNT];
    bool held_chord_valid[SYNTH_CHORD_BUTTON_COUNT];
    synth_chord_t voice_anchor;
    bool voice_anchor_valid;
} synth_chord_pad_t;

void synth_chord_pad_remember_voice_anchor(synth_chord_pad_t *state,
                                           const synth_chord_t *chord);
void synth_chord_pad_clear_voice_anchor(synth_chord_pad_t *state);
uint8_t synth_chord_pad_first_valid_slot(const synth_chord_pad_t *state,
                                         const bool valid[SYNTH_CHORD_BUTTON_COUNT]);
uint8_t synth_chord_pad_active_valid_slot(const synth_chord_pad_t *state,
                                          const bool valid[SYNTH_CHORD_BUTTON_COUNT]);
uint8_t synth_chord_pad_focused_slot(synth_chord_pad_t *state);
void synth_chord_pad_clear_held(synth_chord_pad_t *state);
/* Locks modifier in key, or unlocks when the slot already holds that modifier.
 * Returns true when the slot is locked afterwards. */
bool synth_chord_pad_toggle_lock(synth_chord_pad_t *state,
                                 uint8_t slot,
                                 synth_chord_modifier_t modifier,
                                 synth_key_t key);
/* Records when a chord button went down. */
void synth_chord_pad_note_press(synth_chord_pad_t *state, uint8_t slot, uint32_t now_ms);
/* True when slot is held and was pressed at least min_ms before now_ms.
 * Per-button shortcuts require this so a near-simultaneous function press
 * is read as the function+chord combo instead. */
bool synth_chord_pad_held_since(const synth_chord_pad_t *state,
                                uint8_t slot,
                                uint32_t now_ms,
                                uint32_t min_ms);
/* Call after a key step with the global octave it carried (-1, 0 or +1). */
void synth_chord_pad_pin_locks(synth_chord_pad_t *state, int8_t key_octave_carry);

typedef struct {
    synth_key_t key;
    synth_scale_t scale;
    int8_t global_octave_shift;
    const int8_t *button_octave_shift;
    synth_chord_modifier_t modifier;
    uint8_t focus_slot;
    uint8_t held_mask;
    const synth_chord_modifier_t *locked_modifier;
    const synth_key_t *locked_key;     /* optional; NULL makes locks follow the key */
    const int8_t *locked_octave;
    synth_bass_mode_t bass_mode;
    uint8_t slash_bass_slot;
    const int8_t *chord_inversion;
    bool voice_leading_enabled;
    const synth_chord_t *voice_anchor;
    bool voice_anchor_valid;
} synth_chord_build_context_t;

uint8_t synth_chord_pad_first_held_slot_except(uint8_t held_mask, uint8_t excluded_slot);
uint8_t synth_chord_bass_slot(uint8_t chord_slot,
                              uint8_t held_mask,
                              synth_bass_mode_t bass_mode,
                              uint8_t slash_bass_slot);
bool synth_chord_build_for_degree(const synth_chord_build_context_t *context,
                                  uint8_t degree,
                                  synth_chord_t *chord);
void synth_chord_format_notes(const synth_chord_t *chord, char *out, size_t out_size);
void synth_chord_root_note(const synth_chord_t *source, synth_chord_t *note);
bool synth_chord_build_layer(const synth_chord_t held_chords[SYNTH_CHORD_BUTTON_COUNT],
                             const bool held_valid[SYNTH_CHORD_BUTTON_COUNT],
                             uint8_t held_mask,
                             synth_bass_mode_t bass_mode,
                             uint8_t slash_bass_slot,
                             synth_chord_t *layer);

#define SYNTH_GLOBAL_OCTAVE_DEFAULT 0
#define SYNTH_GLOBAL_OCTAVE_MIN -2
#define SYNTH_GLOBAL_OCTAVE_MAX 2
#define SYNTH_BUTTON_OCTAVE_MIN -2
#define SYNTH_BUTTON_OCTAVE_MAX 2

bool synth_key_step_with_octave(synth_key_t current_key,
                                int8_t current_global_octave,
                                int8_t semitones,
                                synth_key_t *next_key,
                                int8_t *next_global_octave);
bool synth_global_octave_step(int8_t current, int8_t octaves, int8_t *next);
bool synth_button_octave_step(int8_t current, int8_t octaves, int8_t *next);

#ifdef __cplusplus
}
#endif

#endif
