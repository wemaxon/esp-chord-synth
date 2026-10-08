#include "domain/play.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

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
    int value = (int)mode + steps;
    while (value < 0) {
        value += SYNTH_PLAY_MODE_COUNT;
    }
    return (synth_play_mode_t)(value % SYNTH_PLAY_MODE_COUNT);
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

void synth_play_stop_strum(synth_play_state_t *play)
{
    if (play == NULL) {
        return;
    }
    play->strum_active = false;
    play->strum_slot = SYNTH_PLAY_NO_SLOT;
    play->strum_voice_index = 0;
}

void synth_play_start_strum(synth_play_state_t *play,
                            uint8_t slot,
                            const synth_chord_t *chord,
                            uint32_t now_ms)
{
    if (play == NULL || chord == NULL) {
        return;
    }
    play->strum_chord = *chord;
    play->strum_slot = slot;
    play->strum_voice_index = 0;
    play->strum_next_ms = now_ms;
    play->strum_active = true;
}

bool synth_play_arp_clock_active(const synth_play_state_t *play)
{
    return play != NULL && play->arp_last_slot != SYNTH_PLAY_NO_SLOT;
}

void synth_play_queue_arp_source(synth_play_state_t *play,
                                 uint8_t slot,
                                 const synth_chord_t *chord,
                                 uint32_t now_ms)
{
    if (play == NULL || slot >= SYNTH_CHORD_BUTTON_COUNT || chord == NULL) {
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
    if (play != NULL && slot < SYNTH_CHORD_BUTTON_COUNT) {
        play->arp_chord_valid[slot] = false;
    }
}

void synth_play_stop_arp(synth_play_state_t *play)
{
    if (play == NULL) {
        return;
    }
    play->arp_last_slot = SYNTH_PLAY_NO_SLOT;
    play->arp_step_index = 0;
}

void synth_play_clear_arp_sources(synth_play_state_t *play, uint32_t now_ms)
{
    if (play == NULL) {
        return;
    }
    memset(play->arp_chord_valid, 0, sizeof(play->arp_chord_valid));
    play->arp_step_index = 0;
    play->arp_next_ms = now_ms;
}

bool synth_play_repeat_clock_active(const synth_play_state_t *play)
{
    return play != NULL &&
           (play->repeat_active ||
            play->repeat_gate_open ||
            play->repeat_slot != SYNTH_PLAY_NO_SLOT);
}

void synth_play_queue_repeat_source(synth_play_state_t *play,
                                    uint8_t slot,
                                    uint32_t now_ms)
{
    if (play == NULL || slot >= SYNTH_CHORD_BUTTON_COUNT) {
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

void synth_play_stop_repeat(synth_play_state_t *play)
{
    if (play == NULL) {
        return;
    }
    play->repeat_active = false;
    play->repeat_gate_open = false;
    play->repeat_slot = SYNTH_PLAY_NO_SLOT;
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
    } while ((int32_t)(now_ms - deadline_ms) >= 0);
    return deadline_ms;
}

static void sort_notes(uint8_t *notes, uint8_t note_count)
{
    for (uint8_t i = 1; i < note_count; ++i) {
        uint8_t note = notes[i];
        uint8_t j = i;
        while (j > 0 && notes[j - 1] > note) {
            notes[j] = notes[j - 1];
            --j;
        }
        notes[j] = note;
    }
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

static void build_fingerpick_step(const uint8_t *notes,
                                  uint8_t note_count,
                                  uint32_t step_index,
                                  synth_chord_t *step)
{
    if (note_count == 0 || step == NULL) {
        return;
    }

    uint8_t high = note_count > 2 ? 2 : (uint8_t)(note_count - 1);
    uint8_t alt = note_count > 3 ? 3 : high;
    uint8_t low = (step_index & 1U) != 0 && note_count > 1 ? 1 : 0;
    uint8_t top = (step_index & 2U) != 0 ? alt : high;

    step->notes[0] = notes[low];
    step->note_count = 1;
    if (top != low && step->note_count < ARP_MAX_STEP_NOTES) {
        step->notes[step->note_count++] = notes[top];
    }
}

void synth_chord_append_notes(synth_chord_t *dest, const synth_chord_t *step)
{
    if (dest == NULL || step == NULL) {
        return;
    }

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
    if (source == NULL || step == NULL || source->note_count == 0) {
        return;
    }

    uint8_t notes[SYNTH_MAX_CHORD_NOTES] = {0};
    uint8_t note_count = source->note_count;
    if (note_count > SYNTH_MAX_CHORD_NOTES) {
        note_count = SYNTH_MAX_CHORD_NOTES;
    }
    memcpy(notes, source->notes, note_count);
    sort_notes(notes, note_count);

    *step = *source;
    strlcpy(step->name, "ARP", sizeof(step->name));
    step->note_count = 0;

    if (pattern == SYNTH_ARP_PATTERN_FINGERPICK) {
        build_fingerpick_step(notes, note_count, step_index, step);
        return;
    }

    step->notes[0] = notes[arp_pattern_note_index(pattern, note_count, step_index, random)];
    step->note_count = 1;
}
