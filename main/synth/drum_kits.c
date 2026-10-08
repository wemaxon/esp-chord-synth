#include "synth/drum_kits.h"

#include "synth/amy_engine.h"
#include "synth/level_calibration.h"

typedef struct {
    uint8_t preset;
    uint8_t midi_note;
} synth_drum_sample_t;

typedef struct {
    synth_drum_sample_t sample[SYNTH_DRUM_VOICE_COUNT];
    uint8_t velocity_percent;
} synth_drum_kit_def_t;

enum {
    DRUM_PRESET_KICK = 1,
    DRUM_PRESET_SNARE = 2,
    DRUM_PRESET_SNARE_ALT = 5,
    DRUM_PRESET_CLOSED_HAT = 6,
    DRUM_PRESET_OPEN_HAT = 7,
    DRUM_PRESET_TOM = 8,
    DRUM_PRESET_CLAP = 9,
    DRUM_PRESET_COWBELL = 10,
};

enum {
    DRUM_NOTE_KICK = 39,
    DRUM_NOTE_KICK_ALT = 43,
    DRUM_NOTE_SNARE = 45,
    DRUM_NOTE_SNARE_ALT = 41,
    DRUM_NOTE_CLOSED_HAT = 53,
    DRUM_NOTE_OPEN_HAT = 56,
    DRUM_NOTE_TOM_LOW = 61,
    DRUM_NOTE_TOM_HIGH = 68,
    DRUM_NOTE_CLAP = 94,
    DRUM_NOTE_COWBELL = 69,
};

#define DRUM_SAMPLE(_preset, _note) \
    { .preset = (_preset), .midi_note = (_note) }

static const synth_drum_kit_def_t DRUM_KITS[SYNTH_DRUM_KIT_COUNT] = {
    [SYNTH_DRUM_KIT_TIGHT] = {
        .sample = {
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK),
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK_ALT),
            DRUM_SAMPLE(DRUM_PRESET_SNARE, DRUM_NOTE_SNARE),
            DRUM_SAMPLE(DRUM_PRESET_CLOSED_HAT, DRUM_NOTE_CLOSED_HAT),
            DRUM_SAMPLE(DRUM_PRESET_TOM, DRUM_NOTE_TOM_LOW),
            DRUM_SAMPLE(DRUM_PRESET_COWBELL, DRUM_NOTE_COWBELL),
            DRUM_SAMPLE(DRUM_PRESET_OPEN_HAT, DRUM_NOTE_OPEN_HAT),
        },
        .velocity_percent = 96,
    },
    [SYNTH_DRUM_KIT_X0X] = {
        .sample = {
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK),
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK_ALT),
            DRUM_SAMPLE(DRUM_PRESET_SNARE_ALT, DRUM_NOTE_SNARE_ALT),
            DRUM_SAMPLE(DRUM_PRESET_CLOSED_HAT, DRUM_NOTE_CLOSED_HAT),
            DRUM_SAMPLE(DRUM_PRESET_TOM, DRUM_NOTE_TOM_HIGH),
            DRUM_SAMPLE(DRUM_PRESET_COWBELL, DRUM_NOTE_COWBELL),
            DRUM_SAMPLE(DRUM_PRESET_OPEN_HAT, DRUM_NOTE_OPEN_HAT),
        },
        .velocity_percent = 100,
    },
    [SYNTH_DRUM_KIT_X9X] = {
        .sample = {
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK),
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK_ALT),
            DRUM_SAMPLE(DRUM_PRESET_CLAP, DRUM_NOTE_CLAP),
            DRUM_SAMPLE(DRUM_PRESET_CLOSED_HAT, DRUM_NOTE_CLOSED_HAT),
            DRUM_SAMPLE(DRUM_PRESET_TOM, DRUM_NOTE_TOM_LOW),
            DRUM_SAMPLE(DRUM_PRESET_COWBELL, DRUM_NOTE_COWBELL),
            DRUM_SAMPLE(DRUM_PRESET_OPEN_HAT, DRUM_NOTE_OPEN_HAT),
        },
        .velocity_percent = 98,
    },
    [SYNTH_DRUM_KIT_LYNN] = {
        .sample = {
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK),
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK_ALT),
            DRUM_SAMPLE(DRUM_PRESET_SNARE_ALT, DRUM_NOTE_SNARE_ALT),
            DRUM_SAMPLE(DRUM_PRESET_CLOSED_HAT, DRUM_NOTE_CLOSED_HAT),
            DRUM_SAMPLE(DRUM_PRESET_TOM, DRUM_NOTE_TOM_HIGH),
            DRUM_SAMPLE(DRUM_PRESET_COWBELL, DRUM_NOTE_COWBELL),
            DRUM_SAMPLE(DRUM_PRESET_OPEN_HAT, DRUM_NOTE_OPEN_HAT),
        },
        .velocity_percent = 92,
    },
    [SYNTH_DRUM_KIT_KR78] = {
        .sample = {
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK),
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK_ALT),
            DRUM_SAMPLE(DRUM_PRESET_SNARE, DRUM_NOTE_SNARE),
            DRUM_SAMPLE(DRUM_PRESET_CLOSED_HAT, DRUM_NOTE_CLOSED_HAT),
            DRUM_SAMPLE(DRUM_PRESET_TOM, DRUM_NOTE_TOM_LOW),
            DRUM_SAMPLE(DRUM_PRESET_COWBELL, DRUM_NOTE_COWBELL),
            DRUM_SAMPLE(DRUM_PRESET_OPEN_HAT, DRUM_NOTE_OPEN_HAT),
        },
        .velocity_percent = 88,
    },
    [SYNTH_DRUM_KIT_TRAP] = {
        .sample = {
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK),
            DRUM_SAMPLE(DRUM_PRESET_KICK, DRUM_NOTE_KICK_ALT),
            DRUM_SAMPLE(DRUM_PRESET_CLAP, DRUM_NOTE_CLAP),
            DRUM_SAMPLE(DRUM_PRESET_CLOSED_HAT, DRUM_NOTE_CLOSED_HAT),
            DRUM_SAMPLE(DRUM_PRESET_TOM, DRUM_NOTE_TOM_HIGH),
            DRUM_SAMPLE(DRUM_PRESET_COWBELL, DRUM_NOTE_COWBELL),
            DRUM_SAMPLE(DRUM_PRESET_OPEN_HAT, DRUM_NOTE_OPEN_HAT),
        },
        .velocity_percent = 104,
    },
};

#undef DRUM_SAMPLE

esp_err_t synth_drum_kit_play(synth_drum_kit_t kit,
                              synth_drum_voice_t voice,
                              uint8_t velocity,
                              uint16_t sample_offset)
{
    if (kit >= SYNTH_DRUM_KIT_COUNT || voice >= SYNTH_DRUM_VOICE_COUNT) {
        return ESP_ERR_INVALID_ARG;
    }

    uint16_t scaled = (uint16_t)velocity * (uint16_t)DRUM_KITS[kit].velocity_percent;
    scaled = (uint16_t)((scaled + 50U) / 100U);
    if (scaled > 127U) {
        scaled = 127U;
    }
    const synth_drum_sample_t *sample = &DRUM_KITS[kit].sample[voice];
    return synth_amy_drum_hit_at(sample->preset,
                                 sample->midi_note,
                                 (uint8_t)scaled,
                                 synth_level_calibration_drum_gain(kit, voice),
                                 sample_offset);
}
