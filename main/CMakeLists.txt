set(srcs
    "main.c"
    "board/board.c"
    "board/control_bus.c"
    "board/controls.c"
    "board/display.c"
    "board/encoder.c"
    "board/joystick_cal.c"
    "diagnostics/diagnostic_ui.c"
    "domain/beat.c"
    "domain/chord_pad.c"
    "domain/chords.c"
    "domain/drum_modes.c"
    "domain/drums.c"
    "domain/input.c"
    "domain/level_gain.c"
    "domain/looper.c"
    "domain/looper_queue.c"
    "domain/looper_take.c"
    "domain/looper_track.c"
    "domain/menu.c"
    "domain/metronome.c"
    "domain/mic_dsp.c"
    "domain/mixer.c"
    "domain/pitch.c"
    "domain/play.c"
    "domain/settings.c"
    "domain/sound.c"
    "domain/tempo.c"
    "domain/timing.c"
    "domain/wheel.c"
    "engine/audio.c"
    "engine/beat.c"
    "engine/drum_kits.c"
    "engine/engine.c"
    "engine/events.c"
    "engine/flanger.c"
    "engine/fx.c"
    "engine/looper.c"
    "engine/mic.c"
    "engine/patches.c"
    "engine/perf.c"
    "engine/programs.c"
    "engine/voices.c"
    "hmi/play_ui.c"
    "synth/app.c"
    "synth/app/mic.c"
    "synth/app/playback.c"
    "synth/app/ui_model.c")

# Diagnostic firmware only (sdkconfig.level-cal).
if(CONFIG_SYNTH_LEVEL_CALIBRATION)
    list(APPEND srcs "diagnostics/level_calibration.c" "engine/meter.c")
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
