#pragma once
#include <stddef.h>
#include <stdint.h>

// ==========================================
// 1. SYSTEM, FEATURES & SETTINGS (NVS)
// ==========================================
constexpr const char* APP_VERSION            = "1.1.0";
constexpr const char* SETTINGS_NVS_NAMESPACE = "zpb_cfg";
constexpr uint32_t    SETTINGS_SAVE_DELAY_MS = 1500; // Save 1.5 s after the last encoder change

#define ENABLE_CLEAR_ALL_MODE 0 // Set to 0 to remove mode 5 ("ZGAS WSZ") from the menu

// ==========================================
// 2. LCD (ILI9341 / SPI)
// ==========================================
constexpr uint8_t TFT_MOSI = 23;
constexpr uint8_t TFT_SCK  = 18;
constexpr uint8_t TFT_CS   = 5;
constexpr uint8_t TFT_DC   = 21;
constexpr uint8_t TFT_RST  = 22;
constexpr int8_t  TFT_BL   = 19;

constexpr uint32_t TFT_BL_PWM_FREQ_HZ         = 5000;
constexpr uint8_t  TFT_BL_PWM_RES_BITS        = 8;
constexpr uint8_t  LCD_BRIGHTNESS_MIN_PCT     = 15;
constexpr uint8_t  LCD_BRIGHTNESS_MAX_PCT     = 100;
constexpr uint8_t  LCD_BRIGHTNESS_DEFAULT_PCT = 80;
constexpr uint8_t  LCD_BRIGHTNESS_STEP_PCT    = 5;

// ==========================================
// 3. LEDS (WS2812B)
// ==========================================
constexpr uint8_t PIXEL_PIN              = 13;
constexpr size_t  PIXEL_NUM              = 9;
constexpr uint8_t LED_MIN_BRIGHTNESS     = 12;
constexpr uint8_t LED_MAX_BRIGHTNESS     = 100; // Safe ceiling for eyes and UPS supply
constexpr uint8_t LED_DEFAULT_BRIGHTNESS = 50;
constexpr bool    BRIGHT_ENC_SCALES_LEDS = true;

// Maps logical button index (0..8, row-major from top-left) to physical WS2812B index.
// Entries [3] and [5] are swapped to match the reversed middle row (buttons 4 and 6).
constexpr uint8_t LED_INDEX_MAP[9] = { 0, 1, 2, 5, 4, 3, 6, 7, 8 };

// ==========================================
// 4. I2C (PCF8574 EXPANDER)
// ==========================================
constexpr uint8_t  I2C_SDA          = 4;
constexpr uint8_t  I2C_SCL          = 16;
constexpr uint8_t  PCF_ADDR         = 0x20;
constexpr uint16_t I2C_TIMEOUT_MS   = 25;
constexpr uint32_t I2C_POLL_RATE_MS = 20;

// ==========================================
// 5. BUTTONS (B0-B8 + MENU) & TIMING DELAYS
// ==========================================
constexpr size_t   NUM_BUTTONS              = 9;
constexpr uint32_t MATRIX_DEBOUNCE_DELAY_MS = 50;   // Debounce for 9 matrix buttons
constexpr uint32_t MENU_DEBOUNCE_DELAY_MS   = 50;   // Debounce for UP / OK / DOWN menu buttons
constexpr uint32_t MENU_LONG_PRESS_MS       = 1200; // Hold OK to return to main menu

constexpr int8_t DIRECT_BTN_PIN    = 26;
// Matched to your working Serial log (verify against your PCB if needed)
constexpr int8_t MENU_BTN_UP_PIN   = 33;
constexpr int8_t MENU_BTN_OK_PIN   = 25;
constexpr int8_t MENU_BTN_DOWN_PIN = 32;

// ==========================================
// 6. GAME TIMINGS (easy to tune per therapy needs)
// ==========================================
constexpr uint32_t REACTION_MED_TIMEOUT_MS  = 5000;  // Move target after 5 s on MEDIUM
constexpr uint32_t REACTION_HARD_TIMEOUT_MS = 3000;  // Move target after 3 s on HARD (try 2000 for faster pace)
constexpr uint32_t REACTION_CELEBRATE_MS    = 650;
constexpr uint32_t COLOR_IDLE_REPEAT_MS     = 10000; // Repeat color prompt after 10 s idle
constexpr uint32_t COLOR_MISS_REPEAT_MS     = 900;   // Delay before repeating after 2 misses
constexpr uint32_t COLOR_CELEBRATE_MS       = 1450;
constexpr uint32_t MEMORY_FINAL_NOTE_MS     = 550;   // Let last piano key play before victory SFX

// ==========================================
// 7. AUDIO (DFPlayer Mini / UART2)
// ==========================================
constexpr int8_t DFPLAYER_RX = 14;
constexpr int8_t DFPLAYER_TX = 17;

constexpr bool          AUDIO_USE_MP3_FOLDER    = true;  // true: /mp3/0001.mp3, false: SD root
constexpr uint8_t       AUDIO_DEFAULT_VOLUME    = 15;    // 15/30 = 50%
constexpr bool          AUDIO_PLAY_BOOT_BEEP    = false; // Silent startup
constexpr bool          AUDIO_DO_RESET_ON_BEGIN = false;
constexpr uint32_t      AUDIO_BOOT_DELAY_MS     = 1200;
constexpr uint32_t      AUDIO_RETRY_DELAY_MS    = 2000;
constexpr unsigned long AUDIO_SERIAL_TIMEOUT_MS = 500;
constexpr uint8_t       AUDIO_MAX_INIT_ATTEMPTS = 3;

constexpr uint8_t  AUDIO_MIN_VOLUME             = 0;
constexpr uint8_t  AUDIO_MAX_VOLUME             = 30;
constexpr uint8_t  AUDIO_VOLUME_STEP            = 1;
constexpr uint32_t AUDIO_VOL_SEND_INTERVAL_MS   = 80;
constexpr uint32_t AUDIO_MIN_EFFECT_INTERVAL_MS = 80;

// Track map inside /mp3/XXXX.mp3
constexpr uint16_t AUDIO_TRACK_BOOT         = 1;
constexpr uint16_t AUDIO_TRACK_CORRECT      = 2;
constexpr uint16_t AUDIO_TRACK_RETRY        = 3;
constexpr uint16_t AUDIO_TRACK_VICTORY      = 4;
constexpr uint16_t AUDIO_TRACK_MENU_TICK    = 5;
constexpr uint16_t AUDIO_TRACK_SOFT_TIMEOUT = 6;
// Short non-melodic hit sound for "ZGAS WSZ" (set to 0 for silent hits + victory only)
constexpr uint16_t AUDIO_TRACK_CLEAR_HIT    = AUDIO_TRACK_MENU_TICK;
constexpr uint16_t AUDIO_TRACK_COLOR_BASE   = 11; // 0011..0018
constexpr uint16_t AUDIO_TRACK_NOTE_BASE    = 21; // 0021..0029

// ==========================================
// 8. LEGACY UI CONSTANTS (for ButtonManager.cpp compatibility)
// ==========================================
constexpr int GRID_COLS  = 3;
constexpr int COL_WIDTH  = 106;
constexpr int ROW_HEIGHT = 65;
constexpr int START_X    = 5;
constexpr int START_Y    = 40;

constexpr const char* UI_STATE_PRESSED = "ON ";
constexpr const char* UI_STATE_IDLE    = "OFF";

// ==========================================
// 9. ENCODERS (BRIGHTNESS + VOLUME)
// ==========================================
constexpr int8_t ENC_BRIGHT_CLK_PIN   = 35;
constexpr int8_t ENC_BRIGHT_DT_PIN    = 34;
constexpr bool   ENC_BRIGHT_INVERT    = false;

constexpr int8_t ENC_VOL_CLK_PIN      = 39;
constexpr int8_t ENC_VOL_DT_PIN       = 36;
constexpr bool   ENC_VOL_INVERT       = false;

constexpr int8_t ENC_STEPS_PER_DETENT = 4;

// ==========================================
// COMPILE-TIME ASSERTS
// ==========================================
static_assert(PIXEL_NUM >= NUM_BUTTONS, "PIXEL_NUM must be >= NUM_BUTTONS");
static_assert(DFPLAYER_RX != static_cast<int>(I2C_SCL) &&
              DFPLAYER_TX != static_cast<int>(I2C_SCL),
              "UART2 pins conflict with I2C_SCL (GPIO16)");
static_assert(ENC_STEPS_PER_DETENT > 0, "ENC_STEPS_PER_DETENT must be > 0");
static_assert(LCD_BRIGHTNESS_MIN_PCT <= LCD_BRIGHTNESS_DEFAULT_PCT &&
              LCD_BRIGHTNESS_DEFAULT_PCT <= LCD_BRIGHTNESS_MAX_PCT &&
              LCD_BRIGHTNESS_MAX_PCT <= 100,
              "Invalid LCD brightness bounds");
static_assert(LED_MIN_BRIGHTNESS <= LED_DEFAULT_BRIGHTNESS &&
              LED_DEFAULT_BRIGHTNESS <= LED_MAX_BRIGHTNESS,
              "Invalid LED brightness bounds");
static_assert(AUDIO_MAX_VOLUME > 0 && AUDIO_MAX_VOLUME <= 30,
              "AUDIO_MAX_VOLUME must be in 1..30");
static_assert(AUDIO_MIN_VOLUME <= AUDIO_DEFAULT_VOLUME &&
              AUDIO_DEFAULT_VOLUME <= AUDIO_MAX_VOLUME,
              "Invalid DFPlayer volume bounds");
static_assert(REACTION_MED_TIMEOUT_MS > 0 && REACTION_HARD_TIMEOUT_MS > 0,
              "Reaction timeouts must be > 0");