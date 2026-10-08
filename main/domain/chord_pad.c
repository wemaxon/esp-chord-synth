#include "domain/chord_pad.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

void synth_chord_pad_remember_voice_anchor(synth_chord_pad_t *state,
                                           const synth_chord_t *chord)
{
    if (state == NULL || chord == NULL || chord->note_count == 0) {
        return;
    }
    state->voice_anchor = *chord;
    state->voice_anchor_valid = true;
}

void synth_chord_pad_clear_voice_anchor(synth_chord_pad_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(&state->voice_anchor, 0, sizeof(state->voice_anchor));
    state->voice_anchor_valid = false;
}

uint8_t synth_chord_pad_first_valid_slot(const synth_chord_pad_t *state,
                                         const bool valid[SYNTH_CHORD_BUTTON_COUNT])
{
    if (state == NULL || valid == NULL) {
        return UINT8_MAX;
    }

    for (uint8_t slot = 0; slot < SYNTH_CHORD_BUTTON_COUNT; ++slot) {
        if ((state->held_mask & (1U << slot)) != 0 && valid[slot]) {
            return slot;
        }
    }
    return UINT8_MAX;
}

uint8_t synth_chord_pad_active_valid_slot(const synth_chord_pad_t *state,
                                          const bool valid[SYNTH_CHORD_BUTTON_COUNT])
{
    if (state == NULL || valid == NULL) {
        return UINT8_MAX;
    }
    if ((state->held_mask & (1U << state->focus_slot)) != 0 && valid[state->focus_slot]) {
        return state->focus_slot;
    }
    return synth_chord_pad_first_valid_slot(state, valid);
}

uint8_t synth_chord_pad_focused_slot(synth_chord_pad_t *state)
{
    if (state == NULL) {
        return UINT8_MAX;
    }

    uint8_t slot = state->focus_slot;
    if ((state->held_mask & (1U << slot)) != 0) {
        return slot;
    }

    slot = synth_chord_pad_active_valid_slot(state, state->held_chord_valid);
    if (slot < SYNTH_CHORD_BUTTON_COUNT) {
        state->focus_slot = slot;
    }
    return slot;
}

void synth_chord_pad_clear_held(synth_chord_pad_t *state)
{
    if (state == NULL) {
        return;
    }
    state->held_mask = 0;
    memset(state->held_chord_valid, 0, sizeof(state->held_chord_valid));
}

bool synth_chord_pad_toggle_lock(synth_chord_pad_t *state,
                                 uint8_t slot,
                                 synth_chord_modifier_t modifier,
                                 synth_key_t key)
{
    if (state == NULL || slot >= SYNTH_CHORD_BUTTON_COUNT) {
        return false;
    }
    if (modifier == SYNTH_CHORD_MOD_NONE || state->locked_modifier[slot] == modifier) {
        state->locked_modifier[slot] = SYNTH_CHORD_MOD_NONE;
        return false;
    }
    state->locked_modifier[slot] = modifier;
    state->locked_key[slot] = key;
    state->locked_octave[slot] = 0;
    return true;
}

void synth_chord_pad_pin_locks(synth_chord_pad_t *state, int8_t key_octave_carry)
{
    if (state == NULL) {
        return;
    }
    for (uint8_t slot = 0; slot < SYNTH_CHORD_BUTTON_COUNT; ++slot) {
        if (state->locked_modifier[slot] != SYNTH_CHORD_MOD_NONE) {
            state->locked_octave[slot] = (int8_t)(state->locked_octave[slot] - key_octave_carry);
        }
    }
}

void synth_chord_pad_note_press(synth_chord_pad_t *state, uint8_t slot, uint32_t now_ms)
{
    if (state != NULL && slot < SYNTH_CHORD_BUTTON_COUNT) {
        state->pressed_ms[slot] = now_ms;
    }
}

bool synth_chord_pad_held_since(const synth_chord_pad_t *state,
                                uint8_t slot,
                                uint32_t now_ms,
                                uint32_t min_ms)
{
    return state != NULL &&
           slot < SYNTH_CHORD_BUTTON_COUNT &&
           (state->held_mask & (1U << slot)) != 0 &&
           (uint32_t)(now_ms - state->pressed_ms[slot]) >= min_ms;
}

static int midi_note_octave(uint8_t midi_note)
{
    return ((int)midi_note / 12) - 1;
}

static uint8_t held_chord_count(const bool held_valid[SYNTH_CHORD_BUTTON_COUNT],
                                uint8_t held_mask)
{
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < SYNTH_CHORD_BUTTON_COUNT; ++slot) {
        if ((held_mask & (1U << slot)) != 0 && held_valid[slot]) {
            ++count;
        }
    }
    return count;
}

static void append_unique_layer_note(synth_chord_t *layer, uint8_t note)
{
    if (layer == NULL || layer->note_count >= SYNTH_MAX_CHORD_NOTES) {
        return;
    }

    for (uint8_t i = 0; i < layer->note_count; ++i) {
        if (layer->notes[i] == note) {
            return;
        }
    }
    layer->notes[layer->note_count++] = note;
}

static uint8_t slot_from_degree(uint8_t degree)
{
    return degree > 0 ? (uint8_t)(degree - 1) : 0;
}

static bool transient_modifier_applies(const synth_chord_build_context_t *context, uint8_t slot)
{
    return context->modifier != SYNTH_CHORD_MOD_NONE &&
           slot == context->focus_slot &&
           (context->held_mask & (1U << slot)) != 0;
}

static synth_chord_modifier_t effective_modifier_for_slot(const synth_chord_build_context_t *context,
                                                          uint8_t slot)
{
    if (context == NULL) {
        return SYNTH_CHORD_MOD_NONE;
    }
    if (transient_modifier_applies(context, slot)) {
        return context->modifier;
    }
    if (slot < SYNTH_CHORD_BUTTON_COUNT && context->locked_modifier != NULL) {
        return context->locked_modifier[slot];
    }
    return SYNTH_CHORD_MOD_NONE;
}

static bool slot_is_pinned(const synth_chord_build_context_t *context, uint8_t slot)
{
    return context->locked_modifier != NULL &&
           context->locked_key != NULL &&
           context->locked_octave != NULL &&
           context->locked_modifier[slot] != SYNTH_CHORD_MOD_NONE &&
           !transient_modifier_applies(context, slot);
}

uint8_t synth_chord_pad_first_held_slot_except(uint8_t held_mask, uint8_t excluded_slot)
{
    for (uint8_t slot = 0; slot < SYNTH_CHORD_BUTTON_COUNT; ++slot) {
        if (slot != excluded_slot && (held_mask & (1U << slot)) != 0) {
            return slot;
        }
    }
    return UINT8_MAX;
}

uint8_t synth_chord_bass_slot(uint8_t chord_slot,
                              uint8_t held_mask,
                              synth_bass_mode_t bass_mode,
                              uint8_t slash_bass_slot)
{
    if (bass_mode != SYNTH_BASS_MODE_SLASH) {
        return chord_slot;
    }
    if (slash_bass_slot < SYNTH_CHORD_BUTTON_COUNT &&
        slash_bass_slot != chord_slot &&
        (held_mask & (1U << slash_bass_slot)) != 0) {
        return slash_bass_slot;
    }

    uint8_t held_slot = synth_chord_pad_first_held_slot_except(held_mask, chord_slot);
    return held_slot < SYNTH_CHORD_BUTTON_COUNT ? held_slot : chord_slot;
}

bool synth_chord_build_for_degree(const synth_chord_build_context_t *context,
                                  uint8_t degree,
                                  synth_chord_t *chord)
{
    if (context == NULL ||
        context->button_octave_shift == NULL ||
        context->chord_inversion == NULL ||
        chord == NULL) {
        return false;
    }

    uint8_t slot = slot_from_degree(degree);
    if (slot >= SYNTH_CHORD_BUTTON_COUNT) {
        return false;
    }

    uint8_t bass_slot = synth_chord_bass_slot(slot,
                                              context->held_mask,
                                              context->bass_mode,
                                              context->slash_bass_slot);
    if (bass_slot >= SYNTH_CHORD_BUTTON_COUNT) {
        bass_slot = slot;
    }

    synth_chord_request_t request = {
        .key = context->key,
        .scale = context->scale,
        .degree = degree,
        .global_octave_shift = context->global_octave_shift,
        .button_octave_shift = context->button_octave_shift[slot],
        .modifier = effective_modifier_for_slot(context, slot),
        .bass_mode = context->bass_mode,
        .inversion = context->chord_inversion[slot],
        .bass_degree = (uint8_t)(bass_slot + 1U),
        .bass_octave_shift = context->button_octave_shift[bass_slot],
        .voice_leading_enabled = context->voice_leading_enabled,
    };
    if (slot_is_pinned(context, slot)) {
        request.key = context->locked_key[slot];
        request.global_octave_shift = (int8_t)(request.global_octave_shift + context->locked_octave[slot]);
    }
    if (context->voice_leading_enabled &&
        context->voice_anchor_valid &&
        context->voice_anchor != NULL) {
        request.previous_note_count = context->voice_anchor->note_count;
        if (request.previous_note_count > SYNTH_MAX_CHORD_NOTES) {
            request.previous_note_count = SYNTH_MAX_CHORD_NOTES;
        }
        memcpy(request.previous_notes, context->voice_anchor->notes, request.previous_note_count);
    }
    return synth_build_chord(&request, chord) == 0;
}

void synth_chord_format_notes(const synth_chord_t *chord, char *out, size_t out_size)
{
    if (out == NULL || out_size == 0) {
        return;
    }
    out[0] = '\0';
    if (chord == NULL) {
        return;
    }

    size_t used = 0;
    for (uint8_t i = 0; i < chord->note_count && used < out_size; ++i) {
        uint8_t midi_note = chord->notes[i];
        int written = snprintf(out + used,
                               out_size - used,
                               "%s%s%d(%u)",
                               i == 0 ? "" : " ",
                               synth_key_name((synth_key_t)(midi_note % 12)),
                               midi_note_octave(midi_note),
                               midi_note);
        if (written < 0) {
            out[used] = '\0';
            return;
        }
        if ((size_t)written >= out_size - used) {
            out[out_size - 1] = '\0';
            return;
        }
        used += (size_t)written;
    }
}

void synth_chord_root_note(const synth_chord_t *source, synth_chord_t *note)
{
    if (source == NULL || note == NULL) {
        return;
    }

    *note = *source;
    note->notes[0] = source->root_midi;
    note->note_count = 1;
    note->bass_enabled = false;
    note->bass_mode = SYNTH_BASS_MODE_OFF;
    snprintf(note->name,
             sizeof(note->name),
             "%s",
             synth_key_name((synth_key_t)(source->root_midi % 12)));
}

bool synth_chord_build_layer(const synth_chord_t held_chords[SYNTH_CHORD_BUTTON_COUNT],
                             const bool held_valid[SYNTH_CHORD_BUTTON_COUNT],
                             uint8_t held_mask,
                             synth_bass_mode_t bass_mode,
                             uint8_t slash_bass_slot,
                             synth_chord_t *layer)
{
    if (held_chords == NULL || held_valid == NULL || layer == NULL) {
        return false;
    }

    memset(layer, 0, sizeof(*layer));
    bool initialized = false;
    uint8_t chord_count = 0;
    uint8_t held_count = held_chord_count(held_valid, held_mask);

    for (uint8_t slot = 0; slot < SYNTH_CHORD_BUTTON_COUNT; ++slot) {
        if ((held_mask & (1U << slot)) == 0 || !held_valid[slot]) {
            continue;
        }
        if (bass_mode == SYNTH_BASS_MODE_SLASH &&
            held_count > 1 &&
            slot == slash_bass_slot) {
            continue;
        }

        const synth_chord_t *chord = &held_chords[slot];
        if (!initialized) {
            *layer = *chord;
            layer->note_count = 0;
            initialized = true;
        }
        ++chord_count;
        for (uint8_t note_index = 0; note_index < chord->note_count; ++note_index) {
            append_unique_layer_note(layer, chord->notes[note_index]);
        }
    }

    if (!initialized || layer->note_count == 0) {
        return false;
    }
    if (chord_count > 1) {
        snprintf(layer->name, sizeof(layer->name), "%s", "LAYER");
    }
    return true;
}

static bool octave_step(int8_t current, int8_t octaves, int8_t min_value, int8_t max_value, int8_t *next)
{
    if (next == NULL) {
        return false;
    }

    int value = (int)current + (int)octaves;
    if (value < min_value) {
        value = min_value;
    } else if (value > max_value) {
        value = max_value;
    }

    *next = (int8_t)value;
    return *next != current;
}

bool synth_key_step_with_octave(synth_key_t current_key,
                                int8_t current_global_octave,
                                int8_t semitones,
                                synth_key_t *next_key,
                                int8_t *next_global_octave)
{
    if (next_key == NULL ||
        next_global_octave == NULL ||
        current_key >= SYNTH_KEY_COUNT) {
        return false;
    }

    int key_value = (int)current_key + (int)semitones;
    int octave_value = current_global_octave;
    while (key_value < 0) {
        key_value += SYNTH_KEY_COUNT;
        --octave_value;
    }
    while (key_value >= SYNTH_KEY_COUNT) {
        key_value -= SYNTH_KEY_COUNT;
        ++octave_value;
    }

    if (octave_value < SYNTH_GLOBAL_OCTAVE_MIN ||
        octave_value > SYNTH_GLOBAL_OCTAVE_MAX) {
        return false;
    }

    *next_key = (synth_key_t)key_value;
    *next_global_octave = (int8_t)octave_value;
    return *next_key != current_key || *next_global_octave != current_global_octave;
}

bool synth_global_octave_step(int8_t current, int8_t octaves, int8_t *next)
{
    return octave_step(current,
                       octaves,
                       SYNTH_GLOBAL_OCTAVE_MIN,
                       SYNTH_GLOBAL_OCTAVE_MAX,
                       next);
}

bool synth_button_octave_step(int8_t current, int8_t octaves, int8_t *next)
{
    return octave_step(current,
                       octaves,
                       SYNTH_BUTTON_OCTAVE_MIN,
                       SYNTH_BUTTON_OCTAVE_MAX,
                       next);
}
