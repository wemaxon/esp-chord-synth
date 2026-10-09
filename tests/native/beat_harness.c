#include "test_check.h"
#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "domain/beat.h"
#include "domain/numeric.h"
#include "domain/timing.h"

#define RATE 44100U
#define BLOCK 256U
/* 120 BPM sixteenths fall on floor(n * 5512.5) frames from the origin. */

/* Without a loop the beat's grid starts now. */
int32_t host_vector_beat_starts_now(void)
{
    synth_beat_transport_t t = SYNTH_BEAT_TRANSPORT_INITIALIZER;
    synth_beat_transport_start(&t, SYNTH_DRUM_LOOP_FUNK, 120, 50000, NULL);
    synth_beat_config_t config = t;
    return config.running && config.origin_frame == 50000 && config.bpm == 120 &&
           config.style == SYNTH_DRUM_LOOP_FUNK;
}

/* Over an existing loop the beat sits on the loop's grid. */
int32_t host_vector_beat_locks_to_loop(void)
{
    synth_beat_transport_t t = SYNTH_BEAT_TRANSPORT_INITIALIZER;
    const uint64_t anchor = 1000000;
    synth_beat_transport_start(&t, SYNTH_DRUM_LOOP_ROCK, 120, anchor + 13781, &anchor);
    /* An anchor in the future (not yet reached) falls back to now. */
    synth_beat_transport_t later = SYNTH_BEAT_TRANSPORT_INITIALIZER;
    const uint64_t future = 99;
    synth_beat_transport_start(&later, SYNTH_DRUM_LOOP_ROCK, 120, 50, &future);
    return t.origin_frame == anchor && later.origin_frame == 50;
}

/* Each start is a new restart for the scheduler; edits are not. */
int32_t host_vector_restart_ids(void)
{
    synth_beat_transport_t t = SYNTH_BEAT_TRANSPORT_INITIALIZER;
    synth_beat_transport_start(&t, SYNTH_DRUM_LOOP_ROCK, 120, 0, NULL);
    uint32_t first = t.restart_id;
    t.variation = SYNTH_DRUM_LOOP_VARIATION_FILLS;
    synth_beat_transport_update(&t, 120, RATE, 1000);
    if (t.restart_id != first) return 0;
    synth_beat_transport_start(&t, SYNTH_DRUM_LOOP_DISCO, 120, 2000, NULL);
    synth_beat_transport_stop(&t);
    synth_beat_config_t config = t;
    return t.restart_id != first && !config.running;
}

/* A tempo change keeps the next due step where it is (no jump in time). */
int32_t host_vector_tempo_change_keeps_next_step(void)
{
    synth_beat_transport_t t = SYNTH_BEAT_TRANSPORT_INITIALIZER;
    const uint64_t origin = 1000000;
    synth_beat_transport_start(&t, SYNTH_DRUM_LOOP_ROCK, 120, origin, NULL);
    /* At origin + 13781 the next step is 3, due at origin + 16537. */
    if (!synth_beat_transport_update(&t, 60, RATE, origin + 13781)) return 0;
    /* At 60 BPM step 3 is 33075 frames from the new origin. */
    if (t.origin_frame + 33075 != origin + 16537) return 0;
    return !synth_beat_transport_update(&t, 60, RATE, origin + 20000);
}

typedef struct {
    uint16_t offset;
    uint64_t block_start;
} hit_t;

static hit_t hits[4096];
static unsigned hit_count;
static uint64_t current_block;

synth_drum_pattern_step_t synth_drum_pattern_step(synth_drum_loop_style_t style,
                                                  synth_drum_loop_variation_t variation,
                                                  uint8_t step)
{
    (void)style;
    (void)variation;
    (void)step;
    return (synth_drum_pattern_step_t){.mask = 1U, .accent_mask = 0};
}

uint8_t synth_drums_default_velocity(synth_drum_voice_t voice, bool accented)
{
    (void)voice;
    (void)accented;
    return 100;
}

static synth_beat_scheduler_t scheduler;
static synth_beat_config_t published_value;
static bool published;

static void publish(const synth_beat_config_t *config)
{
    published_value = *config;
    published = true;
}

static void reset(const synth_beat_config_t *config)
{
    scheduler = (synth_beat_scheduler_t){0};
    hit_count = 0;
    publish(config);
}


/* Every step frame inside [from, to) is returned exactly once, in order. */
int32_t host_vector_steps_in_range(void)
{
    uint32_t steps[8];
    uint64_t frames[8];
    /* Steps 0..2 sit at 1000, 6512, 12025. */
    uint32_t n = synth_beat_steps_in_range(1000, 120, RATE, 6512, 12026, steps, frames, 8);
    if (n != 2 || steps[0] != 1 || frames[0] != 6512 || steps[1] != 2 || frames[1] != 12025) return 0;
    if (synth_beat_steps_in_range(1000, 120, RATE, 6513, 12025, steps, frames, 8) != 0) return 0;
    /* One hour later the grid is still exact: step 28800 at origin + 158760000. */
    n = synth_beat_steps_in_range(1000, 120, RATE, 1000 + 158760000ULL - 10, 1000 + 158760000ULL + 1, steps, frames, 8);
    return n == 1 && steps[0] == 28800 && frames[0] == 1000 + 158760000ULL;
}

static void run_blocks(uint64_t from_block_start, unsigned blocks)
{
    for (unsigned b = 0; b < blocks; ++b) {
        current_block = from_block_start + (uint64_t)b * BLOCK;
        synth_beat_hit_t block_hits[SYNTH_BEAT_MAX_HITS_PER_BLOCK];
        uint32_t n = synth_beat_scheduler_render(&scheduler, published ? &published_value : NULL, current_block, BLOCK, RATE, block_hits);
        published = false; /* the mailbox hands each configuration over once */
        for (uint32_t i = 0; i < n && hit_count < sizeof(hits) / sizeof(hits[0]); ++i) {
            hits[hit_count++] = (hit_t){.offset = block_hits[i].sample_offset, .block_start = current_block};
        }
    }
}

/* Hits land on their exact sample: block start + sample offset == step frame. */
int32_t host_vector_hits_are_sample_accurate(void)
{
    synth_beat_config_t config = {.running = true, .bpm = 120, .origin_frame = 2560, .restart_id = 1};
    reset(&config);
    run_blocks(2560, 400); /* ~2.3 s */
    if (hit_count < 18) return 0;
    for (unsigned i = 0; i < hit_count; ++i) {
        uint64_t expected = 2560 + (uint64_t)((double)i * 5512.5);
        if (hits[i].block_start + hits[i].offset != expected) return 0;
    }
    return 1;
}

/* A beat whose first step is already slightly in the past (the app lags the
 * audio clock) still plays it, at the start of the next block, not a step late. */
int32_t host_vector_late_start_not_dropped(void)
{
    synth_beat_config_t config = {.running = true, .bpm = 120, .origin_frame = 10000, .restart_id = 7};
    reset(&config);
    run_blocks(10240, 1); /* origin is 240 frames before this block */
    return hit_count == 1 && hits[0].offset == 0;
}

/* Republishing (tempo, pattern) never replays or skips a step. */
int32_t host_vector_republish_keeps_continuity(void)
{
    synth_beat_config_t config = {.running = true, .bpm = 120, .origin_frame = 0, .restart_id = 3};
    reset(&config);
    run_blocks(0, 30); /* steps 0 and 1 (0, 5512) */
    config.variation = SYNTH_DRUM_LOOP_VARIATION_FILLS; /* same restart id */
    publish(&config);
    run_blocks(30 * BLOCK, 30); /* next steps: 11025 */
    if (hit_count != 3) return 0;
    for (unsigned i = 1; i < hit_count; ++i) {
        if (hits[i].block_start + hits[i].offset <= hits[i - 1].block_start + hits[i - 1].offset) return 0;
    }
    /* Stopping silences the next block. */
    config.running = false;
    publish(&config);
    run_blocks(60 * BLOCK, 100);
    return hit_count == 3;
}


/* The mailbox hands over whole configurations. */
int32_t host_vector_mailbox(void)
{
    synth_beat_mailbox_t mailbox = {0};
    synth_beat_config_t in = {.running = true, .bpm = 97, .origin_frame = 123456789ULL, .restart_id = 5};
    synth_beat_config_t out = {0};
    synth_beat_mailbox_publish(&mailbox, &in);
    if (!synth_beat_mailbox_read(&mailbox, &out)) return 0;
    if (out.bpm != 97 || out.origin_frame != 123456789ULL || out.restart_id != 5) return 0;
    atomic_fetch_add(&mailbox.sequence, 1U); /* a writer in progress */
    return !synth_beat_mailbox_read(&mailbox, &out);
}

int32_t host_vector_shared_helpers(void)
{
    return synth_time_reached(100, 100) && !synth_time_reached(99, 100) &&
           synth_time_reached(5, UINT32_MAX - 5) && !synth_time_reached(UINT32_MAX - 5, 5) &&
           wrap_index(0, -1, 7) == 6 && wrap_index(6, 1, 7) == 0 && wrap_index(2, -16, 7) == 0 &&
           clamp_int(-3, 1, 6) == 1 && clamp_int(9, 1, 6) == 6 && clamp_int(4, 1, 6) == 4 &&
           synth_ms_to_frames(44100, 1000) == 44100 && synth_ms_to_frames(44100, 1) == 44 &&
           synth_ms_to_frames(44100, 20000) == 882000 && /* 32-bit product would overflow */
           synth_frames_to_ms(44100, 66150) == 1500 && synth_frames_to_ms(44100, 44) == 0 &&
           synth_frames_to_ms(44100, UINT64_MAX / 1000U) == UINT32_MAX &&
           saturate_i16(40000) == INT16_MAX && saturate_i16(-40000) == INT16_MIN && saturate_i16(-7) == -7 &&
           round_saturate_i16(1.5f) == 2 && round_saturate_i16(-1.5f) == -2 && round_saturate_i16(2.4f) == 2 &&
           round_saturate_i16(40000.0f) == INT16_MAX && round_saturate_i16(-40000.0f) == INT16_MIN &&
           lroundf(gain_to_db(10.0f) * 1000.0f) == 20000 && lroundf(db_to_gain(-20.0f) * 1000.0f) == 100;
}

int main(void)
{
    CHECK_VECTOR(host_vector_beat_starts_now, 1);
    CHECK_VECTOR(host_vector_beat_locks_to_loop, 1);
    CHECK_VECTOR(host_vector_restart_ids, 1);
    CHECK_VECTOR(host_vector_tempo_change_keeps_next_step, 1);
    CHECK_VECTOR(host_vector_steps_in_range, 1);
    CHECK_VECTOR(host_vector_hits_are_sample_accurate, 1);
    CHECK_VECTOR(host_vector_late_start_not_dropped, 1);
    CHECK_VECTOR(host_vector_republish_keeps_continuity, 1);
    CHECK_VECTOR(host_vector_mailbox, 1);
    CHECK_VECTOR(host_vector_shared_helpers, 1);
    return 0;
}
