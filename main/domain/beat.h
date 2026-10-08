#ifndef DOMAIN_BEAT_H
#define DOMAIN_BEAT_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "domain/drums.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The drum loop on the audio-frame clock (the looper's), so it shares one grid
 * with recorded loops. It plays live on the drum bus and is never recorded.
 * The application keeps the transport and publishes its configuration; right
 * before each block the audio task schedules the hits inside that block with
 * their exact sample offset.
 */

typedef struct {
    bool running;
    synth_drum_kit_t kit;
    synth_drum_loop_style_t style;
    synth_drum_loop_variation_t variation;
    uint64_t origin_frame; /* audio frame of step 0 */
    uint16_t bpm;
    /* Changes on every (re)start. A new restart may play its first steps up to
     * a short grace late; other changes continue exactly where scheduling was. */
    uint32_t restart_id;
} synth_beat_config_t;

#define SYNTH_BEAT_TRANSPORT_INITIALIZER \
    { \
        .kit = SYNTH_DRUM_KIT_TIGHT, \
        .style = SYNTH_DRUM_LOOP_ROCK, \
        .variation = SYNTH_DRUM_LOOP_VARIATION_ORIGINAL, \
    }

/* What should play: pattern, kit and the grid. */
typedef struct {
    synth_drum_kit_t kit;
    synth_drum_loop_style_t style;
    synth_drum_loop_variation_t variation;
    bool running;
    uint64_t origin_frame;
    uint16_t scheduled_bpm;
    uint32_t restart_id;
} synth_beat_transport_t;

/* anchor_frame NULL starts the pattern now. Otherwise the pattern sits on
 * that grid (a loop's position 0) if it is not in the future. */
void synth_beat_transport_start(synth_beat_transport_t *transport,
                                synth_drum_loop_style_t style,
                                uint16_t bpm,
                                uint64_t now_frame,
                                const uint64_t *anchor_frame);
void synth_beat_transport_stop(synth_beat_transport_t *transport);
/* Follows tempo changes, keeping the next due step in place. Returns true
 * when the grid moved. */
bool synth_beat_transport_update(synth_beat_transport_t *transport,
                                 uint16_t bpm,
                                 uint32_t sample_rate,
                                 uint64_t now_frame);
void synth_beat_transport_config(const synth_beat_transport_t *transport, synth_beat_config_t *config);

/* Sixteenth steps of the grid whose frame lies in [from_frame, to_frame),
 * in order, at most max. */
uint32_t synth_beat_steps_in_range(uint64_t origin_frame,
                                   uint16_t bpm,
                                   uint32_t sample_rate,
                                   uint64_t from_frame,
                                   uint64_t to_frame,
                                   uint32_t *steps,
                                   uint64_t *frames,
                                   uint32_t max);

/* Most hits one block can hold: steps per block times voices per step. */
#define SYNTH_BEAT_MAX_STEPS_PER_BLOCK 8U
#define SYNTH_BEAT_MAX_HITS_PER_BLOCK (SYNTH_BEAT_MAX_STEPS_PER_BLOCK * SYNTH_DRUM_VOICE_COUNT)

typedef struct {
    uint8_t voice; /* synth_drum_voice_t */
    uint8_t velocity;
    uint16_t sample_offset;
} synth_beat_hit_t;

typedef struct {
    synth_beat_config_t config;
    bool scheduled_valid;
    uint64_t scheduled_until;
} synth_beat_scheduler_t;

/* Hits of the block [block_start, block_start + frames), continuing where the
 * previous block ended so republishing never replays or skips a step.
 * published is the newest configuration, or NULL to keep the current one. */
uint32_t synth_beat_scheduler_render(synth_beat_scheduler_t *scheduler,
                                     const synth_beat_config_t *published,
                                     uint64_t block_start,
                                     uint32_t frames,
                                     uint32_t sample_rate,
                                     synth_beat_hit_t hits[SYNTH_BEAT_MAX_HITS_PER_BLOCK]);

/* Single-writer, lock-free hand-over of the configuration (seqlock). */
typedef struct {
    _Atomic uint32_t sequence; /* odd while the writer is copying */
    synth_beat_config_t value;
} synth_beat_mailbox_t;

void synth_beat_mailbox_publish(synth_beat_mailbox_t *mailbox, const synth_beat_config_t *config);
/* False while the writer is busy; the reader keeps its previous value. */
bool synth_beat_mailbox_read(synth_beat_mailbox_t *mailbox, synth_beat_config_t *config);

#ifdef __cplusplus
}
#endif

#endif
