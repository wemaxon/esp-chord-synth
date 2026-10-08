set(srcs
    "main.c"
    "board/board.c"
    "board/control_bus.c"
    "board/controls.c"
    "board/display.c"
    "board/encoder.c"
    "board/joystick_cal.c"
    "domain/input.c"
    "diagnostics/diagnostic_ui.c"
    "hmi/play_ui.c"
    "synth/amy_audio.c"
    "synth/amy_flanger.c"
    "synth/amy_perf.c"
    "synth/amy_runtime.c"
    "synth/amy_voice_map.c"
    "synth/app.c"
    "synth/app/chord_tools.c"
    "synth/app/chords.c"
    "synth/app/control_route.c"
    "synth/app/drum_modes.c"
    "synth/app/drum_transport.c"
    "synth/app/effects.c"
    "synth/app/key.c"
    "synth/app/looper.c"
    "synth/app/mixer.c"
    "synth/app/mic.c"
    "synth/app/modulation.c"
    "synth/app/play_state.c"
    "synth/app/playback.c"
    "synth/app/rhythm.c"
    "synth/app/settings.c"
    "synth/app/sound.c"
    "synth/app/tempo.c"
    "synth/app/ui_model.c"
    "synth/app/wheel.c"
    "synth/amy_engine.c"
    "synth/amy_event_builder.c"
    "synth/chord_engine.c"
    "synth/drums.c"
    "synth/looper.c"
    "synth/looper_dsp.c"
    "synth/looper_take.c"
    "synth/beat_scheduler.c"
    "synth/looper_track.c"
    "synth/looper_transport.c"
    "synth/looper_view.c"
    "synth/level_calibration.c"
    "synth/metronome.c"
    "synth/mic_sample.c"
    "synth/mic_sample_dsp.c"
    "synth/pitch_detector.c"
    "synth/play_mode.c"
    "synth/sound.c"
    "synth/transport_timing.c")

# Diagnostic firmware only (sdkconfig.level-cal).
if(CONFIG_SYNTH_LEVEL_CALIBRATION)
    list(APPEND srcs "diagnostics/level_calibration.c" "synth/audio_meter.c")
endif()

# Hardware-in-the-loop commands (components/hil_console), test builds only.
if(CONFIG_HIL_CONSOLE)
    list(APPEND srcs "hil/hil_app.c" "hil/hil_capture.c" "hil/hil_input.c" "hil/hil_state.c")
endif()

idf_component_register(
    SRCS ${srcs}
    INCLUDE_DIRS "."
    REQUIRES
        ads1115
        amy
        es8390
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_i2s
        esp_driver_pcnt
        hil_console
        nvs_flash
        pcf8575
        pocket-oled
)
