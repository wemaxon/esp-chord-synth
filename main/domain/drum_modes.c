#include "domain/drum_modes.h"

#include <stddef.h>

#define DRUM_BIT(voice) ((uint8_t)(1U << (uint8_t)(voice)))

static bool direction_rate(control_joystick_direction_t direction, synth_rhythm_rate_t *rate)
{
    if (rate == NULL) {
        return false;
    }

    switch (direction) {
    case CONTROL_JOYSTICK_UP:
        *rate = SYNTH_RHYTHM_RATE_QUARTER;
        return true;
    case CONTROL_JOYSTICK_RIGHT:
        *rate = SYNTH_RHYTHM_RATE_EIGHTH;
        return true;
    case CONTROL_JOYSTICK_DOWN:
        *rate = SYNTH_RHYTHM_RATE_SIXTEENTH;
        return true;
    case CONTROL_JOYSTICK_LEFT:
        *rate = SYNTH_RHYTHM_RATE_THIRTY_SECOND;
        return true;
    case CONTROL_JOYSTICK_UP_RIGHT:
    case CONTROL_JOYSTICK_UP_LEFT:
        *rate = SYNTH_RHYTHM_RATE_SWING_EIGHTH;
        return true;
    case CONTROL_JOYSTICK_DOWN_RIGHT:
        *rate = SYNTH_RHYTHM_RATE_SWING_SIXTEENTH;
        return true;
    case CONTROL_JOYSTICK_DOWN_LEFT:
        *rate = SYNTH_RHYTHM_RATE_SIXTEENTH_TRIPLET;
        return true;
    case CONTROL_JOYSTICK_CENTER:
    default:
        return false;
    }
}

bool synth_drum_modes_use_buttons(synth_play_mode_t mode)
{
    return mode == SYNTH_PLAY_MODE_DRUM_MODE ||
           mode == SYNTH_PLAY_MODE_DRUM_LOOPS ||
           mode == SYNTH_PLAY_MODE_AUTO_DRUM;
}

synth_drum_result_t synth_drum_modes_set_kit(synth_drum_modes_t *drums,
                                             uint8_t button)
{
    if (drums == NULL) {
        return (synth_drum_result_t){0};
    }
    drums->loop.kit = synth_drum_kit_for_button(button);
    return (synth_drum_result_t){
        .handled = true,
        .ui_dirty = true,
        .status = "KIT",
        .label = synth_drum_kit_name(drums->loop.kit),
    };
}

synth_drum_result_t synth_drum_modes_press(synth_drum_modes_t *drums,
                                           synth_play_mode_t mode,
                                           uint8_t button,
                                           control_joystick_direction_t direction,
                                           uint16_t bpm,
                                           uint32_t now_ms,
                                           const synth_audio_clock_t *clock)
{
    if (drums == NULL || clock == NULL || !synth_drum_modes_use_buttons(mode)) {
        return (synth_drum_result_t){0};
    }

    if (mode == SYNTH_PLAY_MODE_DRUM_LOOPS) {
        synth_drum_loop_style_t style = synth_drum_loop_style_for_button(button);
        if (drums->loop.running && drums->loop.style == style) {
            synth_drum_modes_stop_loop(drums);
            return (synth_drum_result_t){
                .handled = true,
                .ui_dirty = true,
                .status = "BEAT OFF",
                .label = synth_drum_loop_style_name(style),
            };
        }
        synth_beat_transport_start(&drums->loop,
                                   style,
                                   bpm,
                                   clock->frame,
                                   clock->has_loop_anchor ? &clock->loop_anchor_frame : NULL);
        return (synth_drum_result_t){
            .handled = true,
            .ui_dirty = true,
            .status = "BEAT ON",
            .label = synth_drum_loop_style_name(style),
        };
    }

    synth_drum_voice_t voice = synth_drum_voice_for_button(button);

    synth_rhythm_rate_t rate = SYNTH_RHYTHM_RATE_EIGHTH;
    if (direction_rate(direction, &rate)) {
        drums->auto_mask |= DRUM_BIT(voice);
        drums->auto_rate[voice] = rate;
        drums->auto_step_index[voice] = 0;
        drums->auto_next_ms[voice] = synth_rhythm_advance_deadline(
            now_ms,
            rate,
            bpm,
            &drums->auto_step_index[voice],
            now_ms);
    }

    return (synth_drum_result_t){
        .handled = true,
        .ui_dirty = true,
        .hits = DRUM_BIT(voice),
        .status = synth_drum_voice_name(voice),
        .label = synth_drum_voice_name(voice),
    };
}

synth_drum_result_t synth_drum_modes_release(synth_drum_modes_t *drums,
                                             synth_play_mode_t mode,
                                             uint8_t button)
{
    if (drums == NULL || mode != SYNTH_PLAY_MODE_AUTO_DRUM) {
        return (synth_drum_result_t){0};
    }

    synth_drum_voice_t voice = synth_drum_voice_for_button(button);
    drums->auto_mask &= (uint8_t)~DRUM_BIT(voice);
    return (synth_drum_result_t){
        .handled = true,
        .ui_dirty = true,
        .status = drums->auto_mask == 0 ? "READY" : "AUTO DRUM",
        .label = drums->auto_mask == 0 ? "---" : synth_drum_voice_name(voice),
    };
}

synth_drum_result_t synth_drum_modes_joystick(synth_drum_modes_t *drums,
                                              synth_play_mode_t mode,
                                              uint8_t held_mask,
                                              control_joystick_direction_t direction,
                                              uint32_t now_ms)
{
    if (drums == NULL || !synth_drum_modes_use_buttons(mode)) {
        return (synth_drum_result_t){0};
    }

    if (mode == SYNTH_PLAY_MODE_DRUM_LOOPS) {
        switch (direction) {
        case CONTROL_JOYSTICK_LEFT:
            drums->loop.kit = synth_drum_kit_step(drums->loop.kit, -1);
            return (synth_drum_result_t){
                .handled = true,
                .ui_dirty = true,
                .status = "KIT",
                .label = synth_drum_kit_name(drums->loop.kit),
            };
        case CONTROL_JOYSTICK_RIGHT:
            drums->loop.kit = synth_drum_kit_step(drums->loop.kit, 1);
            return (synth_drum_result_t){
                .handled = true,
                .ui_dirty = true,
                .status = "KIT",
                .label = synth_drum_kit_name(drums->loop.kit),
            };
        case CONTROL_JOYSTICK_UP:
            if (held_mask != 0) {
                drums->loop.variation = synth_drum_loop_variation_step(drums->loop.variation, 1);
                return (synth_drum_result_t){
                    .handled = true,
                    .ui_dirty = true,
                    .status = "VAR",
                    .label = synth_drum_loop_variation_short_name(drums->loop.variation),
                };
            }
            break;
        case CONTROL_JOYSTICK_DOWN:
            if (held_mask != 0) {
                drums->loop.variation = synth_drum_loop_variation_step(drums->loop.variation, -1);
                return (synth_drum_result_t){
                    .handled = true,
                    .ui_dirty = true,
                    .status = "VAR",
                    .label = synth_drum_loop_variation_short_name(drums->loop.variation),
                };
            }
            break;
        default:
            break;
        }
        return (synth_drum_result_t){.handled = true};
    }

    synth_rhythm_rate_t rate = SYNTH_RHYTHM_RATE_EIGHTH;
    bool has_rate = direction_rate(direction, &rate);
    for (uint8_t voice = 0; voice < SYNTH_DRUM_VOICE_COUNT; ++voice) {
        uint8_t bit = DRUM_BIT(voice);
        if ((held_mask & bit) == 0) {
            continue;
        }
        if (!has_rate) {
            drums->auto_mask &= (uint8_t)~bit;
            continue;
        }
        if ((drums->auto_mask & bit) == 0 || drums->auto_rate[voice] != rate) {
            drums->auto_mask |= bit;
            drums->auto_rate[voice] = rate;
            drums->auto_step_index[voice] = 0;
            drums->auto_next_ms[voice] = now_ms;
        }
    }

    return (synth_drum_result_t){
        .handled = true,
        .ui_dirty = held_mask != 0,
        .status = has_rate && held_mask != 0 ? "AUTO DRUM" : "DRUM",
        .label = has_rate && held_mask != 0 ?
            synth_rhythm_rate_name(rate) : synth_drum_kit_name(drums->loop.kit),
    };
}

uint8_t synth_drum_modes_update(synth_drum_modes_t *drums,
                                uint16_t bpm,
                                uint32_t now_ms,
                                const synth_audio_clock_t *clock)
{
    synth_beat_transport_update(&drums->loop, bpm, clock->sample_rate, clock->frame);

    uint8_t hits = 0;
    for (uint8_t voice = 0; voice < SYNTH_DRUM_VOICE_COUNT; ++voice) {
        uint8_t bit = DRUM_BIT(voice);
        if ((drums->auto_mask & bit) == 0 ||
            (int32_t)(now_ms - drums->auto_next_ms[voice]) < 0) {
            continue;
        }
        hits |= bit;
        drums->auto_next_ms[voice] = synth_rhythm_advance_deadline(drums->auto_next_ms[voice],
                                                                   drums->auto_rate[voice],
                                                                   bpm,
                                                                   &drums->auto_step_index[voice],
                                                                   now_ms);
    }
    return hits;
}

void synth_drum_modes_stop_auto(synth_drum_modes_t *drums)
{
    if (drums != NULL) {
        drums->auto_mask = 0;
    }
}

void synth_drum_modes_stop_loop(synth_drum_modes_t *drums)
{
    if (drums != NULL) {
        synth_beat_transport_stop(&drums->loop);
    }
}

bool synth_drum_modes_loop_active(const synth_drum_modes_t *drums)
{
    return drums != NULL && drums->loop.running;
}

const char *synth_drum_modes_auto_rate_name(const synth_drum_modes_t *drums)
{
    if (drums == NULL || drums->auto_mask == 0) {
        return "-";
    }
    for (uint8_t voice = 0; voice < SYNTH_DRUM_VOICE_COUNT; ++voice) {
        if ((drums->auto_mask & DRUM_BIT(voice)) != 0) {
            return synth_rhythm_rate_name(drums->auto_rate[voice]);
        }
    }
    return "-";
}
