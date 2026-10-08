
#include "app/internal.h"
#include "engine/engine.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "SYNTH_APP";

/* Browsing applies the sound after this pause, unless playback needs it now. */
static const uint32_t SOUND_BROWSE_APPLY_MS = 180;

static synth_envelope_t current_envelope(void)
{
    return synth_effects_envelope(&g_app.fx, g_app.mode == SYNTH_PLAY_MODE_REPEAT);
}

void app_apply_current_envelope(void)
{
    synth_envelope_t envelope = current_envelope();
    esp_err_t err = synth_amy_set_envelope(&envelope);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to apply envelope: %s", esp_err_to_name(err));
    }
}

void app_apply_current_envelope_if_modified(void)
{
    if (g_app.fx.adsr_modified) {
        app_apply_current_envelope();
    }
}

static uint16_t current_glide_ms(void)
{
    return synth_effects_glide_ms(&g_app.fx);
}

void app_apply_current_glide(void)
{
    esp_err_t err = synth_amy_set_portamento(current_glide_ms());
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to apply glide: %s", esp_err_to_name(err));
    }
}

void app_update_lfo(void)
{
    float pitch_semitones = 0.0f;
    if (!synth_lfo_pitch(&g_app.lfo, g_app.fx.lfo_level, app_now_ms(), &pitch_semitones)) {
        return;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_set_lfo_pitch(pitch_semitones));
}

void app_update_tremolo(void)
{
    float amount = 0.0f;
    if (!synth_tremolo_amount(&g_app.tremolo,
                              g_app.fx.tremolo_level,
                              app_current_bpm(),
                              app_now_ms(),
                              &amount)) {
        return;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_set_tremolo_amount(amount));
}

static bool sound_change_should_apply_immediately(void)
{
    return g_app.chords.held_mask != 0 ||
           g_app.play.strum_active ||
           g_app.drone_active ||
           synth_play_arp_clock_active(&g_app.play) ||
           synth_play_repeat_clock_active(&g_app.play);
}

static void apply_sound_to_engine(synth_sound_t sound)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_set_sound(sound));
    app_apply_current_envelope_if_modified();
    app_apply_current_glide();
}

void app_apply_sound_immediately(synth_sound_t sound)
{
    if (sound == SYNTH_SOUND_MIC_SAMPLE && !synth_amy_mic_sample_ready()) {
        app_set_status("MIC SAMPLE EMPTY");
        return;
    }
    synth_sound_selection_apply(&g_app.sound, sound);
    apply_sound_to_engine(sound);
}

static void schedule_sound_apply(synth_sound_t sound)
{
    synth_sound_selection_schedule(&g_app.sound,
                                   sound,
                                   app_now_ms(),
                                   SOUND_BROWSE_APPLY_MS);
}

void app_apply_pending_sound_now(void)
{
    if (!synth_sound_selection_has_pending(&g_app.sound)) {
        return;
    }

    app_apply_sound_immediately(synth_sound_selection_current(&g_app.sound));
}

void app_update_pending_sound(void)
{
    if (!synth_sound_selection_has_pending(&g_app.sound) || sound_change_should_apply_immediately()) {
        return;
    }

    if (!synth_sound_selection_due(&g_app.sound, app_now_ms())) {
        return;
    }

    app_apply_pending_sound_now();
    app_set_status("SOUND READY");
    app_update_ui();
}

void app_step_sound(int8_t steps)
{
    synth_sound_t current = synth_sound_selection_current(&g_app.sound);
    synth_sound_t next = synth_sound_step(current, steps);
    if (next == current) {
        return;
    }

    if (sound_change_should_apply_immediately()) {
        app_apply_sound_immediately(next);
        app_refresh_held_chords();
    } else {
        schedule_sound_apply(next);
    }
    app_set_status("SOUND CHANGED");
    app_update_ui();
}

void app_step_effect(int8_t steps)
{
    synth_effects_step_selected(&g_app.fx, steps);
    app_set_status("EFFECT SELECT");
    app_update_ui();
}

static void step_joystick_mode(void)
{
    g_app.joystick_mode = synth_joystick_mode_step(g_app.joystick_mode, 1);
    g_app.modifier = g_app.chords.held_mask != 0 ?
        synth_chord_modifier_from_joystick(g_app.joystick_mode, g_app.joystick_direction) :
        SYNTH_CHORD_MOD_NONE;
    ESP_LOGI(TAG, "joystick mode=%s", synth_joystick_mode_name(g_app.joystick_mode));
    app_set_status(synth_joystick_mode_name(g_app.joystick_mode));
    app_refresh_held_chords();
    app_update_ui();
}

static void step_bass_mode(void)
{
    g_app.bass_mode = synth_bass_mode_step(g_app.bass_mode, 1);

    if (g_app.bass_mode != SYNTH_BASS_MODE_SLASH) {
        g_app.slash_bass_slot = UINT8_MAX;
    }

    ESP_LOGI(TAG, "bass mode=%s", synth_bass_mode_name(g_app.bass_mode));
    app_set_status(synth_bass_mode_name(g_app.bass_mode));

    app_refresh_held_chords();
    app_update_ui();
}

static void step_scale(void)
{
    g_app.scale = synth_scale_step(g_app.scale, 1);
    synth_chord_pad_clear_voice_anchor(&g_app.chords);
    ESP_LOGI(TAG, "scale=%s", synth_scale_name(g_app.scale));
    app_set_status(synth_scale_name(g_app.scale));
    app_refresh_held_chords();
    app_update_ui();
}

static void toggle_voice_leading(void)
{
    g_app.voice_leading_enabled = !g_app.voice_leading_enabled;
    if (!g_app.voice_leading_enabled) {
        synth_chord_pad_clear_voice_anchor(&g_app.chords);
    }
    ESP_LOGI(TAG, "voice leading=%s", g_app.voice_leading_enabled ? "on" : "off");
    app_set_status(g_app.voice_leading_enabled ? "VOICE LEAD ON" : "VOICE LEAD OFF");
    app_refresh_held_chords();
    app_update_ui();
}

static void step_lfo_level(void)
{
    synth_effects_step_lfo_level(&g_app.fx);
    synth_modulation_reset(&g_app.lfo, app_now_ms());

    esp_err_t err = synth_amy_set_lfo_enabled(g_app.fx.enabled[SYNTH_SETTING_LFO]);
    if (err == ESP_OK) {
        err = synth_amy_set_lfo_pitch(0.0f);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to apply LFO: %s", esp_err_to_name(err));
    }

    ESP_LOGI(TAG,
             "lfo=%s level=%u depth=%.2f semitones",
             g_app.fx.enabled[SYNTH_SETTING_LFO] ? "on" : "off",
             g_app.fx.lfo_level,
             synth_lfo_depth_semitones(g_app.fx.lfo_level));
    app_set_status(g_app.fx.enabled[SYNTH_SETTING_LFO] ? "LFO ON" : "LFO OFF");
    app_update_ui();
}

static float delay_ms_for_level(uint8_t level)
{
    return synth_delay_ms_for_level(level, app_current_bpm());
}

void app_apply_delay_level(void)
{
    float delay_ms = delay_ms_for_level(g_app.fx.delay_level);
    bool enabled = g_app.fx.delay_level > 0;
    g_app.fx.enabled[SYNTH_SETTING_DELAY] = enabled;
    ESP_ERROR_CHECK_WITHOUT_ABORT(synth_amy_set_delay_enabled(enabled, delay_ms));
}

static void step_delay_level(void)
{
    synth_effects_step_delay_level(&g_app.fx);
    app_apply_delay_level();

    ESP_LOGI(TAG,
             "delay=%s level=%s time=%.1f ms",
             g_app.fx.enabled[SYNTH_SETTING_DELAY] ? "on" : "off",
             synth_delay_level_name(g_app.fx.delay_level),
             delay_ms_for_level(g_app.fx.delay_level));
    app_set_status(g_app.fx.enabled[SYNTH_SETTING_DELAY] ? "DELAY ON" : "DELAY OFF");
    app_update_ui();
}

static void step_tremolo_level(void)
{
    synth_effects_step_tremolo_level(&g_app.fx);
    synth_modulation_reset(&g_app.tremolo, app_now_ms());

    esp_err_t err = synth_amy_set_tremolo_enabled(g_app.fx.enabled[SYNTH_SETTING_TREMOLO]);
    if (err == ESP_OK) {
        err = synth_amy_set_tremolo_amount(0.0f);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to apply tremolo: %s", esp_err_to_name(err));
    }

    ESP_LOGI(TAG,
             "tremolo=%s level=%s rate=%.2f Hz",
             g_app.fx.enabled[SYNTH_SETTING_TREMOLO] ? "on" : "off",
             synth_tremolo_level_name(g_app.fx.tremolo_level),
             synth_tremolo_rate_hz(g_app.fx.tremolo_level, app_current_bpm()));
    app_set_status(g_app.fx.enabled[SYNTH_SETTING_TREMOLO] ? "TREM ON" : "TREM OFF");
    app_update_ui();
}

static void step_voice_level(void)
{
    synth_effects_step_voice_level(&g_app.fx);
    uint8_t voice_limit = synth_voice_limit(g_app.fx.voice_level);
    esp_err_t err = synth_amy_set_voice_limit(voice_limit);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to apply voice count: %s", esp_err_to_name(err));
    }

    ESP_LOGI(TAG,
             "voices=%s limit=%u",
             synth_voice_level_name(g_app.fx.voice_level),
             (unsigned)voice_limit);
    app_set_status("VOICES");
    app_refresh_held_chords();
    app_update_ui();
}

static void step_adsr_preset(void)
{
    synth_effects_step_adsr_preset(&g_app.fx);
    synth_envelope_t preset = synth_adsr_preset_envelope(g_app.fx.adsr_preset);
    const char *preset_name = synth_adsr_preset_name(g_app.fx.adsr_preset);
    app_apply_current_envelope();

    ESP_LOGI(TAG,
             "adsr=%s attack=%lu decay=%lu sustain=%.2f release=%lu",
             preset_name,
             (unsigned long)g_app.fx.attack_ms,
             (unsigned long)preset.decay_ms,
             preset.sustain_level,
             (unsigned long)g_app.fx.release_ms);
    app_set_status(preset_name);
    app_refresh_held_chords();
    app_update_ui();
}

static void step_glide_level(void)
{
    synth_effects_step_glide_level(&g_app.fx);
    app_apply_current_glide();

    ESP_LOGI(TAG,
             "glide=%s portamento=%ums",
             synth_glide_level_name(g_app.fx.glide_level),
             (unsigned)current_glide_ms());
    app_set_status(g_app.fx.glide_level == 0 ? "GLIDE OFF" : "GLIDE ON");
    app_update_ui();
}

void app_toggle_current_effect(void)
{
    synth_setting_t effect = synth_effects_selected(&g_app.fx);
    if (effect == SYNTH_SETTING_JOYSTICK) {
        step_joystick_mode();
        return;
    }
    if (effect == SYNTH_SETTING_VOICE_LEADING) {
        toggle_voice_leading();
        return;
    }
    if (effect == SYNTH_SETTING_BASS_MODE) {
        step_bass_mode();
        return;
    }
    if (effect == SYNTH_SETTING_VOICE_COUNT) {
        step_voice_level();
        return;
    }
    if (effect == SYNTH_SETTING_ADSR) {
        step_adsr_preset();
        return;
    }
    if (effect == SYNTH_SETTING_GLIDE) {
        step_glide_level();
        return;
    }
    if (effect == SYNTH_SETTING_SCALE) {
        step_scale();
        return;
    }
    if (effect == SYNTH_SETTING_LFO) {
        step_lfo_level();
        return;
    }
    if (effect == SYNTH_SETTING_DELAY) {
        step_delay_level();
        return;
    }
    if (effect == SYNTH_SETTING_TREMOLO) {
        step_tremolo_level();
        return;
    }

    synth_effects_toggle_enabled(&g_app.fx, effect);
    esp_err_t err = ESP_OK;
    switch (effect) {
    case SYNTH_SETTING_REVERB:
        err = synth_amy_set_reverb_enabled(g_app.fx.enabled[effect]);
        break;
    case SYNTH_SETTING_CHORUS:
        err = synth_amy_set_chorus_enabled(g_app.fx.enabled[effect]);
        break;
    case SYNTH_SETTING_STEREO:
        err = synth_amy_set_stereo_enabled(g_app.fx.enabled[effect]);
        break;
    case SYNTH_SETTING_FILTER:
        err = synth_amy_set_filter_enabled(g_app.fx.enabled[effect]);
        break;
    case SYNTH_SETTING_FLANGER:
        err = synth_amy_set_flanger_enabled(g_app.fx.enabled[effect]);
        break;
    default:
        break;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "failed to apply %s: %s", synth_setting_name(effect), esp_err_to_name(err));
    }
    ESP_LOGI(TAG, "%s=%s", synth_setting_name(effect), g_app.fx.enabled[effect] ? "on" : "off");
    app_set_status(g_app.fx.enabled[effect] ? "FX ON" : "FX OFF");
    app_update_ui();
}
