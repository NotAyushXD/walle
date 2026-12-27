#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// Walle desk robot: ESP32-S3 N16R8 on a breadboard, wired as in the
// KST AI Robot (OLED + ToF) diagram. See README.md.

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000

// INMP441 microphone (L/R tied to GND)
#define AUDIO_I2S_MIC_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_MIC_GPIO_SCK  GPIO_NUM_5
#define AUDIO_I2S_MIC_GPIO_DIN  GPIO_NUM_6
// MAX98357A amplifier (SD hard-wired on)
#define AUDIO_I2S_SPK_GPIO_DOUT GPIO_NUM_7
#define AUDIO_I2S_SPK_GPIO_BCLK GPIO_NUM_15
#define AUDIO_I2S_SPK_GPIO_LRCK GPIO_NUM_16

#define BUILTIN_LED_GPIO   GPIO_NUM_48  // onboard WS2812
#define BOOT_BUTTON_GPIO   GPIO_NUM_0
#define TOUCH_BUTTON_GPIO  GPIO_NUM_17  // TTP223, output high when touched

// SSD1306 128x64 OLED, I2C address 0x3C
#define DISPLAY_SDA_PIN  GPIO_NUM_41
#define DISPLAY_SCL_PIN  GPIO_NUM_42
#define DISPLAY_WIDTH    128
#define DISPLAY_HEIGHT   64
#define DISPLAY_MIRROR_X true
#define DISPLAY_MIRROR_Y true

// Cycle through every face once after boot (set to 0 to turn off).
#define WALLE_FACE_DEMO_ON_BOOT 0

// Show what is said as a scrolling line under a smaller face. Handy while there
// is no speaker; set to 0 to keep the face full screen.
#define WALLE_CAPTIONS 1

#endif  // _BOARD_CONFIG_H_
