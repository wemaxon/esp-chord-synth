#include "domain/level_gain.h"

#include "domain/level_gain.generated.h"

_Static_assert(sizeof(SYNTH_LEVEL_SOUND_GAIN) / sizeof(SYNTH_LEVEL_SOUND_GAIN[0]) ==
                   SYNTH_SOUND_COUNT,
               "sound calibration table must cover the catalog");
_Static_assert(sizeof(SYNTH_LEVEL_DRUM_GAIN) / sizeof(SYNTH_LEVEL_DRUM_GAIN[0]) ==
                   SYNTH_DRUM_KIT_COUNT,
               "drum calibration table must cover every kit");
_Static_assert(sizeof(SYNTH_LEVEL_DRUM_GAIN[0]) / sizeof(SYNTH_LEVEL_DRUM_GAIN[0][0]) ==
                   SYNTH_DRUM_VOICE_COUNT,
               "drum calibration table must cover every role");

float synth_level_gain_sound(synth_sound_t sound)
{
    return sound < SYNTH_SOUND_COUNT ? SYNTH_LEVEL_SOUND_GAIN[sound] : 1.0f;
}

float synth_level_gain_drum(synth_drum_kit_t kit, synth_drum_voice_t voice)
{
    if (kit >= SYNTH_DRUM_KIT_COUNT || voice >= SYNTH_DRUM_VOICE_COUNT) {
        return 1.0f;
    }
    return SYNTH_LEVEL_DRUM_GAIN[kit][voice];
}

const char *synth_level_gain_revision(void)
{
    return SYNTH_LEVEL_CALIBRATION_REVISION;
}
