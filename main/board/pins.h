#ifndef BOARD_PINS_H
#define BOARD_PINS_H

/* WT0132P4-A1 wiring. Private to the board layer. */

#include "driver/gpio.h"
#include "driver/i2c_types.h"
#include "driver/i2s_types.h"

/* Speaker amplifier shutdown (active low). */
#define BOARD_AMP_SHDN_GPIO             GPIO_NUM_54

/* ES8390 codec on its own I2C bus. GPIO2 is both the codec's AD1 address
 * strap (weak pull-down at startup selects 0x10) and the I2S data input. */
#define BOARD_CODEC_I2C_PORT            I2C_NUM_1
#define BOARD_CODEC_I2C_SDA_GPIO        GPIO_NUM_10
#define BOARD_CODEC_I2C_SCL_GPIO        GPIO_NUM_9
#define BOARD_CODEC_I2C_CLK_HZ          100000
#define BOARD_CODEC_I2C_TIMEOUT_MS      50
#define BOARD_CODEC_I2C_ADDR            0x10
#define BOARD_CODEC_AD1_GPIO            GPIO_NUM_2
#define BOARD_CODEC_VOLUME_PERCENT      100

/* Full-duplex I2S, 16-bit stereo slots, APLL clock. */
#define BOARD_I2S_PORT                  I2S_NUM_0
#define BOARD_I2S_MCLK_GPIO             GPIO_NUM_6
#define BOARD_I2S_BCLK_GPIO             GPIO_NUM_5
#define BOARD_I2S_WS_GPIO               GPIO_NUM_3
#define BOARD_I2S_DOUT_GPIO             GPIO_NUM_4
#define BOARD_I2S_DIN_GPIO              GPIO_NUM_2
#define BOARD_I2S_DMA_DESC_NUM          8
#define BOARD_I2S_DMA_FRAME_NUM         256

/* Control bus: OLED, ADS1115 joystick ADC and PCF8575 switch expander. */
#define BOARD_CONTROL_I2C_PORT          I2C_NUM_0
#define BOARD_CONTROL_I2C_SDA_GPIO      GPIO_NUM_29
#define BOARD_CONTROL_I2C_SCL_GPIO      GPIO_NUM_30
#define BOARD_CONTROL_I2C_CLK_HZ        100000
#define BOARD_CONTROL_I2C_TIMEOUT_MS    50
#define BOARD_OLED_ADDR                 0x3C
#define BOARD_OLED_I2C_CLK_HZ           400000
#define BOARD_ADS1115_ADDR              0x48
#define BOARD_JOYSTICK_X_CHANNEL        0
#define BOARD_JOYSTICK_Y_CHANNEL        1
#define BOARD_EXPANDER_ADDR             0x20
#define BOARD_EXPANDER_INT_GPIO         GPIO_NUM_31

/* Joystick defaults until a calibration is saved (raw ADS1115 counts). */
#define BOARD_JOYSTICK_MIN_RAW          0
#define BOARD_JOYSTICK_CENTER_RAW       16384
#define BOARD_JOYSTICK_MAX_RAW          32767
/* Circular dead band as a fraction of the calibrated travel. */
#define BOARD_JOYSTICK_DEADZONE         0.10f
#define BOARD_JOYSTICK_X_INVERT         true
#define BOARD_JOYSTICK_Y_INVERT         true

/* Wheel: quadrature encoder on PCNT, external pull-ups, 4 counts per detent. */
#define BOARD_ENCODER_PHASE_A_GPIO      GPIO_NUM_17
#define BOARD_ENCODER_PHASE_B_GPIO      GPIO_NUM_18
#define BOARD_ENCODER_COUNTS_PER_DETENT 4
#define BOARD_ENCODER_GLITCH_FILTER_NS  1000

#endif
