#ifndef ESP_CHORD_SYNTH_BOARD_CONFIG_H
#define ESP_CHORD_SYNTH_BOARD_CONFIG_H

#include "sdkconfig.h"
#include "config/esp_chord_synth_hw_types.h"

#if defined(CONFIG_ESP_CHORD_SYNTH_BOARD_AI_THINKER_A1S)
#include "boards/ai_thinker_a1s.h"
#elif defined(CONFIG_ESP_CHORD_SYNTH_BOARD_WT0132P4_A1)
#include "boards/wt0132p4_a1.h"
#else
#error "Unsupported ESP_CHORD_SYNTH_BOARD selection"
#endif

#include "config/esp_chord_synth_app_config.h"

#ifndef ESP_CHORD_SYNTH_ADS1115_ENABLED
#define ESP_CHORD_SYNTH_ADS1115_ENABLED 1
#endif

#ifndef ESP_CHORD_SYNTH_SWITCH_EXPANDER_COUNT
#define ESP_CHORD_SYNTH_SWITCH_EXPANDER_COUNT 0
#endif

#ifndef ESP_CHORD_SYNTH_SWITCH_EXPANDER_TYPE
#define ESP_CHORD_SYNTH_SWITCH_EXPANDER_TYPE ESP_CHORD_SYNTH_SWITCH_EXPANDER_NONE
#endif

#ifndef ESP_CHORD_SYNTH_SWITCH_EXPANDER_0_PULLUP_MASK
#define ESP_CHORD_SYNTH_SWITCH_EXPANDER_0_PULLUP_MASK 0xFFFF
#endif

/* Enable only while diagnosing looper levels; this runs in the audio path. */
#ifndef ESP_CHORD_SYNTH_LOOPER_MIX_METER_ENABLED
#define ESP_CHORD_SYNTH_LOOPER_MIX_METER_ENABLED 0
#endif

/* Keep per-note voice-map logs off by default; repeat/arp can trigger them rapidly. */
#ifndef ESP_CHORD_SYNTH_AMY_VOICE_MAP_LOG_ENABLED
#define ESP_CHORD_SYNTH_AMY_VOICE_MAP_LOG_ENABLED 0
#endif

#endif
