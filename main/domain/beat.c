#include "domain/beat.h"

#include <stddef.h>

#include "domain/timing.h"

#define DRUM_BIT(voice) ((uint8_t)(1U << (uint8_t)(voice)))

/* How late a freshly started beat may play its first steps (the app runs up to
 * one app tick plus one audio block behind the audio clock). */
static const uint32_t RESTART_GRACE_MS = 40;

static uint64_t step_frame(uint64_t origin_frame, uint16_t bpm, uint32_t sample_rate, uint32_t step)
{
    return origin_frame + synth_transport_step_offset(sample_rate, bpm, step, 4);
}

/* First step of the grid at or after frame (estimate with the rounded step
 * length, then settle exactly in both directions). */
static uint32_t first_step_at_or_after(uint64_t origin_frame, uint16_t bpm, uint32_t sample_rate, uint64_t frame)
{
    if (frame <= origin_frame) {
        return 0;
    }
    uint64_t step_frames = synth_transport_step_offset(sample_rate, bpm, 1, 4);
    uint32_t step = step_frames > 0 ? (uint32_t)((frame - origin_frame) / step_frames) : 0;
    while (step > 0 && step_frame(origin_frame, bpm, sample_rate, step - 1U) >= frame) {
        --step;
    }
    while (step_frame(origin_frame, bpm, sample_rate, step) < frame) {
        ++step;
    }
    return step;
}

void synth_beat_transport_start(synth_beat_transport_t *transport,
                                synth_drum_loop_style_t style,
                                uint16_t bpm,
                                uint64_t now_frame,
                                const uint64_t *anchor_frame)
{
    transport->style = style;
    transport->running = true;
    transport->scheduled_bpm = bpm;
    transport->origin_frame = anchor_frame != NULL && *anchor_frame <= now_frame ? *anchor_frame : now_frame;
    ++transport->restart_id;
}

void synth_beat_transport_stop(synth_beat_transport_t *transport)
{
    transport->running = false;
    transport->scheduled_bpm = 0;
}

bool synth_beat_transport_update(synth_beat_transport_t *transport,
                                 uint16_t bpm,
                                 uint32_t sample_rate,
                                 uint64_t now_frame)
{
    if (!transport->running || bpm == 0 || bpm == transport->scheduled_bpm) {
        return false;
    }

    uint16_t old_bpm = transport->scheduled_bpm;
    uint32_t step = first_step_at_or_after(transport->origin_frame, old_bpm, sample_rate, now_frame);
    uint64_t due = step_frame(transport->origin_frame, old_bpm, sample_rate, step);
    uint64_t offset = synth_transport_step_offset(sample_rate, bpm, step, 4);
    if (offset > due) {
        /* Keep the pattern position; restart the step count within the bar. */
        step %= SYNTH_DRUM_PATTERN_STEPS;
        offset = synth_transport_step_offset(sample_rate, bpm, step, 4);
    }
    transport->origin_frame = offset <= due ? due - offset : 0;
    transport->scheduled_bpm = bpm;
    return true;
}

void synth_beat_transport_config(const synth_beat_transport_t *transport, synth_beat_config_t *config)
{
    *config = (synth_beat_config_t){
        .running = transport->running,
        .kit = transport->kit,
        .style = transport->style,
        .variation = transport->variation,
        .origin_frame = transport->origin_frame,
        .bpm = transport->scheduled_bpm,
        .restart_id = transport->restart_id,
    };
}

uint32_t synth_beat_steps_in_range(uint64_t origin_frame,
                                   uint16_t bpm,
                                   uint32_t sample_rate,
                                   uint64_t from_frame,
                                   uint64_t to_frame,
                                   uint32_t *steps,
                                   uint64_t *frames,
                                   uint32_t max)
{
    if (bpm == 0 || sample_rate == 0 || to_frame <= from_frame) {
        return 0;
    }
    if (from_frame < origin_frame) {
        from_frame = origin_frame;
    }
    if (to_frame <= from_frame) {
        return 0;
    }
    uint32_t step = first_step_at_or_after(origin_frame, bpm, sample_rate, from_frame);
    uint32_t count = 0;
    for (uint64_t frame = step_frame(origin_frame, bpm, sample_rate, step);
         frame < to_frame && count < max;
         frame = step_frame(origin_frame, bpm, sample_rate, ++step)) {
        steps[count] = step;
        frames[count] = frame;
        ++count;
    }
    return count;
}

uint32_t synth_beat_scheduler_render(synth_beat_scheduler_t *scheduler,
                                     const synth_beat_config_t *published,
                                     uint64_t block_start,
                                     uint32_t frames,
                                     uint32_t sample_rate,
                                     synth_beat_hit_t hits[SYNTH_BEAT_MAX_HITS_PER_BLOCK])
{
    if (published != NULL) {
        if (!scheduler->config.running || published->restart_id != scheduler->config.restart_id) {
            scheduler->scheduled_valid = false;
        }
        scheduler->config = *published;
    }
    const synth_beat_config_t *config = &scheduler->config;
    if (!config->running || frames == 0) {
        scheduler->scheduled_valid = false;
        return 0;
    }

    uint64_t block_end = block_start + frames;
    uint64_t from = scheduler->scheduled_until;
    if (!scheduler->scheduled_valid) {
        /* New start: allow its first steps to be slightly late, never earlier
         * than its origin. */
        uint64_t grace = ((uint64_t)RESTART_GRACE_MS * sample_rate) / 1000U;
        from = block_start > grace ? block_start - grace : 0;
    }

    uint32_t steps[SYNTH_BEAT_MAX_STEPS_PER_BLOCK];
    uint64_t step_frames[SYNTH_BEAT_MAX_STEPS_PER_BLOCK];
    uint32_t step_count = synth_beat_steps_in_range(config->origin_frame, config->bpm, sample_rate, from, block_end,
                                                    steps, step_frames, SYNTH_BEAT_MAX_STEPS_PER_BLOCK);
    uint32_t hit_count = 0;
    for (uint32_t i = 0; i < step_count; ++i) {
        uint16_t offset = (uint16_t)(step_frames[i] > block_start ? step_frames[i] - block_start : 0);
        synth_drum_pattern_step_t pattern =
            synth_drum_pattern_step(config->style, config->variation, (uint8_t)(steps[i] % SYNTH_DRUM_PATTERN_STEPS));
        for (uint8_t voice = 0; voice < SYNTH_DRUM_VOICE_COUNT; ++voice) {
            uint8_t bit = DRUM_BIT(voice);
            if ((pattern.mask & bit) != 0) {
                hits[hit_count++] = (synth_beat_hit_t){
                    .voice = (synth_drum_voice_t)voice,
                    .velocity = synth_drums_default_velocity((synth_drum_voice_t)voice,
                                                             (pattern.accent_mask & bit) != 0),
                    .sample_offset = offset,
                };
            }
        }
    }
    scheduler->scheduled_until = block_end;
    scheduler->scheduled_valid = true;
    return hit_count;
}

void synth_beat_mailbox_publish(synth_beat_mailbox_t *mailbox, const synth_beat_config_t *config)
{
    atomic_fetch_add_explicit(&mailbox->sequence, 1U, memory_order_acq_rel);
    atomic_thread_fence(memory_order_release);
    mailbox->value = *config;
    atomic_thread_fence(memory_order_release);
    atomic_fetch_add_explicit(&mailbox->sequence, 1U, memory_order_acq_rel);
}

bool synth_beat_mailbox_read(synth_beat_mailbox_t *mailbox, synth_beat_config_t *config)
{
    for (int attempt = 0; attempt < 4; ++attempt) {
        uint32_t before = atomic_load_explicit(&mailbox->sequence, memory_order_acquire);
        if ((before & 1U) != 0) {
            continue;
        }
        atomic_thread_fence(memory_order_acquire);
        synth_beat_config_t copy = mailbox->value;
        atomic_thread_fence(memory_order_acquire);
        if (atomic_load_explicit(&mailbox->sequence, memory_order_acquire) == before) {
            *config = copy;
            return true;
        }
    }
    return false;
}
