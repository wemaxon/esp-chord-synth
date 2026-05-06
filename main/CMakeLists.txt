idf_component_register(
    SRCS
        "main.c"
        "esp_chord_synth.c"
        "hmi/control_bus.c"
        "hmi/controls.c"
        "hmi/diagnostic_ui.c"
        "hmi/joystick_calibration.c"
        "hmi/keymap.c"
        "chord_app.c"
        "chord_synth_amy.c"
        "chord_theory.c"

    REQUIRES
        ads1115
        amy
        es8388
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_i2s
        nvs_flash
        pcf8574
        pocket-oled

    INCLUDE_DIRS
        "."
)
