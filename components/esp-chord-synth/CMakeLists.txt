# esp-chord-synth IDF-native hardware support.

idf_component_register(
    SRCS
        "esp_chord_synth/ads1115.c"
        "esp_chord_synth/es8388.c"
        "esp_chord_synth/esp_chord_synth.c"
        "esp_chord_synth/esp_chord_synth_input.c"
        "esp_chord_synth/pcf8574.c"
    INCLUDE_DIRS
        "esp_chord_synth"
    REQUIRES
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_i2s
)
