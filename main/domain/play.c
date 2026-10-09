#include "domain/play.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "domain/numeric.h"
#include "domain/timing.h"

static const char *PLAY_MODE_NAMES[SYNTH_PLAY_MODE_COUNT] = {
    [SYNTH_PLAY_MODE_PLAY] = "PLAY ONESHOT",
    [SYNTH_PLAY_MODE_STRUM] = "STRUM",
    [SYNTH_PLAY_MODE_LEAD] = "LEAD",
    [SYNTH_PLAY_MODE_DRONE] = "DRONE",
    [SYNTH_PLAY_MODE_ARPEGGIO] = "ARPEGGIO",
    [SYNTH_PLAY_MODE_REPEAT] = "REPEAT",
    [SYNTH_PLAY_MODE_MIC_SAMPLE] = "MIC SAMPLE",
    [SYNTH_PLAY_MODE_DRUM_MODE] = "DRUM MODE",
    [SYNTH_PLAY_MODE_DRUM_LOOPS] = "DRUM LOOP",
    [SYNTH_PLAY_MODE_AUTO_DRUM] = "AUTO DRUM",
    [SYNTH_PLAY_MODE_SEQUENCER] = "SEQ",
    [SYNTH_PLAY_MODE_RHYTHM_GAME] = "RHYTHM GAME",
    [SYNTH_PLAY_MODE_EAR_TRAINER] = "EAR TRAIN",
    [SYNTH_PLAY_MODE_TUNER] = "TUNER",
    [SYNTH_PLAY_MODE_MIXER] = "MIXER",
};

static const char *PLAY_MODE_SHORT_NAMES[SYNTH_PLAY_MODE_COUNT] = {
    [SYNTH_PLAY_MODE_PLAY] = "PLAY",
    [SYNTH_PLAY_MODE_STRUM] = "STRUM",
    [SYNTH_PLAY_MODE_LEAD] = "LEAD",
    [SYNTH_PLAY_MODE_DRONE] = "DRONE",
    [SYNTH_PLAY_MODE_ARPEGGIO] = "ARP",
    [SYNTH_PLAY_MODE_REPEAT] = "REPEAT",
    [SYNTH_PLAY_MODE_MIC_SAMPLE] = "MIC",
    [SYNTH_PLAY_MODE_DRUM_MODE] = "DRUM",
    [SYNTH_PLAY_MODE_DRUM_LOOPS] = "BEAT",
    [SYNTH_PLAY_MODE_AUTO_DRUM] = "AUTO",
    [SYNTH_PLAY_MODE_SEQUENCER] = "SEQ",
    [SYNTH_PLAY_MODE_RHYTHM_GAME] = "GAME",
    [SYNTH_PLAY_MODE_EAR_TRAINER] = "EAR",
    [SYNTH_PLAY_MODE_TUNER] = "TUNER",
    [SYNTH_PLAY_MODE_MIXER] = "MIX",
};

static const char *STRUM_SPEED_NAMES[SYNTH_STRUM_SPEED_COUNT] = {
    [SYNTH_STRUM_SPEED_SLOW] = "SLOW",
    [SYNTH_STRUM_SPEED_MEDIUM] = "MED",
    [SYNTH_STRUM_SPEED_FAST] = "FAST",
};

static const uint16_t STRUM_SPEED_DELAYS_MS[SYNTH_STRUM_SPEED_COUNT] = {
    [SYNTH_STRUM_SPEED_SLOW] = 120,
    [SYNTH_STRUM_SPEED_MEDIUM] = 80,
    [SYNTH_STRUM_SPEED_FAST] = 40,
};

static const char *ARP_PATTERN_NAMES[SYNTH_ARP_PATTERN_COUNT] = {
    [SYNTH_ARP_PATTERN_UP] = "UP",
    [SYNTH_ARP_PATTERN_DOWN] = "DOWN",
    [SYNTH_ARP_PATTERN_UP_DOWN] = "UP/DN",
    [SYNTH_ARP_PATTERN_DOWN_UP] = "DN/UP",
    [SYNTH_ARP_PATTERN_RANDOM] = "RANDOM",
    [SYNTH_ARP_PATTERN_FINGERPICK] = "FINGER",
};

static const char *RHYTHM_RATE_NAMES[SYNTH_RHYTHM_RATE_COUNT] = {
    [SYNTH_RHYTHM_RATE_WHOLE] = "1/1",
    [SYNTH_RHYTHM_RATE_HALF] = "1/2",
    [SYNTH_RHYTHM_RATE_QUARTER] = "1/4",
    [SYNTH_RHYTHM_RATE_EIGHTH] = "1/8",
    [SYNTH_RHYTHM_RATE_SIXTEENTH] = "1/16",
    [SYNTH_RHYTHM_RATE_SIXTEENTH_TRIPLET] = "1/16T",
    [SYNTH_RHYTHM_RATE_THIRTY_SECOND] = "1/32",
    [SYNTH_RHYTHM_RATE_SWING_EIGHTH] = "SW8",
    [SYNTH_RHYTHM_RATE_SWING_SIXTEENTH] = "SW16",
};

static const char *ARP_CHORD_MODE_NAMES[SYNTH_ARP_CHORD_MODE_COUNT] = {
    [SYNTH_ARP_CHORD_MODE_ARP_ONLY] = "ARP ONLY",
    [SYNTH_ARP_CHORD_MODE_CHORD_ARP] = "CHORD+ARP",
    [SYNTH_ARP_CHORD_MODE_RHYTHM_ARP] = "RHYTHM+ARP",
};

const char *synth_play_mode_name(synth_play_mode_t mode)
{
    return mode < SYNTH_PLAY_MODE_COUNT ? PLAY_MODE_NAMES[mode] : "?";
}

const char *synth_play_mode_short_name(synth_play_mode_t mode)
{
    return mode < SYNTH_PLAY_MODE_COUNT ? PLAY_MODE_SHORT_NAMES[mode] : "?";
}

bool synth_play_mode_is_implemented(synth_play_mode_t mode)
{
    switch (mode) {
    case SYNTH_PLAY_MODE_PLAY:
    case SYNTH_PLAY_MODE_STRUM:
    case SYNTH_PLAY_MODE_LEAD:
    case SYNTH_PLAY_MODE_DRONE:
    case SYNTH_PLAY_MODE_ARPEGGIO:
    case SYNTH_PLAY_MODE_REPEAT:
    case SYNTH_PLAY_MODE_MIC_SAMPLE:
    case SYNTH_PLAY_MODE_DRUM_MODE:
    case SYNTH_PLAY_MODE_DRUM_LOOPS:
    case SYNTH_PLAY_MODE_AUTO_DRUM:
    case SYNTH_PLAY_MODE_MIXER:
        return true;
    default:
        return false;
    }
}

synth_play_mode_t synth_play_mode_step(synth_play_mode_t mode, int8_t steps)
{
    return (synth_play_mode_t)wrap_index((int)mode, steps, SYNTH_PLAY_MODE_COUNT);
}

synth_play_mode_t synth_play_mode_quick_select(uint8_t chord_button)
{
    static const synth_play_mode_t QUICK_SELECT[] = {
        SYNTH_PLAY_MODE_PLAY,
        SYNTH_PLAY_MODE_STRUM,
        SYNTH_PLAY_MODE_LEAD,
        SYNTH_PLAY_MODE_DRONE,
        SYNTH_PLAY_MODE_ARPEGGIO,
        SYNTH_PLAY_MODE_REPEAT,
        SYNTH_PLAY_MODE_MIC_SAMPLE,
    };

    if (chord_button == 0 || chord_button > sizeof(QUICK_SELECT) / sizeof(QUICK_SELECT[0])) {
        return SYNTH_PLAY_MODE_PLAY;
    }
    return QUICK_SELECT[chord_button - 1];
}

const char *synth_strum_speed_name(synth_strum_speed_t speed)
{
    return speed < SYNTH_STRUM_SPEED_COUNT ? STRUM_SPEED_NAMES[speed] : "?";
}

uint16_t synth_strum_speed_delay_ms(synth_strum_speed_t speed)
{
    return speed < SYNTH_STRUM_SPEED_COUNT ? STRUM_SPEED_DELAYS_MS[speed] : STRUM_SPEED_DELAYS_MS[SYNTH_STRUM_SPEED_MEDIUM];
}

const char *synth_arp_pattern_name(synth_arp_pattern_t pattern)
{
    return pattern < SYNTH_ARP_PATTERN_COUNT ? ARP_PATTERN_NAMES[pattern] : "?";
}

const char *synth_rhythm_rate_name(synth_rhythm_rate_t rate)
{
    return rate < SYNTH_RHYTHM_RATE_COUNT ? RHYTHM_RATE_NAMES[rate] : "?";
}

const char *synth_arp_chord_mode_name(synth_arp_chord_mode_t mode)
{
    return mode < SYNTH_ARP_CHORD_MODE_COUNT ? ARP_CHORD_MODE_NAMES[mode] : "?";
}

static synth_play_action_t no_action(void)
{
    return (synth_play_action_t){.kind = SYNTH_PLAY_ACTION_NONE, .release_slot = SYNTH_PLAY_NO_SLOT};
}

static synth_play_action_t chord_off(uint8_t slot)
{
    if (slot == SYNTH_PLAY_NO_SLOT) {
        return no_action();
    }
    return (synth_play_action_t){.kind = SYNTH_PLAY_ACTION_CHORD_OFF, .slot = slot, .release_slot = SYNTH_PLAY_NO_SLOT};
}

synth_play_action_t synth_play_stop_strum(synth_play_state_t *play)
{
    synth_play_action_t release = chord_off(play->strum_slot);
    play->strum_active = false;
    play->strum_slot = SYNTH_PLAY_NO_SLOT;
    play->strum_voice_index = 0;
    return release;
}

void synth_play_start_strum(synth_play_state_t *play,
                            uint8_t slot,
                            const synth_chord_t *chord,
                            uint32_t now_ms)
{
    play->strum_chord = *chord;
    play->strum_slot = slot;
    play->strum_voice_index = 0;
    play->strum_next_ms = now_ms;
    play->strum_active = true;
}

synth_play_action_t synth_play_strum_tick(synth_play_state_t *play, uint8_t held_mask, uint32_t now_ms)
{
    if (!play->strum_active) {
        return no_action();
    }
    if ((held_mask & (1U << play->strum_slot)) == 0) {
        return synth_play_stop_strum(play);
    }
    if (!synth_time_reached(now_ms, play->strum_next_ms)) {
        return no_action();
    }
    synth_play_action_t action = {
        .kind = SYNTH_PLAY_ACTION_VOICE_ON,
        .slot = play->strum_slot,
        .voice = play->strum_voice_index,
        .release_slot = SYNTH_PLAY_NO_SLOT,
        .chord = play->strum_chord,
    };
    return action;
}

void synth_play_strum_result(synth_play_state_t *play, bool played, uint32_t now_ms)
{
    if (!played) {
        play->strum_active = false;
        return;
    }
    ++play->strum_voice_index;
    play->strum_next_ms = now_ms + synth_strum_speed_delay_ms(play->strum_speed);
}

bool synth_play_arp_clock_active(const synth_play_state_t *play)
{
    return play->arp_last_slot != SYNTH_PLAY_NO_SLOT;
}

void synth_play_queue_arp_source(synth_play_state_t *play,
                                 uint8_t slot,
                                 const synth_chord_t *chord,
                                 uint32_t now_ms)
{
    if (slot >= SYNTH_CHORD_BUTTON_COUNT) {
        return;
    }

    bool start_now = !synth_play_arp_clock_active(play);
    play->arp_chords[slot] = *chord;
    play->arp_chord_valid[slot] = true;
    if (start_now) {
        play->arp_step_index = 0;
        play->arp_next_ms = now_ms;
    }
}

void synth_play_clear_arp_source(synth_play_state_t *play, uint8_t slot)
{
    if (slot < SYNTH_CHORD_BUTTON_COUNT) {
        play->arp_chord_valid[slot] = false;
    }
}

synth_play_action_t synth_play_stop_arp(synth_play_state_t *play)
{
    synth_play_action_t release = chord_off(play->arp_last_slot);
    play->arp_last_slot = SYNTH_PLAY_NO_SLOT;
    play->arp_step_index = 0;
    return release;
}

synth_play_action_t synth_play_arp_tick(synth_play_state_t *play,
                                        uint8_t active_slot,
                                        uint32_t now_ms,
                                        uint32_t random)
{
    if (active_slot == SYNTH_PLAY_NO_SLOT) {
        return synth_play_stop_arp(play);
    }
    const synth_chord_t *source = &play->arp_chords[active_slot];
    if (!synth_time_reached(now_ms, play->arp_next_ms) || source->note_count == 0) {
        return no_action();
    }

    synth_chord_t step = {0};
    synth_arp_step_chord(play->arp_pattern, play->arp_step_index, random, source, &step);
    synth_play_action_t action = {
        .kind = SYNTH_PLAY_ACTION_CHORD_ON,
        .slot = active_slot,
        .release_slot = play->arp_last_slot != active_slot ? play->arp_last_slot : SYNTH_PLAY_NO_SLOT,
        .chord = step,
    };
    bool on_beat = (play->arp_step_index & 1U) == 0;
    if (play->arp_chord_mode == SYNTH_ARP_CHORD_MODE_CHORD_ARP ||
        (play->arp_chord_mode == SYNTH_ARP_CHORD_MODE_RHYTHM_ARP && on_beat)) {
        action.chord = *source;
        synth_chord_append_notes(&action.chord, &step);
    }
    return action;
}

void synth_play_arp_played(synth_play_state_t *play, uint8_t slot, uint16_t bpm, uint32_t now_ms)
{
    play->arp_last_slot = slot;
    play->arp_next_ms = now_ms + synth_rhythm_interval_ms(play->arp_rate, bpm, play->arp_step_index);
    ++play->arp_step_index;
}

void synth_play_clear_arp_sources(synth_play_state_t *play, uint32_t now_ms)
{
    memset(play->arp_chord_valid, 0, sizeof(play->arp_chord_valid));
    play->arp_step_index = 0;
    play->arp_next_ms = now_ms;
}

bool synth_play_repeat_clock_active(const synth_play_state_t *play)
{
    return play->repeat_active ||
           play->repeat_gate_open ||
           play->repeat_slot != SYNTH_PLAY_NO_SLOT;
}

void synth_play_queue_repeat_source(synth_play_state_t *play,
                                    uint8_t slot,
                                    uint32_t now_ms)
{
    if (slot >= SYNTH_CHORD_BUTTON_COUNT) {
        return;
    }
    if (synth_play_repeat_clock_active(play)) {
        return;
    }

    play->repeat_slot = slot;
    play->repeat_active = true;
    play->repeat_gate_open = false;
    play->repeat_next_ms = now_ms;
}

synth_play_action_t synth_play_stop_repeat(synth_play_state_t *play)
{
    synth_play_action_t release = play->repeat_active ? chord_off(play->repeat_slot) : no_action();
    play->repeat_active = false;
    play->repeat_gate_open = false;
    play->repeat_slot = SYNTH_PLAY_NO_SLOT;
    return release;
}

/* The chord sounds for half an interval (at least 20 ms), then rests as long. */
static uint32_t repeat_gate_ms(const synth_play_state_t *play, uint16_t bpm)
{
    uint32_t gate_ms = synth_rhythm_interval_ms(play->repeat_rate, bpm, 0) / 2U;
    return gate_ms < 20U ? 20U : gate_ms;
}

synth_play_action_t synth_play_repeat_tick(synth_play_state_t *play,
                                           uint8_t active_slot,
                                           const synth_chord_t held_chords[SYNTH_CHORD_BUTTON_COUNT],
                                           uint16_t bpm,
                                           uint32_t now_ms)
{
    if (active_slot == SYNTH_PLAY_NO_SLOT) {
        return synth_play_stop_repeat(play);
    }
    if (!synth_time_reached(now_ms, play->repeat_next_ms)) {
        return no_action();
    }
    if (play->repeat_gate_open) {
        play->repeat_gate_open = false;
        play->repeat_next_ms = now_ms + repeat_gate_ms(play, bpm);
        return chord_off(play->repeat_slot);
    }
    play->repeat_slot = active_slot;
    synth_play_action_t action = {
        .kind = SYNTH_PLAY_ACTION_CHORD_ON,
        .slot = active_slot,
        .release_slot = SYNTH_PLAY_NO_SLOT,
        .chord = held_chords[active_slot],
    };
    return action;
}

void synth_play_repeat_played(synth_play_state_t *play, uint16_t bpm, uint32_t now_ms)
{
    play->repeat_active = true;
    play->repeat_gate_open = true;
    play->repeat_next_ms = now_ms + repeat_gate_ms(play, bpm);
}

static const uint8_t ARP_MAX_STEP_NOTES = 2;

uint32_t synth_rhythm_interval_ms(synth_rhythm_rate_t rate,
                                  uint16_t bpm,
                                  uint32_t step_index)
{
    if (bpm == 0) {
        bpm = 120;
    }

    float beat_ms = 60000.0f / (float)bpm;
    float interval_ms = beat_ms * 0.5f;

    switch (rate) {
    case SYNTH_RHYTHM_RATE_WHOLE:
        interval_ms = beat_ms * 4.0f;
        break;
    case SYNTH_RHYTHM_RATE_HALF:
        interval_ms = beat_ms * 2.0f;
        break;
    case SYNTH_RHYTHM_RATE_QUARTER:
        interval_ms = beat_ms;
        break;
    case SYNTH_RHYTHM_RATE_EIGHTH:
        interval_ms = beat_ms * 0.5f;
        break;
    case SYNTH_RHYTHM_RATE_SIXTEENTH:
        interval_ms = beat_ms * 0.25f;
        break;
    case SYNTH_RHYTHM_RATE_SIXTEENTH_TRIPLET:
        interval_ms = beat_ms / 6.0f;
        break;
    case SYNTH_RHYTHM_RATE_THIRTY_SECOND:
        interval_ms = beat_ms * 0.125f;
        break;
    case SYNTH_RHYTHM_RATE_SWING_EIGHTH:
        interval_ms = (step_index & 1U) == 0 ? beat_ms * (2.0f / 3.0f) : beat_ms * (1.0f / 3.0f);
        break;
    case SYNTH_RHYTHM_RATE_SWING_SIXTEENTH:
        interval_ms = (step_index & 1U) == 0 ? beat_ms * (1.0f / 3.0f) : beat_ms * (1.0f / 6.0f);
        break;
    default:
        break;
    }

    if (interval_ms < 20.0f) {
        interval_ms = 20.0f;
    }
    return (uint32_t)(interval_ms + 0.5f);
}

uint32_t synth_rhythm_advance_deadline(uint32_t deadline_ms,
                                       synth_rhythm_rate_t rate,
                                       uint16_t bpm,
                                       uint32_t *step_index,
                                       uint32_t now_ms)
{
    do {
        deadline_ms += synth_rhythm_interval_ms(rate, bpm, *step_index);
        ++(*step_index);
    } while (synth_time_reached(now_ms, deadline_ms));
    return deadline_ms;
}

static uint8_t arp_pattern_note_index(synth_arp_pattern_t pattern,
                                      uint8_t note_count,
                                      uint32_t step_index,
                                      uint32_t random)
{
    if (note_count <= 1) {
        return 0;
    }

    switch (pattern) {
    case SYNTH_ARP_PATTERN_DOWN:
        return (uint8_t)((note_count - 1U) - (step_index % note_count));
    case SYNTH_ARP_PATTERN_UP_DOWN: {
        uint8_t cycle = (uint8_t)((note_count * 2U) - 2U);
        uint8_t pos = (uint8_t)(step_index % cycle);
        return pos < note_count ? pos : (uint8_t)(cycle - pos);
    }
    case SYNTH_ARP_PATTERN_DOWN_UP: {
        uint8_t cycle = (uint8_t)((note_count * 2U) - 2U);
        uint8_t pos = (uint8_t)(step_index % cycle);
        uint8_t up_index = pos < note_count ? pos : (uint8_t)(cycle - pos);
        return (uint8_t)((note_count - 1U) - up_index);
    }
    case SYNTH_ARP_PATTERN_RANDOM:
        return (uint8_t)(random % note_count);
    case SYNTH_ARP_PATTERN_UP:
    case SYNTH_ARP_PATTERN_FINGERPICK:
    default:
        return (uint8_t)(step_index % note_count);
    }
}

static void build_fingerpick_step(const int16_t *notes,
                                  uint8_t note_count,
                                  uint32_t step_index,
                                  synth_chord_t *step)
{
    if (note_count == 0) {
        return;
    }

    uint8_t high = note_count > 2 ? 2 : (uint8_t)(note_count - 1);
    uint8_t alt = note_count > 3 ? 3 : high;
    uint8_t low = (step_index & 1U) != 0 && note_count > 1 ? 1 : 0;
    uint8_t top = (step_index & 2U) != 0 ? alt : high;

    step->notes[0] = (uint8_t)notes[low];
    step->note_count = 1;
    if (top != low && step->note_count < ARP_MAX_STEP_NOTES) {
        step->notes[step->note_count++] = (uint8_t)notes[top];
    }
}

void synth_chord_append_notes(synth_chord_t *dest, const synth_chord_t *step)
{
    for (uint8_t i = 0; i < step->note_count && dest->note_count < SYNTH_MAX_CHORD_NOTES; ++i) {
        bool duplicate = false;
        for (uint8_t j = 0; j < dest->note_count; ++j) {
            if (dest->notes[j] == step->notes[i]) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            dest->notes[dest->note_count++] = step->notes[i];
        }
    }
}

void synth_arp_step_chord(synth_arp_pattern_t pattern,
                          uint32_t step_index,
                          uint32_t random,
                          const synth_chord_t *source,
                          synth_chord_t *step)
{
    if (source->note_count == 0) {
        return;
    }

    int16_t notes[SYNTH_MAX_CHORD_NOTES] = {0};
    uint8_t note_count = source->note_count;
    if (note_count > SYNTH_MAX_CHORD_NOTES) {
        note_count = SYNTH_MAX_CHORD_NOTES;
    }
    for (uint8_t i = 0; i < note_count; ++i) {
        notes[i] = source->notes[i];
    }
    synth_pitches_sort(notes, note_count);

    *step = *source;
    strlcpy(step->name, "ARP", sizeof(step->name));
    step->note_count = 0;

    if (pattern == SYNTH_ARP_PATTERN_FINGERPICK) {
        build_fingerpick_step(notes, note_count, step_index, step);
        return;
    }

    step->notes[0] = (uint8_t)notes[arp_pattern_note_index(pattern, note_count, step_index, random)];
    step->note_count = 1;
}
