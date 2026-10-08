#include "synth/amy_voice_map.h"

#include <stdio.h>
#include <string.h>

static const float VOICE_ROLE_AMPS[AMY_MUSICAL_VOICE_COUNT] = {
    0.90f, 0.64f, 0.64f, 0.34f, 0.52f, 0.28f,
};

static const char *const VOICE_ROLE_NAMES[AMY_MUSICAL_VOICE_COUNT] = {
    "root", "third", "fifth", "bass", "extension", "fill",
};

static const uint8_t ROLE_PRIORITY[AMY_MUSICAL_VOICE_COUNT] = {
    0, 1, 2, 3, 4, 5,
};

static const float VOICE_MAIN_PANS[AMY_MUSICAL_VOICE_COUNT] = {
    0.20f, 0.80f, 0.35f, 0.65f, 0.45f, 0.55f,
};

static uint8_t octave_fill_note(uint8_t note)
{
    return note <= 115 ? (uint8_t)(note + 12U) : note;
}

static uint8_t chord_fill_note(const synth_chord_t *chord, uint8_t note_index)
{
    if (chord == NULL || chord->note_count == 0) {
        return SYNTH_DEFAULT_ROOT_MIDI;
    }

    if (note_index < chord->note_count) {
        return chord->notes[note_index];
    }

    return octave_fill_note(chord->notes[note_index % chord->note_count]);
}

static void assign_voice_note(amy_voice_assignment_t assignments[AMY_MUSICAL_VOICE_COUNT],
                              uint8_t role,
                              uint8_t note)
{
    if (role >= AMY_MUSICAL_VOICE_COUNT) {
        return;
    }

    assignments[role].enabled = true;
    assignments[role].note = note;
}

float amy_voice_map_role_amp(uint8_t role)
{
    return role < AMY_MUSICAL_VOICE_COUNT ? VOICE_ROLE_AMPS[role] : 0.0f;
}

float amy_voice_map_main_pan(uint8_t role)
{
    return role < AMY_MUSICAL_VOICE_COUNT ? VOICE_MAIN_PANS[role] : 0.5f;
}

const char *amy_voice_map_role_name(uint8_t role)
{
    return role < AMY_MUSICAL_VOICE_COUNT ? VOICE_ROLE_NAMES[role] : "?";
}

const uint8_t *amy_voice_map_role_priority(amy_sound_backend_t backend)
{
    (void)backend;
    return ROLE_PRIORITY;
}

void amy_voice_map_build_assignment(const synth_chord_t *chord,
                                    amy_voice_assignment_t assignments[AMY_MUSICAL_VOICE_COUNT])
{
    memset(assignments, 0, sizeof(amy_voice_assignment_t) * AMY_MUSICAL_VOICE_COUNT);
    if (chord == NULL || chord->note_count == 0) {
        return;
    }

    assign_voice_note(assignments, 0, chord->notes[0]);

    if (chord->note_count == 1) {
        return;
    }

    assign_voice_note(assignments, 1, chord->notes[1]);

    if (chord->note_count == 2) {
        return;
    }

    assign_voice_note(assignments, 2, chord->notes[2]);

    if (chord->bass_enabled) {
        assign_voice_note(assignments, 3, chord->bass_note);
        if (chord->note_count == 6) {
            /* Six chord tones plus bass cannot fit six voices. Preserve the
             * extensions (especially the 13th); omit the fifth-position tone.
             * Role order survives inversion, so this is not a pitch-sort rule. */
            assign_voice_note(assignments, 2, chord->notes[3]);
            assign_voice_note(assignments, 4, chord->notes[4]);
            assign_voice_note(assignments, 5, chord->notes[5]);
            return;
        }
        assign_voice_note(assignments, 4, chord_fill_note(chord, 3));
        assign_voice_note(assignments, 5, chord_fill_note(chord, 4));
        return;
    }

    assign_voice_note(assignments, 3, chord_fill_note(chord, 3));
    assign_voice_note(assignments, 4, chord_fill_note(chord, 4));
    assign_voice_note(assignments, 5, chord_fill_note(chord, 5));
}
