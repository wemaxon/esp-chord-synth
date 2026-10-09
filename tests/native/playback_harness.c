#include "test_check.h"
#include <stdint.h>

#include "domain/play.h"

/* The strum, arpeggio and repeat clocks of domain/play: which engine action
 * each tick asks for, and how a played or failed action moves the clock. */

static synth_chord_t chord_of(uint8_t a, uint8_t b, uint8_t c)
{
    synth_chord_t chord = {.note_count = 3, .notes = {a, b, c}};
    return chord;
}

int32_t host_vector_playback_strum_release(void)
{
    synth_play_state_t play = SYNTH_PLAY_STATE_INITIALIZER;
    synth_chord_t chord = chord_of(60, 64, 67);
    synth_play_start_strum(&play, 0, &chord, 100);
    synth_play_action_t action = synth_play_strum_tick(&play, 1, 100);
    if (action.kind != SYNTH_PLAY_ACTION_VOICE_ON || action.voice != 0 || action.chord.notes[1] != 64) return 0;
    synth_play_strum_result(&play, true, 100);
    if (play.strum_voice_index != 1) return 0;
    if (synth_play_strum_tick(&play, 1, 100).kind != SYNTH_PLAY_ACTION_NONE) return 0; /* next voice not due */
    action = synth_play_strum_tick(&play, 0, 101); /* button released */
    return action.kind == SYNTH_PLAY_ACTION_CHORD_OFF && action.slot == 0 && !play.strum_active;
}

/* A voice the engine could not play (no further voice) ends the strum. */
int32_t host_vector_playback_strum_error(void)
{
    synth_play_state_t play = SYNTH_PLAY_STATE_INITIALIZER;
    synth_chord_t chord = chord_of(60, 64, 67);
    synth_play_start_strum(&play, 0, &chord, 100);
    synth_play_strum_tick(&play, 1, 100);
    synth_play_strum_result(&play, false, 100);
    return !play.strum_active && play.strum_voice_index == 0 &&
           synth_play_strum_tick(&play, 1, 200).kind == SYNTH_PLAY_ACTION_NONE;
}

/* The repeat gate works across the 32-bit millisecond wrap. */
int32_t host_vector_playback_repeat_wrap(void)
{
    synth_play_state_t play = SYNTH_PLAY_STATE_INITIALIZER;
    synth_chord_t held[SYNTH_CHORD_BUTTON_COUNT] = {chord_of(60, 64, 67)};
    uint32_t now = UINT32_MAX - 49;
    synth_play_queue_repeat_source(&play, 0, now);
    synth_play_action_t action = synth_play_repeat_tick(&play, 0, held, 120, now);
    if (action.kind != SYNTH_PLAY_ACTION_CHORD_ON || action.chord.notes[0] != 60) return 0;
    synth_play_repeat_played(&play, 120, now);
    if (play.repeat_next_ms != 75) return 0; /* half of a 250 ms eighth, wrapped */
    if (synth_play_repeat_tick(&play, 0, held, 120, 74).kind != SYNTH_PLAY_ACTION_NONE) return 0;
    action = synth_play_repeat_tick(&play, 0, held, 120, 75);
    return action.kind == SYNTH_PLAY_ACTION_CHORD_OFF && !play.repeat_gate_open && play.repeat_next_ms == 200;
}

/* A failed repeat chord is retried; releasing the buttons stops the repeat
 * and turns the chord off only if it was playing. */
int32_t host_vector_playback_repeat_retry_and_stop(void)
{
    synth_play_state_t play = SYNTH_PLAY_STATE_INITIALIZER;
    synth_chord_t held[SYNTH_CHORD_BUTTON_COUNT] = {[2] = chord_of(62, 65, 69)};
    synth_play_queue_repeat_source(&play, 2, 0);
    if (synth_play_repeat_tick(&play, 2, held, 120, 0).kind != SYNTH_PLAY_ACTION_CHORD_ON) return 0;
    /* not played: no synth_play_repeat_played, so the next tick asks again */
    if (synth_play_repeat_tick(&play, 2, held, 120, 1).kind != SYNTH_PLAY_ACTION_CHORD_ON) return 0;
    synth_play_repeat_played(&play, 120, 1);
    synth_play_action_t release = synth_play_repeat_tick(&play, SYNTH_PLAY_NO_SLOT, held, 120, 2);
    return release.kind == SYNTH_PLAY_ACTION_CHORD_OFF && release.slot == 2 &&
           synth_play_stop_repeat(&play).kind == SYNTH_PLAY_ACTION_NONE;
}

/* A late poll plays one step and schedules the next from now. */
int32_t host_vector_playback_arp_delayed_poll(void)
{
    synth_play_state_t play = SYNTH_PLAY_STATE_INITIALIZER;
    synth_chord_t chord = chord_of(60, 64, 67);
    synth_play_queue_arp_source(&play, 0, &chord, 100);
    synth_play_action_t action = synth_play_arp_tick(&play, 0, 100, 0);
    if (action.kind != SYNTH_PLAY_ACTION_CHORD_ON || action.chord.note_count != 1 || action.chord.notes[0] != 60) return 0;
    synth_play_arp_played(&play, 0, 120, 100);
    if (synth_play_arp_tick(&play, 0, 349, 0).kind != SYNTH_PLAY_ACTION_NONE) return 0;
    action = synth_play_arp_tick(&play, 0, 1000, 0);
    if (action.chord.notes[0] != 64) return 0;
    synth_play_arp_played(&play, 0, 120, 1000);
    return play.arp_step_index == 2 && play.arp_next_ms == 1250;
}

/* Moving to another button releases the previous one; Chord+Arp plays the
 * chord with the step note; releasing every button turns the arpeggio off. */
int32_t host_vector_playback_arp_slots_and_modes(void)
{
    synth_play_state_t play = SYNTH_PLAY_STATE_INITIALIZER;
    synth_chord_t c = chord_of(60, 64, 67), f = chord_of(65, 69, 72);
    synth_play_queue_arp_source(&play, 0, &c, 0);
    synth_play_queue_arp_source(&play, 3, &f, 0);
    synth_play_arp_tick(&play, 0, 0, 0);
    synth_play_arp_played(&play, 0, 120, 0);
    play.arp_chord_mode = SYNTH_ARP_CHORD_MODE_CHORD_ARP;
    synth_play_action_t action = synth_play_arp_tick(&play, 3, 250, 0);
    if (action.release_slot != 0 || action.slot != 3 || action.chord.note_count != 3) return 0;
    synth_play_arp_played(&play, 3, 120, 250);
    action = synth_play_arp_tick(&play, SYNTH_PLAY_NO_SLOT, 300, 0);
    return action.kind == SYNTH_PLAY_ACTION_CHORD_OFF && action.slot == 3 && !synth_play_arp_clock_active(&play);
}

int main(void)
{
    CHECK_VECTOR(host_vector_playback_strum_release, 1);
    CHECK_VECTOR(host_vector_playback_strum_error, 1);
    CHECK_VECTOR(host_vector_playback_repeat_wrap, 1);
    CHECK_VECTOR(host_vector_playback_repeat_retry_and_stop, 1);
    CHECK_VECTOR(host_vector_playback_arp_delayed_poll, 1);
    CHECK_VECTOR(host_vector_playback_arp_slots_and_modes, 1);
    return 0;
}
