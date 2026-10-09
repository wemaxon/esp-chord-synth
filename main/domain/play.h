#ifndef DOMAIN_PLAY_H
#define DOMAIN_PLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "domain/chords.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Play modes and their performance state: mode catalogue, strum, arpeggio
 * and repeat clocks, rhythm intervals and arpeggio steps. */

typedef enum {
    SYNTH_PLAY_MODE_PLAY = 0,
    SYNTH_PLAY_MODE_STRUM,
    SYNTH_PLAY_MODE_LEAD,
    SYNTH_PLAY_MODE_DRONE,
    SYNTH_PLAY_MODE_ARPEGGIO,
    SYNTH_PLAY_MODE_REPEAT,
    SYNTH_PLAY_MODE_MIC_SAMPLE,
    SYNTH_PLAY_MODE_DRUM_MODE,
    SYNTH_PLAY_MODE_DRUM_LOOPS,
    SYNTH_PLAY_MODE_AUTO_DRUM,
    SYNTH_PLAY_MODE_SEQUENCER,
    SYNTH_PLAY_MODE_RHYTHM_GAME,
    SYNTH_PLAY_MODE_EAR_TRAINER,
    SYNTH_PLAY_MODE_TUNER,
    SYNTH_PLAY_MODE_MIXER,
    SYNTH_PLAY_MODE_COUNT,
} synth_play_mode_t;

typedef enum {
    SYNTH_STRUM_SPEED_SLOW = 0,
    SYNTH_STRUM_SPEED_MEDIUM,
    SYNTH_STRUM_SPEED_FAST,
    SYNTH_STRUM_SPEED_COUNT,
} synth_strum_speed_t;

typedef enum {
    SYNTH_ARP_PATTERN_UP = 0,
    SYNTH_ARP_PATTERN_DOWN,
    SYNTH_ARP_PATTERN_UP_DOWN,
    SYNTH_ARP_PATTERN_DOWN_UP,
    SYNTH_ARP_PATTERN_RANDOM,
    SYNTH_ARP_PATTERN_FINGERPICK,
    SYNTH_ARP_PATTERN_COUNT,
} synth_arp_pattern_t;

typedef enum {
    SYNTH_RHYTHM_RATE_WHOLE = 0,
    SYNTH_RHYTHM_RATE_HALF,
    SYNTH_RHYTHM_RATE_QUARTER,
    SYNTH_RHYTHM_RATE_EIGHTH,
    SYNTH_RHYTHM_RATE_SIXTEENTH,
    SYNTH_RHYTHM_RATE_SIXTEENTH_TRIPLET,
    SYNTH_RHYTHM_RATE_THIRTY_SECOND,
    SYNTH_RHYTHM_RATE_SWING_EIGHTH,
    SYNTH_RHYTHM_RATE_SWING_SIXTEENTH,
    SYNTH_RHYTHM_RATE_COUNT,
} synth_rhythm_rate_t;

typedef enum {
    SYNTH_ARP_CHORD_MODE_ARP_ONLY = 0,
    SYNTH_ARP_CHORD_MODE_CHORD_ARP,
    SYNTH_ARP_CHORD_MODE_RHYTHM_ARP,
    SYNTH_ARP_CHORD_MODE_COUNT,
} synth_arp_chord_mode_t;

const char *synth_play_mode_name(synth_play_mode_t mode);
const char *synth_play_mode_short_name(synth_play_mode_t mode);
bool synth_play_mode_is_implemented(synth_play_mode_t mode);
synth_play_mode_t synth_play_mode_step(synth_play_mode_t mode, int8_t steps);
synth_play_mode_t synth_play_mode_quick_select(uint8_t chord_button);

const char *synth_strum_speed_name(synth_strum_speed_t speed);
uint16_t synth_strum_speed_delay_ms(synth_strum_speed_t speed);
const char *synth_arp_pattern_name(synth_arp_pattern_t pattern);
const char *synth_rhythm_rate_name(synth_rhythm_rate_t rate);
const char *synth_arp_chord_mode_name(synth_arp_chord_mode_t mode);

#define SYNTH_PLAY_NO_SLOT UINT8_MAX

#define SYNTH_PLAY_STATE_INITIALIZER \
    { \
        .strum_speed = SYNTH_STRUM_SPEED_MEDIUM, \
        .arp_pattern = SYNTH_ARP_PATTERN_UP, \
        .arp_rate = SYNTH_RHYTHM_RATE_EIGHTH, \
        .arp_chord_mode = SYNTH_ARP_CHORD_MODE_ARP_ONLY, \
        .repeat_rate = SYNTH_RHYTHM_RATE_EIGHTH, \
        .strum_slot = SYNTH_PLAY_NO_SLOT, \
        .arp_last_slot = SYNTH_PLAY_NO_SLOT, \
        .repeat_slot = SYNTH_PLAY_NO_SLOT, \
    }

typedef struct {
    synth_strum_speed_t strum_speed;
    synth_arp_pattern_t arp_pattern;
    synth_rhythm_rate_t arp_rate;
    synth_arp_chord_mode_t arp_chord_mode;
    synth_rhythm_rate_t repeat_rate;

    synth_chord_t strum_chord;
    bool strum_active;
    uint8_t strum_slot;
    uint8_t strum_voice_index;
    uint32_t strum_next_ms;

    synth_chord_t arp_chords[SYNTH_CHORD_BUTTON_COUNT];
    bool arp_chord_valid[SYNTH_CHORD_BUTTON_COUNT];
    uint32_t arp_step_index;
    uint8_t arp_last_slot;
    uint32_t arp_next_ms;

    bool repeat_active;
    bool repeat_gate_open;
    uint8_t repeat_slot;
    uint32_t repeat_next_ms;
} synth_play_state_t;

/* What the strum, arpeggio and repeat clocks ask the engine to do. The
 * application applies it: release_slot first (if any), then the action. */
typedef enum {
    SYNTH_PLAY_ACTION_NONE = 0,
    SYNTH_PLAY_ACTION_CHORD_ON,  /* chord on slot */
    SYNTH_PLAY_ACTION_VOICE_ON,  /* voice `voice` of chord on slot */
    SYNTH_PLAY_ACTION_CHORD_OFF, /* slot off */
} synth_play_action_kind_t;

typedef struct {
    synth_play_action_kind_t kind;
    uint8_t slot;
    uint8_t voice;
    uint8_t release_slot; /* SYNTH_PLAY_NO_SLOT: nothing to release first */
    synth_chord_t chord;
} synth_play_action_t;

/* Stops return the release of what was sounding (or no action). */
synth_play_action_t synth_play_stop_strum(synth_play_state_t *play);
void synth_play_start_strum(synth_play_state_t *play,
                            uint8_t slot,
                            const synth_chord_t *chord,
                            uint32_t now_ms);
/* Releasing the strummed button stops the strum; otherwise the next voice
 * when it is due. Report a VOICE_ON with synth_play_strum_result: a voice
 * that was not played ends the strum. */
synth_play_action_t synth_play_strum_tick(synth_play_state_t *play, uint8_t held_mask, uint32_t now_ms);
void synth_play_strum_result(synth_play_state_t *play, bool played, uint32_t now_ms);

bool synth_play_arp_clock_active(const synth_play_state_t *play);
void synth_play_queue_arp_source(synth_play_state_t *play,
                                 uint8_t slot,
                                 const synth_chord_t *chord,
                                 uint32_t now_ms);
void synth_play_clear_arp_source(synth_play_state_t *play, uint8_t slot);
synth_play_action_t synth_play_stop_arp(synth_play_state_t *play);
/* active_slot is the held button whose chord arpeggiates (SYNTH_PLAY_NO_SLOT
 * stops the arpeggio); random picks the note of the RANDOM pattern. After a
 * played CHORD_ON call synth_play_arp_played; a failed one is retried. */
synth_play_action_t synth_play_arp_tick(synth_play_state_t *play,
                                        uint8_t active_slot,
                                        uint32_t now_ms,
                                        uint32_t random);
void synth_play_arp_played(synth_play_state_t *play, uint8_t slot, uint16_t bpm, uint32_t now_ms);
void synth_play_clear_arp_sources(synth_play_state_t *play, uint32_t now_ms);
bool synth_play_repeat_clock_active(const synth_play_state_t *play);
void synth_play_queue_repeat_source(synth_play_state_t *play,
                                    uint8_t slot,
                                    uint32_t now_ms);
synth_play_action_t synth_play_stop_repeat(synth_play_state_t *play);
/* active_slot is the held button to repeat (SYNTH_PLAY_NO_SLOT stops). The
 * gate alternates CHORD_ON and CHORD_OFF; after a played CHORD_ON call
 * synth_play_repeat_played, a failed one is retried. */
synth_play_action_t synth_play_repeat_tick(synth_play_state_t *play,
                                           uint8_t active_slot,
                                           const synth_chord_t held_chords[SYNTH_CHORD_BUTTON_COUNT],
                                           uint16_t bpm,
                                           uint32_t now_ms);
void synth_play_repeat_played(synth_play_state_t *play, uint16_t bpm, uint32_t now_ms);

uint32_t synth_rhythm_interval_ms(synth_rhythm_rate_t rate,
                                  uint16_t bpm,
                                  uint32_t step_index);
uint32_t synth_rhythm_advance_deadline(uint32_t deadline_ms,
                                       synth_rhythm_rate_t rate,
                                       uint16_t bpm,
                                       uint32_t *step_index,
                                       uint32_t now_ms);
/* random picks the note of the RANDOM pattern. */
void synth_arp_step_chord(synth_arp_pattern_t pattern,
                          uint32_t step_index,
                          uint32_t random,
                          const synth_chord_t *source,
                          synth_chord_t *step);
void synth_chord_append_notes(synth_chord_t *dest, const synth_chord_t *step);

#ifdef __cplusplus
}
#endif

#endif
