# esp-chord-synth IDF-native hardware support.

idf_component_register(
    SRCS
        "esp_chord_synth/esp_chord_synth.c"
        "esp_chord_synth/esp_chord_synth_input.c"
    INCLUDE_DIRS
        "esp_chord_synth"
    REQUIRES
        ads1115
        es8388
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_i2s
        pocket-oled
        pcf8574
)
