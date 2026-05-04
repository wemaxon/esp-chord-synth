# esp-chord-synth custom ESP-ADF audio board.

set(COMPONENT_REQUIRES)
set(COMPONENT_PRIV_REQUIRES audio_sal audio_hal esp_dispatcher esp_peripherals display_service driver)

if(CONFIG_AUDIO_BOARD_CUSTOM AND CONFIG_AUDIO_BOARD_ESP_CHORD_SYNTH)
message(STATUS "Current board name is esp-chord-synth")
list(APPEND COMPONENT_ADD_INCLUDEDIRS ./esp_chord_synth)
set(COMPONENT_SRCS
    ./esp_chord_synth/ads1115.c
    ./esp_chord_synth/board.c
    ./esp_chord_synth/board_pins_config.c
    ./esp_chord_synth/esp_chord_synth_input.c
    ./esp_chord_synth/pcf8574.c
)
endif()

register_component()

if(IDF_VERSION_MAJOR GREATER 3)
idf_component_get_property(audio_board_lib audio_board COMPONENT_LIB)
set_property(TARGET ${audio_board_lib} APPEND PROPERTY INTERFACE_LINK_LIBRARIES ${COMPONENT_LIB})
elseif(IDF_VERSION_MAJOR EQUAL 3)
set_property(TARGET idf_component_audio_board APPEND PROPERTY INTERFACE_INCLUDE_DIRECTORIES $<TARGET_PROPERTY:${COMPONENT_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)
endif()
