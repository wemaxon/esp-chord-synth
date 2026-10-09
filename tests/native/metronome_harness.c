#include "test_check.h"
#include <stdint.h>

#include "domain/metronome.h"

/* The click, computed from scratch for every frame (the definition the
 * stepping cursor must reproduce exactly). */
static int32_t reference(const synth_metronome_t *m, uint64_t frame)
{
    if (!m->enabled || m->beat_frames == 0 || frame < m->anchor_frame) return 0;
    uint64_t offset = frame - m->anchor_frame;
    uint32_t in_beat = (uint32_t)(offset % m->beat_frames);
    if (in_beat >= 220) return 0;
    int32_t amplitude = (offset / m->beat_frames) % 4U == 0 ? 6200 : 4200;
    int32_t envelope = (amplitude * (int32_t)(220 - in_beat)) / 220;
    return ((in_beat / 8U) & 1U) != 0 ? -envelope : envelope;
}

static int32_t mismatches;
static int32_t clicks;

static void run(synth_metronome_t *m, uint64_t from, uint64_t to)
{
    for (uint64_t frame = from; frame < to; ++frame) {
        int32_t expected = reference(m, frame);
        if (synth_metronome_sample(m, frame) != expected) ++mismatches;
        if (expected != 0) ++clicks;
    }
}

/* Consecutive frames, gaps, tempo changes (plain and phase-preserving) and
 * enable/disable: every sample equals the reference. */
int32_t host_vector_metronome_matches_reference(void)
{
    synth_metronome_t m;
    synth_metronome_init(&m, 44100);
    mismatches = clicks = 0;
    run(&m, 0, 1000); /* disabled */
    synth_metronome_set_enabled(&m, true, 120, 5000);
    run(&m, 1000, 200000);           /* before and after the anchor, across bars */
    run(&m, 250000, 300000);         /* after a gap */
    synth_metronome_set_bpm_preserve_phase(&m, 97, 300000);
    run(&m, 300000, 500000);
    synth_metronome_set_timing(&m, 140, 510000);
    run(&m, 500000, 700000);
    synth_metronome_set_enabled(&m, false, 140, 700000);
    run(&m, 700000, 710000);
    synth_metronome_toggle(&m, 60, 710500);
    run(&m, 710000, 1000000);
    return mismatches == 0 && clicks > 1000 ? 1 : -mismatches;
}

/* The first beat of a bar is accented; the click lands on the anchor. */
int32_t host_vector_metronome_accent(void)
{
    synth_metronome_t m;
    synth_metronome_init(&m, 44100);
    synth_metronome_set_enabled(&m, true, 120, 100);
    if (synth_metronome_sample(&m, 99) != 0) return 0;
    int32_t accent = synth_metronome_sample(&m, 100);
    synth_metronome_sample(&m, 22150 - 1);
    int32_t beat = synth_metronome_sample(&m, 22150);
    return accent == 6200 && beat == 4200;
}

int main(void)
{
    CHECK_VECTOR(host_vector_metronome_matches_reference, 1);
    CHECK_VECTOR(host_vector_metronome_accent, 1);
    return 0;
}
