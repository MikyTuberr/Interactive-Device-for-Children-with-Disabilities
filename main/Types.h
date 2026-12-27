#pragma once
#include <stddef.h>
#include <stdint.h>
#include "Config.h"

constexpr uint8_t audioVolumeToPercent(uint8_t vol) {
  return (vol >= AUDIO_MAX_VOLUME)
    ? static_cast<uint8_t>(100U)
    : static_cast<uint8_t>(
        (static_cast<uint32_t>(vol) * 100U + (AUDIO_MAX_VOLUME / 2U)) / AUDIO_MAX_VOLUME
      );
}

struct RgbColor {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

constexpr bool operator==(const RgbColor& a, const RgbColor& b) {
  return a.r == b.r && a.g == b.g && a.b == b.b;
}

constexpr bool operator!=(const RgbColor& a, const RgbColor& b) {
  return !(a == b);
}

constexpr RgbColor COLOR_OFF = {0, 0, 0};

constexpr RgbColor scaleColor(RgbColor c, uint8_t scale) {
  return {
    static_cast<uint8_t>((static_cast<uint16_t>(c.r) * scale) / 255U),
    static_cast<uint8_t>((static_cast<uint16_t>(c.g) * scale) / 255U),
    static_cast<uint8_t>((static_cast<uint16_t>(c.b) * scale) / 255U)
  };
}

constexpr uint16_t rgbTo565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8U) << 8) | ((g & 0xFCU) << 3) | (b >> 3));
}

constexpr uint16_t rgbTo565(RgbColor c) {
  return rgbTo565(c.r, c.g, c.b);
}

inline RgbColor wheelColor(uint8_t pos) {
  pos = static_cast<uint8_t>(255U - pos);
  if (pos < 85U) {
    return {static_cast<uint8_t>(255U - pos * 3U), 0, static_cast<uint8_t>(pos * 3U)};
  }
  if (pos < 170U) {
    pos = static_cast<uint8_t>(pos - 85U);
    return {0, static_cast<uint8_t>(pos * 3U), static_cast<uint8_t>(255U - pos * 3U)};
  }
  pos = static_cast<uint8_t>(pos - 170U);
  return {static_cast<uint8_t>(pos * 3U), static_cast<uint8_t>(255U - pos * 3U), 0};
}

struct ColorDef {
  const char* nameAscii;
  RgbColor    led;
  uint16_t    uiBg565;
  uint16_t    uiFg565;
  uint16_t    audioTrack;
};

static constexpr size_t LEARN_COLOR_COUNT = 8;

static constexpr ColorDef COLOR_PALETTE[LEARN_COLOR_COUNT] = {
  {"CZERWONY",     {255, 0,   0},   rgbTo565(220, 20,  20),  rgbTo565(255, 255, 255), AUDIO_TRACK_COLOR_BASE + 0},
  {"NIEBIESKI",    {0,   40,  255}, rgbTo565(20,  80,  230), rgbTo565(255, 255, 255), AUDIO_TRACK_COLOR_BASE + 1},
  {"ZIELONY",      {0,   255, 20},  rgbTo565(20,  190, 40),  rgbTo565(0,   0,   0),   AUDIO_TRACK_COLOR_BASE + 2},
  {"ZOLTY",        {255, 200, 0},   rgbTo565(255, 220, 0),   rgbTo565(0,   0,   0),   AUDIO_TRACK_COLOR_BASE + 3},
  {"POMARANCZOWY", {255, 70,  0},   rgbTo565(255, 110, 0),   rgbTo565(0,   0,   0),   AUDIO_TRACK_COLOR_BASE + 4},
  {"FIOLETOWY",    {140, 0,   255}, rgbTo565(135, 30,  220), rgbTo565(255, 255, 255), AUDIO_TRACK_COLOR_BASE + 5},
  {"BLEKITNY",     {0,   220, 255}, rgbTo565(0,   210, 240), rgbTo565(0,   0,   0),   AUDIO_TRACK_COLOR_BASE + 6},
  {"ROZOWY",       {255, 20,  147}, rgbTo565(245, 50,  150), rgbTo565(255, 255, 255), AUDIO_TRACK_COLOR_BASE + 7}
};

enum class Difficulty : uint8_t {
  EASY   = 0,
  MEDIUM = 1,
  HARD   = 2
};

inline const char* difficultyToStr(Difficulty d) {
  switch (d) {
    case Difficulty::EASY:   return "LATWY";
    case Difficulty::MEDIUM: return "SREDNI";
    case Difficulty::HARD:   return "TRUDNY";
    default:                 return "LATWY";
  }
}

struct HudView {
  char     title[18];
  char     prompt[20];
  uint16_t promptBg;
  uint16_t promptFg;
  char     timerLabel[28];
  uint8_t  timerPct;       // 0..100 for progress bar, 255 = hidden
  uint16_t timerBarColor;
  char     metric1[24];
  char     metric2[28];
  char     metric3[28];
  char     metric4[28];
  char     footer[48];
  RgbColor cells[NUM_BUTTONS];
  uint8_t  targetCell;     // 0..8, or 255 for no target highlight border
};

struct MenuEntry {
  const char* title;
  const char* desc;
};

struct DiffScreenInfo {
  const char* modeTitle;
  const char* descs[3];
};