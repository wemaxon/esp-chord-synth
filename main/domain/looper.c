#include "domain/looper.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "domain/numeric.h"
#include "domain/timing.h"

static const uint8_t TRACK_DEFAULT_VOLUME_PERCENT = 100;
static const uint32_t MIN_RECORD_MS = 120;
/* Fixed record latency compensation: ~46 ms of I2S output buffering (8 x 256
 * frames) before the player hears the click, plus ~45 ms from button press to
 * sound (25 ms debounce, 20 ms control scan and app loop). Must exceed SEAM. */
static const uint32_t RECORD_LATENCY_MS = 90;
/* Loop-end crossfade into the pre-roll; keeps the wrap click-free. */
static const uint32_t SEAM_MS = 50;
static const uint8_t NO_TRACK = UINT8_MAX;

static uint32_t ms_to_frames(const synth_looper_core_t *core, uint32_t ms)
{
    return (uint32_t)(((uint64_t)ms * core->sample_rate_hz) / 1000ULL);
}

static uint8_t track_bit(uint8_t track)
{
    return (uint8_t)(1U << track);
}

static void set_message(synth_looper_core_t *core, synth_looper_message_code_t code, uint8_t arg0, uint8_t arg1)
{
    core->message_code = code;
    core->message_arg0 = arg0;
    core->message_arg1 = arg1;
}

static bool has_any_loop(const synth_looper_core_t *core)
{
    for (uint8_t i = 0; i < SYNTH_LOOPER_TRACK_COUNT; ++i) {
        if (core->tracks[i].state == SYNTH_LOOPER_TRACK_LOOPING) {
            return true;
        }
    }
    return false;
}

/* The record click runs while a track records and during a bar-mode count-in. */
static bool record_metronome_should_run(const synth_looper_core_t *core)
{
    for (uint8_t i = 0; i < SYNTH_LOOPER_TRACK_COUNT; ++i) {
        const synth_looper_track_t *track = &core->tracks[i];
        if (track->state == SYNTH_LOOPER_TRACK_RECORDING ||
            (track->state == SYNTH_LOOPER_TRACK_WAITING && track->record_armed && !track->sync_to_master &&
             track->count_in_beat_frames > 0)) {
            return true;
        }
    }
    return false;
}

static void clear_track(synth_looper_core_t *core, uint8_t track)
{
    if (core->take_track == track) {
        synth_looper_take_abort(&core->take);
        core->take_track = NO_TRACK;
    }
    synth_looper_track_reset(&core->tracks[track], TRACK_DEFAULT_VOLUME_PERCENT);
    core->mute_mask &= (uint8_t)~track_bit(track);
    core->solo_mask &= (uint8_t)~track_bit(track);
}

static void clear_all(synth_looper_core_t *core)
{
    for (uint8_t i = 0; i < SYNTH_LOOPER_TRACK_COUNT; ++i) {
        clear_track(core, i);
    }
    core->master_length_frames = 0;
    core->paused = false;
    core->current_track = 0;
    synth_metronome_set_enabled(&core->record_metronome, false, core->bpm, core->global_frame);
    set_message(core, SYNTH_LOOPER_MESSAGE_CLEARED, 0, 0);
}

static uint8_t next_empty_track(const synth_looper_core_t *core, uint8_t from_track)
{
    for (uint8_t offset = 1; offset <= SYNTH_LOOPER_TRACK_COUNT; ++offset) {
        uint8_t track = (uint8_t)((from_track + offset) % SYNTH_LOOPER_TRACK_COUNT);
        if (core->tracks[track].state == SYNTH_LOOPER_TRACK_EMPTY) {
            return track;
        }
    }
    return from_track;
}

static bool track_is_audible(const synth_looper_core_t *core, uint8_t track)
{
    uint8_t bit = track_bit(track);
    if (core->solo_mask != 0) {
        return (core->solo_mask & bit) != 0;
    }
    return (core->mute_mask & bit) == 0;
}

/* First line of the beat grid (every sixteenths_per_line steps from its
 * anchor) at or after earliest; uses the drum transport's rational timing. */
static uint64_t next_beat_grid_line(const synth_looper_core_t *core, uint64_t earliest, uint32_t sixteenths_per_line)
{
    uint64_t anchor = core->beat_anchor_frame;
    if (earliest <= anchor) {
        return anchor;
    }
    uint64_t line_frames = synth_transport_step_offset(core->sample_rate_hz, core->bpm, sixteenths_per_line, 4);
    if (line_frames == 0) {
        return earliest;
    }
    /* line_frames is rounded down; settle on the exact line in both directions. */
    uint32_t line = (uint32_t)((earliest - anchor) / line_frames);
    while (line > 0 &&
           anchor + synth_transport_step_offset(core->sample_rate_hz, core->bpm, (line - 1U) * sixteenths_per_line, 4) >=
               earliest) {
        --line;
    }
    while (anchor + synth_transport_step_offset(core->sample_rate_hz, core->bpm, line * sixteenths_per_line, 4) <
           earliest) {
        ++line;
    }
    return anchor + synth_transport_step_offset(core->sample_rate_hz, core->bpm, line * sixteenths_per_line, 4);
}

/* Starts recording at grid frame `frame`: the take begins at loop position 0. */
static void start_recording(synth_looper_core_t *core, uint8_t track, uint32_t target_frames, uint64_t frame)
{
    synth_looper_track_start_recording(&core->tracks[track], target_frames);
    synth_looper_take_begin(&core->take, core->tracks[track].samples, core->capacity_frames, target_frames);
    core->take_track = track;
    core->take_anchor_frame = frame;
    if (core->record_metronome_enabled && !synth_metronome_is_enabled(&core->record_metronome)) {
        synth_metronome_set_enabled(&core->record_metronome, true, core->bpm, frame);
    }
    set_message(core, SYNTH_LOOPER_MESSAGE_RECORDING, 0, 0);
}

/* The first loop is whole bars in bar mode and whole beats in free length. */
static uint32_t length_unit_frames(const synth_looper_core_t *core)
{
    if (core->bar_count > 0) {
        return synth_transport_bar_span(core->sample_rate_hz, core->bpm, 1);
    }
    return synth_metronome_beat_frames(core->sample_rate_hz, core->bpm);
}

static void set_take_length(synth_looper_core_t *core, uint8_t track, uint32_t length)
{
    if (core->take_track == track &&
        synth_looper_take_set_length(&core->take, length) == SYNTH_LOOPER_TAKE_DONE) {
        core->take_track = NO_TRACK;
    }
}

/* Grid side of a finished recording: the track starts looping now, at
 * play_position; the take may still be completing the delayed loop body. */
static void complete_track(synth_looper_core_t *core, uint8_t track, uint32_t length, uint32_t play_position)
{
    synth_looper_track_t *slot = &core->tracks[track];
    synth_looper_track_finish_recording(slot, length);
    slot->play_position = play_position % length;
    synth_metronome_set_enabled(&core->record_metronome, false, core->bpm, core->global_frame);
    if (core->master_length_frames == 0) {
        core->master_length_frames = length;
        core->master_anchor_frame = core->take_anchor_frame;
    }
    set_message(core, SYNTH_LOOPER_MESSAGE_PLAYING, 0, 0);
    core->current_track = next_empty_track(core, track);
}

/* The grid reached the target, or an open take filled the buffer. */
static void close_recording_at_grid(synth_looper_core_t *core, uint8_t track)
{
    synth_looper_track_t *slot = &core->tracks[track];
    uint32_t elapsed = slot->record_position;
    uint32_t length = slot->target_record_frames;
    if (length == 0) {
        length = synth_looper_take_snap_length(elapsed, length_unit_frames(core), core->capacity_frames);
    }
    set_take_length(core, track, length);
    complete_track(core, track, length, elapsed - length);
}

/* Stop click. Layers always span exactly one loop, so they end at the loop
 * point. The first loop snaps to the nearest whole bar or beat: rounding up
 * keeps recording to that point, rounding down starts the loop at once. */
static void stop_recording_by_click(synth_looper_core_t *core, uint8_t track)
{
    synth_looper_track_t *slot = &core->tracks[track];
    if (core->master_length_frames > 0) {
        set_message(core, SYNTH_LOOPER_MESSAGE_ENDS_AT_LOOP, 0, 0);
        return;
    }
    uint32_t elapsed = slot->record_position;
    if (elapsed < ms_to_frames(core, MIN_RECORD_MS)) {
        clear_track(core, track);
        set_message(core, SYNTH_LOOPER_MESSAGE_TOO_SHORT, 0, 0);
        return;
    }
    uint32_t length = synth_looper_take_snap_length(elapsed, length_unit_frames(core), core->capacity_frames);
    set_take_length(core, track, length);
    if (length > elapsed) {
        slot->target_record_frames = length;
        return;
    }
    complete_track(core, track, length, elapsed - length);
}

static void arm_waiting_track(synth_looper_core_t *core, uint8_t track)
{
    synth_looper_track_t *slot = &core->tracks[track];

    if (core->master_length_frames > 0 && track != 0) {
        slot->record_armed = true;
        slot->sync_to_master = true;
        slot->record_start_frame = 0;
        slot->target_record_frames = core->master_length_frames;
        slot->count_in_beat_frames = 0;
        set_message(core, SYNTH_LOOPER_MESSAGE_SYNC_WAIT, 0, 0);
        return;
    }

    if (core->bar_count > 0) {
        uint32_t target_frames = synth_transport_bar_span(core->sample_rate_hz, core->bpm, core->bar_count);
        if (target_frames > core->capacity_frames) {
            target_frames = core->capacity_frames;
        }
        slot->record_armed = true;
        slot->sync_to_master = false;
        uint32_t beat_frames = synth_metronome_beat_frames(core->sample_rate_hz, core->bpm);
        uint64_t count_in_length = (uint64_t)beat_frames * 4ULL;
        slot->count_in_beat_frames = beat_frames;
        slot->record_start_frame = core->global_frame + count_in_length;
        if (core->beat_grid_valid) {
            /* A full count-in, then the beat's next bar line. */
            slot->record_start_frame = next_beat_grid_line(core, slot->record_start_frame, 16U);
        }
        slot->target_record_frames = target_frames;
        if (core->record_metronome_enabled) {
            synth_metronome_set_enabled(&core->record_metronome, true, core->bpm,
                                        slot->record_start_frame - count_in_length);
        }
        set_message(core, SYNTH_LOOPER_MESSAGE_COUNT_IN, 0, 0);
        return;
    }

    if (core->beat_grid_valid) {
        /* Free length over a running beat starts on its next beat. */
        slot->record_armed = true;
        slot->sync_to_master = false;
        slot->count_in_beat_frames = 0;
        slot->target_record_frames = 0;
        slot->record_start_frame = next_beat_grid_line(core, core->global_frame, 4U);
        set_message(core, SYNTH_LOOPER_MESSAGE_SYNC_WAIT, 0, 0);
        return;
    }

    start_recording(core, track, 0, core->global_frame);
}

/* A tempo change during a bar-mode count-in: the rest of the count-in is
 * rescaled like the record metronome's phase, so the take still starts on
 * its downbeat, and the loop length becomes bar_count bars at the new tempo.
 * A take that is already recording keeps its length. */
static void retime_count_in(synth_looper_core_t *core)
{
    uint32_t beat_frames = synth_metronome_beat_frames(core->sample_rate_hz, core->bpm);
    for (uint8_t i = 0; i < SYNTH_LOOPER_TRACK_COUNT; ++i) {
        synth_looper_track_t *slot = &core->tracks[i];
        if (slot->state != SYNTH_LOOPER_TRACK_WAITING || !slot->record_armed || slot->sync_to_master ||
            slot->count_in_beat_frames == 0 || slot->record_start_frame <= core->global_frame) {
            continue;
        }
        uint64_t remaining = slot->record_start_frame - core->global_frame;
        slot->record_start_frame = core->global_frame + remaining * beat_frames / slot->count_in_beat_frames;
        if (core->beat_grid_valid) {
            slot->record_start_frame = next_beat_grid_line(core, slot->record_start_frame, 16U);
        }
        slot->count_in_beat_frames = beat_frames;
        uint32_t target_frames = synth_transport_bar_span(core->sample_rate_hz, core->bpm, core->bar_count);
        slot->target_record_frames = target_frames > core->capacity_frames ? core->capacity_frames : target_frames;
    }
}

static bool track_should_start(const synth_looper_track_t *track, uint64_t frame, bool master_cycle_start)
{
    if (track->state != SYNTH_LOOPER_TRACK_WAITING || !track->record_armed) {
        return false;
    }
    if (track->sync_to_master) {
        return master_cycle_start;
    }
    return frame >= track->record_start_frame;
}

/* Takes record the synth bus in mono (no drums, no loop playback). */
static int16_t live_mono_sample(const int16_t *block, uint32_t frame, uint8_t channels)
{
    uint32_t sample_index = frame * channels;
    int32_t mono = block[sample_index];
    if (channels > 1) {
        mono = (mono + block[sample_index + 1]) / 2;
    }
    return synth_looper_dsp_encode_sample(mono);
}

void synth_looper_core_init(synth_looper_core_t *core,
                            uint32_t sample_rate_hz,
                            int16_t *buffers[SYNTH_LOOPER_TRACK_COUNT],
                            uint32_t capacity_frames)
{
    memset(core, 0, sizeof(*core));
    core->sample_rate_hz = sample_rate_hz;
    core->capacity_frames = capacity_frames;
    core->bar_count = SYNTH_LOOPER_DEFAULT_BARS;
    core->bpm = 120;
    core->take_track = NO_TRACK;
    for (uint8_t i = 0; i < SYNTH_LOOPER_TRACK_COUNT; ++i) {
        core->tracks[i].samples = buffers[i];
    }
    synth_looper_take_init(&core->take, ms_to_frames(core, RECORD_LATENCY_MS), ms_to_frames(core, SEAM_MS));
    synth_metronome_init(&core->global_metronome, sample_rate_hz);
    synth_metronome_init(&core->record_metronome, sample_rate_hz);
    clear_all(core);
    set_message(core, SYNTH_LOOPER_MESSAGE_EMPTY, 0, 0);
}

static void apply_click(synth_looper_core_t *core)
{
    synth_looper_track_t *slot = &core->tracks[core->current_track];
    switch (slot->state) {
    case SYNTH_LOOPER_TRACK_EMPTY:
        synth_looper_track_reset(slot, slot->volume_percent);
        slot->state = SYNTH_LOOPER_TRACK_WAITING;
        set_message(core, SYNTH_LOOPER_MESSAGE_WAITING, 0, 0);
        break;
    case SYNTH_LOOPER_TRACK_WAITING:
        arm_waiting_track(core, core->current_track);
        break;
    case SYNTH_LOOPER_TRACK_RECORDING:
        stop_recording_by_click(core, core->current_track);
        break;
    case SYNTH_LOOPER_TRACK_LOOPING:
        if (core->current_track == 0) {
            clear_all(core);
        } else {
            slot->state = SYNTH_LOOPER_TRACK_OFF;
            slot->play_position = 0;
            set_message(core, SYNTH_LOOPER_MESSAGE_OFF, 0, 0);
        }
        break;
    case SYNTH_LOOPER_TRACK_OFF:
        if (core->current_track == 0) {
            clear_all(core);
        } else {
            clear_track(core, core->current_track);
            set_message(core, SYNTH_LOOPER_MESSAGE_CLEARED, 0, 0);
        }
        break;
    default:
        break;
    }
    if (!has_any_loop(core)) {
        core->paused = false;
    }
}

static void toggle_pause(synth_looper_core_t *core)
{
    if (synth_looper_take_active(&core->take)) {
        /* A take finishes its delayed body in real time; pausing would
         * splice later audio into the loop end. */
        set_message(core, SYNTH_LOOPER_MESSAGE_RECORDING, 0, 0);
        return;
    }
    if (!has_any_loop(core)) {
        core->paused = false;
        set_message(core, SYNTH_LOOPER_MESSAGE_NO_LOOP, 0, 0);
        return;
    }
    core->paused = !core->paused;
    if (!core->paused && core->master_length_frames > 0 && core->global_frame >= core->master_anchor_frame) {
        /* Rejoin the shared grid (the live beat keeps running while loops
         * are paused): every full-length loop resumes where it would be. */
        uint32_t position = (uint32_t)((core->global_frame - core->master_anchor_frame) % core->master_length_frames);
        for (uint8_t i = 0; i < SYNTH_LOOPER_TRACK_COUNT; ++i) {
            synth_looper_track_t *slot = &core->tracks[i];
            if (slot->state == SYNTH_LOOPER_TRACK_LOOPING && slot->length_frames == core->master_length_frames) {
                slot->play_position = position;
            }
        }
    }
    set_message(core, core->paused ? SYNTH_LOOPER_MESSAGE_PAUSED : SYNTH_LOOPER_MESSAGE_RESUMED, 0, 0);
}

void synth_looper_core_apply(synth_looper_core_t *core, const synth_looper_command_t *command)
{
    switch (command->type) {
    case SYNTH_LOOPER_COMMAND_CLICK:
        core->bpm = command->bpm;
        apply_click(core);
        break;
    case SYNTH_LOOPER_COMMAND_SELECT_TRACK: {
        core->current_track = (uint8_t)wrap_index((int)core->current_track, command->value, SYNTH_LOOPER_TRACK_COUNT);
        set_message(core, SYNTH_LOOPER_MESSAGE_TRACK, (uint8_t)(core->current_track + 1U), 0);
        break;
    }
    case SYNTH_LOOPER_COMMAND_SET_TRACK_VOLUME: {
        uint8_t percent = command->value > 100 ? 100 : (uint8_t)command->value;
        core->current_track = command->track;
        if (core->tracks[command->track].volume_percent != percent) {
            core->tracks[command->track].volume_percent = percent;
            set_message(core, SYNTH_LOOPER_MESSAGE_TRACK_VOLUME, (uint8_t)(command->track + 1U), percent);
        }
        break;
    }
    case SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_MUTE: {
        uint8_t bit = track_bit(command->track);
        core->current_track = command->track;
        core->mute_mask ^= bit;
        set_message(core,
                    (core->mute_mask & bit) != 0 ? SYNTH_LOOPER_MESSAGE_TRACK_MUTE : SYNTH_LOOPER_MESSAGE_TRACK_ON,
                    (uint8_t)(command->track + 1U), 0);
        break;
    }
    case SYNTH_LOOPER_COMMAND_TOGGLE_TRACK_SOLO: {
        uint8_t bit = track_bit(command->track);
        core->current_track = command->track;
        core->solo_mask ^= bit;
        set_message(core,
                    (core->solo_mask & bit) != 0 ? SYNTH_LOOPER_MESSAGE_TRACK_SOLO_ON
                                                 : SYNTH_LOOPER_MESSAGE_TRACK_SOLO_OFF,
                    (uint8_t)(command->track + 1U), 0);
        break;
    }
    case SYNTH_LOOPER_COMMAND_TOGGLE_METRONOME: {
        core->bpm = command->bpm;
        bool enabled = synth_metronome_toggle(&core->global_metronome, core->bpm, core->global_frame);
        set_message(core, enabled ? SYNTH_LOOPER_MESSAGE_METRONOME_ON : SYNTH_LOOPER_MESSAGE_METRONOME_OFF, 0, 0);
        break;
    }
    case SYNTH_LOOPER_COMMAND_TOGGLE_RECORD_METRONOME:
        core->bpm = command->bpm;
        core->record_metronome_enabled = !core->record_metronome_enabled;
        if (!core->record_metronome_enabled) {
            synth_metronome_set_enabled(&core->record_metronome, false, core->bpm, core->global_frame);
        } else if (record_metronome_should_run(core)) {
            synth_metronome_set_enabled(&core->record_metronome, true, core->bpm, core->global_frame);
        } else {
            synth_metronome_set_timing(&core->record_metronome, core->bpm, core->global_frame);
        }
        set_message(core,
                    core->record_metronome_enabled ? SYNTH_LOOPER_MESSAGE_RECORD_METRONOME_ON
                                                   : SYNTH_LOOPER_MESSAGE_RECORD_METRONOME_OFF,
                    0, 0);
        break;
    case SYNTH_LOOPER_COMMAND_SET_METRONOME_BPM:
        core->bpm = command->bpm;
        retime_count_in(core);
        if (synth_metronome_is_enabled(&core->global_metronome)) {
            synth_metronome_set_bpm_preserve_phase(&core->global_metronome, core->bpm, core->global_frame);
        }
        if (synth_metronome_is_enabled(&core->record_metronome)) {
            synth_metronome_set_bpm_preserve_phase(&core->record_metronome, core->bpm, core->global_frame);
        } else if (core->record_metronome_enabled) {
            synth_metronome_set_timing(&core->record_metronome, core->bpm, core->global_frame);
        }
        break;
    case SYNTH_LOOPER_COMMAND_ADJUST_BARS: {
        int value = (int)core->bar_count + command->value;
        if (value < 0) {
            value = 0;
        } else if (value > SYNTH_LOOPER_MAX_BARS) {
            value = SYNTH_LOOPER_MAX_BARS;
        }
        core->bar_count = (uint8_t)value;
        set_message(core, core->bar_count == 0 ? SYNTH_LOOPER_MESSAGE_FREE_LENGTH : SYNTH_LOOPER_MESSAGE_BARS,
                    core->bar_count, 0);
        break;
    }
    case SYNTH_LOOPER_COMMAND_TOGGLE_PAUSE:
        toggle_pause(core);
        break;
    case SYNTH_LOOPER_COMMAND_CLEAR_ALL:
        clear_all(core);
        break;
    case SYNTH_LOOPER_COMMAND_SET_BEAT_GRID:
        core->bpm = command->bpm;
        core->beat_grid_valid = command->value != 0;
        core->beat_anchor_frame = command->frame;
        break;
    default:
        break;
    }
}

static bool any_track_active(const synth_looper_core_t *core)
{
    for (uint8_t i = 0; i < SYNTH_LOOPER_TRACK_COUNT; ++i) {
        const synth_looper_track_t *track = &core->tracks[i];
        if (track->state == SYNTH_LOOPER_TRACK_RECORDING || track->state == SYNTH_LOOPER_TRACK_LOOPING ||
            (track->state == SYNTH_LOOPER_TRACK_WAITING && track->record_armed)) {
            return true;
        }
    }
    return false;
}

void synth_looper_core_process(synth_looper_core_t *core,
                               int16_t *block,
                               const int16_t *record_block,
                               uint32_t frames,
                               uint8_t channels)
{
    uint64_t block_start = core->global_frame;
    core->global_frame += frames;
    if (core->paused ||
        (!any_track_active(core) && !synth_metronome_is_enabled(&core->global_metronome) &&
         !synth_metronome_is_enabled(&core->record_metronome))) {
        return;
    }

    for (uint32_t frame = 0; frame < frames; ++frame) {
        uint64_t global_frame = block_start + frame;
        bool just_completed[SYNTH_LOOPER_TRACK_COUNT] = {0};
        bool master_cycle_start = core->master_length_frames > 0 &&
                                  core->tracks[0].state == SYNTH_LOOPER_TRACK_LOOPING &&
                                  core->tracks[0].play_position == 0;

        int32_t click_mix = synth_metronome_sample(&core->global_metronome, global_frame);
        if (!synth_metronome_is_enabled(&core->global_metronome)) {
            click_mix += synth_metronome_sample(&core->record_metronome, global_frame);
        }

        for (uint8_t track = 0; track < SYNTH_LOOPER_TRACK_COUNT; ++track) {
            if (track_should_start(&core->tracks[track], global_frame, master_cycle_start)) {
                start_recording(core, track, core->tracks[track].target_record_frames, global_frame);
            }
        }

        /* Audio goes through the take (latency-shifted, seam-folded); the
         * track's RECORDING state only advances the grid. */
        synth_looper_take_status_t take_status =
            synth_looper_take_capture(&core->take, live_mono_sample(record_block, frame, channels));
        if (take_status == SYNTH_LOOPER_TAKE_DONE) {
            core->take_track = NO_TRACK;
        } else if (take_status == SYNTH_LOOPER_TAKE_FULL && core->take_track < SYNTH_LOOPER_TRACK_COUNT) {
            set_take_length(core, core->take_track,
                            synth_looper_take_snap_length(core->capacity_frames, length_unit_frames(core),
                                                          core->capacity_frames));
        }

        for (uint8_t track = 0; track < SYNTH_LOOPER_TRACK_COUNT; ++track) {
            if (synth_looper_track_advance_recording(&core->tracks[track], core->capacity_frames)) {
                close_recording_at_grid(core, track);
                just_completed[track] = true;
            }
        }

        if (!record_metronome_should_run(core)) {
            synth_metronome_set_enabled(&core->record_metronome, false, core->bpm, global_frame);
        }

        int32_t loop_mix = 0;
        uint8_t active_playback_tracks = 0;
        for (uint8_t track = 0; track < SYNTH_LOOPER_TRACK_COUNT; ++track) {
            if (!just_completed[track] &&
                synth_looper_track_mix_playback(&core->tracks[track], track_is_audible(core, track), &loop_mix)) {
                ++active_playback_tracks;
            }
        }
        if (active_playback_tracks > 0) {
            loop_mix = synth_looper_dsp_apply_gain_q8(loop_mix, synth_looper_dsp_bus_gain_q8(active_playback_tracks));
        }
        loop_mix += click_mix;
        if (active_playback_tracks == 0 && click_mix == 0) {
            continue;
        }

        uint32_t sample_index = frame * channels;
        for (uint8_t channel = 0; channel < channels; ++channel) {
            block[sample_index + channel] = synth_looper_dsp_encode_sample(block[sample_index + channel] + loop_mix);
        }
    }
}

void synth_looper_core_view(const synth_looper_core_t *core, synth_looper_view_t *view)
{
    *view = (synth_looper_view_t){
        .global_frame = core->global_frame,
        .master_length_frames = core->master_length_frames,
        .master_anchor_frame = core->master_anchor_frame,
        .current_track = core->current_track,
        .bar_count = core->bar_count,
        .message_code = core->message_code,
        .message_arg0 = core->message_arg0,
        .message_arg1 = core->message_arg1,
        .paused = core->paused,
        .metronome_enabled = synth_metronome_is_enabled(&core->global_metronome),
        .record_metronome_enabled = core->record_metronome_enabled,
        .record_metronome_active = synth_metronome_is_enabled(&core->record_metronome),
        .mute_mask = core->mute_mask,
        .solo_mask = core->solo_mask,
    };
    for (uint8_t track = 0; track < SYNTH_LOOPER_TRACK_COUNT; ++track) {
        const synth_looper_track_t *slot = &core->tracks[track];
        view->track_state[track] = slot->state;
        view->track_length_frames[track] = slot->length_frames;
        view->track_position_frames[track] =
            slot->state == SYNTH_LOOPER_TRACK_RECORDING ? slot->record_position : slot->play_position;
        view->track_volume_percent[track] = slot->volume_percent;
    }

    const synth_looper_track_t *current = &core->tracks[core->current_track];
    view->target_record_frames = current->target_record_frames;
    view->record_start_frame = current->record_start_frame;
    view->count_in_beat_frames = current->count_in_beat_frames;
    view->current_track_armed = current->record_armed;
    view->waiting_for_sync = current->state == SYNTH_LOOPER_TRACK_WAITING && current->record_armed &&
                             current->sync_to_master;
}

static uint32_t frames_to_ms(uint32_t sample_rate_hz, uint32_t frames)
{
    if (sample_rate_hz == 0) {
        return 0;
    }
    return (uint32_t)(((uint64_t)frames * 1000ULL) / sample_rate_hz);
}

static uint32_t frames64_to_ms(uint32_t sample_rate_hz, uint64_t frames)
{
    if (sample_rate_hz == 0) {
        return 0;
    }
    uint64_t ms = (frames * 1000ULL) / sample_rate_hz;
    return ms > UINT32_MAX ? UINT32_MAX : (uint32_t)ms;
}

static void format_message(const synth_looper_view_t *view, char *message, size_t size)
{
    switch (view->message_code) {
    case SYNTH_LOOPER_MESSAGE_CLEARED:
        snprintf(message, size, "%s", "CLEARED");
        break;
    case SYNTH_LOOPER_MESSAGE_WAITING:
        snprintf(message, size, "%s", "WAITING");
        break;
    case SYNTH_LOOPER_MESSAGE_SYNC_WAIT:
        snprintf(message, size, "%s", "SYNC WAIT");
        break;
    case SYNTH_LOOPER_MESSAGE_COUNT_IN:
        snprintf(message, size, "%s", "COUNT IN");
        break;
    case SYNTH_LOOPER_MESSAGE_RECORDING:
        snprintf(message, size, "%s", "REC");
        break;
    case SYNTH_LOOPER_MESSAGE_PLAYING:
        snprintf(message, size, "%s", "PLAY");
        break;
    case SYNTH_LOOPER_MESSAGE_TOO_SHORT:
        snprintf(message, size, "%s", "TOO SHORT");
        break;
    case SYNTH_LOOPER_MESSAGE_OFF:
        snprintf(message, size, "%s", "OFF");
        break;
    case SYNTH_LOOPER_MESSAGE_TRACK:
        snprintf(message, size, "TRACK %u", (unsigned)view->message_arg0);
        break;
    case SYNTH_LOOPER_MESSAGE_TRACK_VOLUME:
        snprintf(message,
                 size,
                 "T%u VOL %u",
                 (unsigned)view->message_arg0,
                 (unsigned)view->message_arg1);
        break;
    case SYNTH_LOOPER_MESSAGE_TRACK_MUTE:
        snprintf(message, size, "T%u MUTE", (unsigned)view->message_arg0);
        break;
    case SYNTH_LOOPER_MESSAGE_TRACK_ON:
        snprintf(message, size, "T%u ON", (unsigned)view->message_arg0);
        break;
    case SYNTH_LOOPER_MESSAGE_TRACK_SOLO_ON:
        snprintf(message, size, "T%u SOLO ON", (unsigned)view->message_arg0);
        break;
    case SYNTH_LOOPER_MESSAGE_TRACK_SOLO_OFF:
        snprintf(message, size, "T%u SOLO OFF", (unsigned)view->message_arg0);
        break;
    case SYNTH_LOOPER_MESSAGE_METRONOME_ON:
        snprintf(message, size, "%s", "MET ON");
        break;
    case SYNTH_LOOPER_MESSAGE_METRONOME_OFF:
        snprintf(message, size, "%s", "MET OFF");
        break;
    case SYNTH_LOOPER_MESSAGE_RECORD_METRONOME_ON:
        snprintf(message, size, "%s", "REC MET ON");
        break;
    case SYNTH_LOOPER_MESSAGE_RECORD_METRONOME_OFF:
        snprintf(message, size, "%s", "REC MET OFF");
        break;
    case SYNTH_LOOPER_MESSAGE_FREE_LENGTH:
        snprintf(message, size, "%s", "FREE LENGTH");
        break;
    case SYNTH_LOOPER_MESSAGE_BARS:
        snprintf(message, size, "%u BARS", (unsigned)view->message_arg0);
        break;
    case SYNTH_LOOPER_MESSAGE_PAUSED:
        snprintf(message, size, "%s", "PAUSED");
        break;
    case SYNTH_LOOPER_MESSAGE_RESUMED:
        snprintf(message, size, "%s", "PLAYING");
        break;
    case SYNTH_LOOPER_MESSAGE_NO_LOOP:
        snprintf(message, size, "%s", "NO LOOP");
        break;
    case SYNTH_LOOPER_MESSAGE_ENDS_AT_LOOP:
        snprintf(message, size, "%s", "ENDS AT LOOP");
        break;
    case SYNTH_LOOPER_MESSAGE_EMPTY:
    default:
        snprintf(message, size, "%s", "EMPTY");
        break;
    }
}

void synth_looper_view_to_snapshot(uint32_t sample_rate_hz,
                                   const synth_looper_view_t *view,
                                   synth_looper_snapshot_t *snapshot)
{
    memset(snapshot, 0, sizeof(*snapshot));
    for (uint8_t track = 0; track < SYNTH_LOOPER_TRACK_COUNT; ++track) {
        snapshot->track_state[track] = view->track_state[track];
        snapshot->track_ms[track] = frames_to_ms(sample_rate_hz, view->track_length_frames[track]);
        snapshot->track_position_ms[track] = frames_to_ms(sample_rate_hz, view->track_position_frames[track]);
        snapshot->track_volume_percent[track] = view->track_volume_percent[track];
        snapshot->track_muted[track] = (view->mute_mask & (uint8_t)(1U << track)) != 0;
        snapshot->track_soloed[track] = (view->solo_mask & (uint8_t)(1U << track)) != 0;
        if (view->track_state[track] == SYNTH_LOOPER_TRACK_RECORDING) {
            snapshot->track_ms[track] = snapshot->track_position_ms[track];
        }
    }
    snapshot->current_track = view->current_track;
    snapshot->page = view->current_track / SYNTH_LOOPER_TRACKS_PER_PAGE;
    snapshot->bar_count = view->bar_count;
    snapshot->paused = view->paused;
    snapshot->metronome_enabled = view->metronome_enabled;
    snapshot->record_metronome_enabled = view->record_metronome_enabled;
    snapshot->record_metronome_active = view->record_metronome_active;
    snapshot->solo_active = view->solo_mask != 0;
    snapshot->master_ms = frames_to_ms(sample_rate_hz, view->master_length_frames);
    snapshot->max_seconds = SYNTH_LOOPER_MAX_SECONDS;
    snapshot->current_track_armed = view->current_track_armed;
    snapshot->waiting_for_sync = view->waiting_for_sync;

    uint8_t current_track = view->current_track;
    synth_looper_track_state_t current_state = view->track_state[current_track];
    if (current_state == SYNTH_LOOPER_TRACK_WAITING && view->current_track_armed) {
        if (view->waiting_for_sync && view->master_length_frames > 0) {
            uint32_t master_position = view->track_position_frames[0];
            if (master_position >= view->master_length_frames) {
                master_position = 0;
            }
            uint32_t wait_frames = master_position == 0 ?
                0 : view->master_length_frames - master_position;
            snapshot->progress_ms = frames_to_ms(sample_rate_hz, master_position);
            snapshot->progress_total_ms = frames_to_ms(sample_rate_hz, view->master_length_frames);
            snapshot->wait_ms = frames_to_ms(sample_rate_hz, wait_frames);
        } else if (view->record_start_frame > view->global_frame) {
            uint64_t wait_frames = view->record_start_frame - view->global_frame;
            uint64_t total_wait_frames = (uint64_t)view->count_in_beat_frames * 4ULL;
            snapshot->wait_ms = frames64_to_ms(sample_rate_hz, wait_frames);
            snapshot->progress_total_ms = frames64_to_ms(sample_rate_hz, total_wait_frames);
            if (total_wait_frames > wait_frames) {
                snapshot->progress_ms = frames64_to_ms(sample_rate_hz, total_wait_frames - wait_frames);
            }
        }
    } else if (current_state == SYNTH_LOOPER_TRACK_RECORDING) {
        snapshot->progress_ms = frames_to_ms(sample_rate_hz, view->track_position_frames[current_track]);
        if (view->target_record_frames > 0) {
            snapshot->progress_total_ms = frames_to_ms(sample_rate_hz, view->target_record_frames);
        }
    } else if (current_state == SYNTH_LOOPER_TRACK_LOOPING &&
               view->track_length_frames[current_track] > 0) {
        snapshot->progress_ms = frames_to_ms(sample_rate_hz, view->track_position_frames[current_track]);
        snapshot->progress_total_ms = frames_to_ms(sample_rate_hz, view->track_length_frames[current_track]);
    }
    format_message(view, snapshot->message, sizeof(snapshot->message));
}

const char *synth_looper_track_state_short_name(synth_looper_track_state_t state)
{
    switch (state) {
    case SYNTH_LOOPER_TRACK_EMPTY:
        return "-";
    case SYNTH_LOOPER_TRACK_WAITING:
        return "WAIT";
    case SYNTH_LOOPER_TRACK_RECORDING:
        return "REC";
    case SYNTH_LOOPER_TRACK_LOOPING:
        return "PLAY";
    case SYNTH_LOOPER_TRACK_OFF:
        return "OFF";
    default:
        return "?";
    }
}
