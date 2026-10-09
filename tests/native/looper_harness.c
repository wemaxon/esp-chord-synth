#include "test_check.h"
#include <stdint.h>
#include <string.h>

#include "domain/looper.h"

/* 8 kHz keeps the buffers small: at 120 BPM a beat is 4000 frames, a bar 16000. */
#define RATE 8000U
#define CAPACITY (RATE * SYNTH_LOOPER_MAX_SECONDS)
#define BLOCK 256U
#define BEAT 4000U
#define BAR 16000U

static int16_t storage[SYNTH_LOOPER_TRACK_COUNT][CAPACITY];
static synth_looper_core_t core;
static int16_t block[BLOCK * 2];
static int16_t bus[BLOCK * 2];

static void setup(void)
{
    memset(storage, 0, sizeof(storage));
    int16_t *buffers[SYNTH_LOOPER_TRACK_COUNT];
    for (unsigned i = 0; i < SYNTH_LOOPER_TRACK_COUNT; ++i) {
        buffers[i] = storage[i];
    }
    synth_looper_core_init(&core, RATE, buffers, CAPACITY);
}

static void command(synth_looper_command_type_t type, int16_t value)
{
    synth_looper_command_t c = {.type = type, .value = value, .bpm = 120};
    synth_looper_core_apply(&core, &c);
}

static void click(void)
{
    command(SYNTH_LOOPER_COMMAND_CLICK, 0);
}

/* Processes whole blocks; the synth bus and the live output carry level. */
static int16_t run(uint32_t frames, int16_t level)
{
    for (uint32_t done = 0; done < frames; done += BLOCK) {
        for (unsigned i = 0; i < BLOCK * 2; ++i) {
            bus[i] = level;
            block[i] = level;
        }
        synth_looper_core_process(&core, block, bus, BLOCK, 2);
    }
    return block[0];
}

static synth_looper_view_t view(void)
{
    synth_looper_view_t v;
    synth_looper_core_view(&core, &v);
    return v;
}

static void record_four_bar_loop(int16_t level)
{
    setup();
    click(); /* waiting */
    click(); /* armed: one bar count-in, then four bars */
    run(BAR + 4 * BAR + BLOCK, level);
}

int32_t host_vector_first_loop_is_four_bars_after_count_in(void)
{
    record_four_bar_loop(1000);
    synth_looper_view_t v = view();
    return v.track_state[0] == SYNTH_LOOPER_TRACK_LOOPING && v.master_length_frames == 4 * BAR &&
           v.master_anchor_frame == BAR && v.current_track == 1;
}

int32_t host_vector_free_length_snaps_down_to_a_beat(void)
{
    setup();
    command(SYNTH_LOOPER_COMMAND_ADJUST_BARS, -SYNTH_LOOPER_DEFAULT_BARS); /* free length */
    click();
    click(); /* records at once */
    if (view().track_state[0] != SYNTH_LOOPER_TRACK_RECORDING) return 0;
    run(5000, 500); /* 1.28 beats */
    click();
    synth_looper_view_t v = view();
    return v.track_state[0] == SYNTH_LOOPER_TRACK_LOOPING && v.master_length_frames == BEAT;
}

int32_t host_vector_free_length_snaps_up_and_keeps_recording(void)
{
    setup();
    command(SYNTH_LOOPER_COMMAND_ADJUST_BARS, -SYNTH_LOOPER_DEFAULT_BARS);
    click();
    click();
    run(7000, 500); /* 1.79 beats */
    click();
    if (view().track_state[0] != SYNTH_LOOPER_TRACK_RECORDING) return 0;
    run(1024, 500);
    synth_looper_view_t v = view();
    return v.track_state[0] == SYNTH_LOOPER_TRACK_LOOPING && v.master_length_frames == 2 * BEAT;
}

int32_t host_vector_too_short_take_is_dropped(void)
{
    setup();
    command(SYNTH_LOOPER_COMMAND_ADJUST_BARS, -SYNTH_LOOPER_DEFAULT_BARS);
    click();
    click();
    run(BLOCK, 500); /* 32 ms */
    click();
    synth_looper_view_t v = view();
    return v.track_state[0] == SYNTH_LOOPER_TRACK_EMPTY && v.message_code == SYNTH_LOOPER_MESSAGE_TOO_SHORT;
}

int32_t host_vector_layer_waits_for_the_loop_and_ends_at_it(void)
{
    record_four_bar_loop(1000);
    click(); /* track 2 waiting */
    click(); /* armed: waits for the loop point */
    if (view().message_code != SYNTH_LOOPER_MESSAGE_SYNC_WAIT) return 0;
    for (int i = 0; i < 400 && view().track_state[1] != SYNTH_LOOPER_TRACK_RECORDING; ++i) {
        run(BLOCK, 0);
    }
    if (view().track_state[1] != SYNTH_LOOPER_TRACK_RECORDING) return 0;
    click(); /* early stop */
    if (view().message_code != SYNTH_LOOPER_MESSAGE_ENDS_AT_LOOP) return 0;
    run(4 * BAR, 0);
    synth_looper_view_t v = view();
    return v.track_state[1] == SYNTH_LOOPER_TRACK_LOOPING && v.track_length_frames[1] == v.master_length_frames;
}

int32_t host_vector_resume_rejoins_the_grid(void)
{
    record_four_bar_loop(1000);
    command(SYNTH_LOOPER_COMMAND_TOGGLE_PAUSE, 0);
    /* Not while the take still finishes its delayed loop body. */
    if (view().paused || view().message_code != SYNTH_LOOPER_MESSAGE_RECORDING) return 0;
    run(BAR, 0);
    command(SYNTH_LOOPER_COMMAND_TOGGLE_PAUSE, 0);
    if (!view().paused) return 0;
    run(10000, 0);
    command(SYNTH_LOOPER_COMMAND_TOGGLE_PAUSE, 0);
    synth_looper_view_t v = view();
    return !v.paused &&
           v.track_position_frames[0] == (uint32_t)((v.global_frame - v.master_anchor_frame) % v.master_length_frames);
}

int32_t host_vector_mute_and_solo_silence_playback(void)
{
    record_four_bar_loop(1000);
    run(2 * BAR, 0); /* the take finishes its delayed body */
    if (run(BLOCK, 0) == 0) return 0;
    command(SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_MUTE, 0); /* track 1 (index 0) */
    if (run(BLOCK, 0) != 0) return 0;
    command(SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_MUTE, 0);
    synth_looper_command_t solo = {.type = SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_SOLO, .track = 1};
    synth_looper_core_apply(&core, &solo);
    return run(BLOCK, 0) == 0;
}

int32_t host_vector_recording_over_a_beat_starts_on_its_bar(void)
{
    setup();
    synth_looper_command_t grid = {.type = SYNTH_LOOPER_COMMAND_SET_BEAT_GRID, .value = 1, .bpm = 120, .frame = 1000};
    synth_looper_core_apply(&core, &grid);
    click();
    click(); /* count-in ends at 16000; the beat's next bar line is 17000 */
    return view().record_start_frame == BAR + 1000;
}

int32_t host_vector_metronome_clicks_without_loops(void)
{
    setup();
    command(SYNTH_LOOPER_COMMAND_TOGGLE_METRONOME, 0);
    return run(BLOCK, 0) != 0;
}

/* Halving the tempo half a beat into the count-in: the remaining count-in
 * stretches like the click's phase (the take starts on its downbeat) and the
 * four bars are measured at the new tempo. */
int32_t host_vector_tempo_change_during_count_in_sets_the_bar(void)
{
    setup();
    click(); /* waiting */
    click(); /* armed at 120 BPM */
    run(BEAT / 2, 0);
    synth_looper_command_t tempo = {.type = SYNTH_LOOPER_COMMAND_SET_METRONOME_BPM, .bpm = 60};
    synth_looper_core_apply(&core, &tempo);
    run(2 * BAR + 4 * 2 * BAR + BLOCK, 1000);
    synth_looper_view_t v = view();
    uint64_t tempo_frame = 2048; /* BEAT / 2, in whole blocks */
    uint64_t start = tempo_frame + (BAR - tempo_frame) * 2;
    return v.track_state[0] == SYNTH_LOOPER_TRACK_LOOPING && v.master_length_frames == 4 * 2 * BAR &&
           v.master_anchor_frame == start;
}

int main(void)
{
    CHECK_VECTOR(host_vector_first_loop_is_four_bars_after_count_in, 1);
    CHECK_VECTOR(host_vector_free_length_snaps_down_to_a_beat, 1);
    CHECK_VECTOR(host_vector_free_length_snaps_up_and_keeps_recording, 1);
    CHECK_VECTOR(host_vector_too_short_take_is_dropped, 1);
    CHECK_VECTOR(host_vector_layer_waits_for_the_loop_and_ends_at_it, 1);
    CHECK_VECTOR(host_vector_resume_rejoins_the_grid, 1);
    CHECK_VECTOR(host_vector_mute_and_solo_silence_playback, 1);
    CHECK_VECTOR(host_vector_recording_over_a_beat_starts_on_its_bar, 1);
    CHECK_VECTOR(host_vector_metronome_clicks_without_loops, 1);
    CHECK_VECTOR(host_vector_tempo_change_during_count_in_sets_the_bar, 1);
    return 0;
}
