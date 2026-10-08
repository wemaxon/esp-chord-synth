#include "domain/tempo.h"
#include <stddef.h>

static const uint32_t TAP_RESET_MS = 2000;

static uint16_t clamp_bpm(int bpm)
{
    if (bpm < SYNTH_TEMPO_MIN_BPM) {
        return SYNTH_TEMPO_MIN_BPM;
    }
    if (bpm > SYNTH_TEMPO_MAX_BPM) {
        return SYNTH_TEMPO_MAX_BPM;
    }
    return (uint16_t)bpm;
}

uint16_t synth_tempo_bpm(const synth_tempo_t *tempo)
{
    if (tempo == NULL || tempo->bpm == 0) {
        return SYNTH_TEMPO_DEFAULT_BPM;
    }
    return tempo->bpm;
}

bool synth_tempo_step(synth_tempo_t *tempo, int16_t delta)
{
    if (tempo == NULL) {
        return false;
    }

    uint16_t next = clamp_bpm((int)synth_tempo_bpm(tempo) + delta);
    if (next == tempo->bpm) {
        return false;
    }
    tempo->bpm = next;
    return true;
}

synth_tempo_tap_result_t synth_tempo_tap(synth_tempo_t *tempo, uint32_t now_ms)
{
    synth_tempo_tap_result_t result = {
        .bpm = synth_tempo_bpm(tempo),
    };
    if (tempo == NULL) {
        return result;
    }

    if (tempo->tap_count == 0 ||
        now_ms - tempo->tap_last_ms > TAP_RESET_MS) {
        tempo->tap_count = 1;
        tempo->tap_first_ms = now_ms;
        tempo->tap_last_ms = now_ms;
        result.tap_count = tempo->tap_count;
        return result;
    }

    ++tempo->tap_count;
    tempo->tap_last_ms = now_ms;
    result.tap_count = tempo->tap_count;
    if (tempo->tap_count < 3) {
        return result;
    }

    uint32_t span_ms = tempo->tap_last_ms - tempo->tap_first_ms;
    if (span_ms == 0) {
        return result;
    }

    uint32_t beat_ms = span_ms / (uint32_t)(tempo->tap_count - 1U);
    if (beat_ms == 0) {
        return result;
    }

    tempo->bpm = clamp_bpm((int)(60000UL / beat_ms));
    result.bpm = tempo->bpm;
    result.changed = true;
    return result;
}
