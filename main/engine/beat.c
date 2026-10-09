#include "engine/beat.h"

#include "engine/drum_kits.h"
#include "engine/internal.h"

static synth_beat_mailbox_t s_mailbox;
/* Audio-task state. */
static synth_beat_scheduler_t s_scheduler;

void synth_beat_publish(const synth_beat_config_t *config)
{
    synth_beat_mailbox_publish(&s_mailbox, config);
}

void synth_beat_render_block(uint64_t block_start_frame, uint32_t frames, uint32_t sample_rate)
{
    synth_beat_config_t published;
    bool fresh = synth_beat_mailbox_read(&s_mailbox, &published);
    synth_beat_hit_t hits[SYNTH_BEAT_MAX_HITS_PER_BLOCK];
    uint32_t count = synth_beat_scheduler_render(&s_scheduler, fresh ? &published : NULL, block_start_frame, frames,
                                                 sample_rate, hits);
    for (uint32_t i = 0; i < count; ++i) {
        synth_drum_kit_play(s_scheduler.config.kit, (synth_drum_voice_t)hits[i].voice, hits[i].velocity, hits[i].sample_offset);
    }
}
