#include "DisplayManager.h"
#include "Config.h"
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <stdio.h>
#include <string.h>

static Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
static bool    blPwmReady           = false;
static int16_t currentBrightnessPct = -1;

// Diff-based rendering cache to avoid flicker
static char     lastTitle[18]  = "";
static uint16_t lastTitleColor = 0;
static uint8_t  lastVolPct     = 255;
static uint8_t  lastBright     = 255;
static bool     statusValid    = false;

static uint8_t lastMenuSel     = 255;
static bool    menuDrawn       = false;

static uint8_t lastDiffSel     = 255;
static bool    diffDrawn       = false;

static HudView lastHud;
static bool    hudDrawn        = false;

static constexpr uint16_t COL_BG      = ILI9341_BLACK;
static constexpr uint16_t COL_BAR     = rgbTo565(20, 26, 36);
static constexpr uint16_t COL_SEL_BG  = rgbTo565(30, 100, 190);
static constexpr uint16_t COL_ROW_BG  = rgbTo565(12, 16, 22);
static constexpr uint16_t COL_BAR_BG  = rgbTo565(30, 35, 45);
static constexpr uint16_t COL_SUBTEXT = ILI9341_LIGHTGREY;
static constexpr uint16_t COL_DIVIDER = ILI9341_DARKGREY;

static uint32_t percentToPwmDuty(uint8_t percent) {
  if (percent == 0) return 0;
  if (percent > 100) percent = 100;
  const uint32_t maxDuty = (1U << TFT_BL_PWM_RES_BITS) - 1U;
  const uint32_t duty = (static_cast<uint32_t>(percent) * percent * maxDuty + 5000U) / 10000U;
  return (duty < 1U) ? 1U : duty;
}

static uint16_t difficultyColor(Difficulty d) {
  if (d == Difficulty::EASY)   return ILI9341_GREEN;
  if (d == Difficulty::MEDIUM) return ILI9341_YELLOW;
  return ILI9341_ORANGE;
}

static void drawSpeakerIcon(int16_t x, int16_t y, uint16_t col, uint8_t volumePct) {
  tft.fillRect(x, y + 4, 3, 5, col);
  tft.fillTriangle(x, y + 6, x + 7, y, x + 7, y + 12, col);

  if (volumePct == 0) {
    tft.drawLine(x + 9, y + 3, x + 13, y + 9, ILI9341_RED);
    tft.drawLine(x + 13, y + 3, x + 9, y + 9, ILI9341_RED);
  } else {
    tft.drawFastVLine(x + 9, y + 4, 5, col);
    if (volumePct >= 50) {
      tft.drawPixel(x + 11, y + 2, col);
      tft.drawFastVLine(x + 12, y + 3, 7, col);
      tft.drawPixel(x + 11, y + 10, col);
    }
  }
}

static void drawSunIcon(int16_t cx, int16_t cy, uint16_t col) {
  tft.fillCircle(cx, cy, 3, col);
  tft.drawFastVLine(cx, cy - 6, 2, col);
  tft.drawFastVLine(cx, cy + 5, 2, col);
  tft.drawFastHLine(cx - 6, cy, 2, col);
  tft.drawFastHLine(cx + 5, cy, 2, col);
  tft.drawPixel(cx - 4, cy - 4, col);
  tft.drawPixel(cx + 4, cy - 4, col);
  tft.drawPixel(cx - 4, cy + 4, col);
  tft.drawPixel(cx + 4, cy + 4, col);
}

void initDisplay(uint8_t initialBrightnessPct) {
  if (initialBrightnessPct < LCD_BRIGHTNESS_MIN_PCT) initialBrightnessPct = LCD_BRIGHTNESS_MIN_PCT;
  if (initialBrightnessPct > LCD_BRIGHTNESS_MAX_PCT) initialBrightnessPct = LCD_BRIGHTNESS_MAX_PCT;

  if (TFT_BL >= 0) {
    blPwmReady = ledcAttach(TFT_BL, TFT_BL_PWM_FREQ_HZ, TFT_BL_PWM_RES_BITS);
    if (blPwmReady) {
      displaySetBrightness(initialBrightnessPct);
    } else {
      Serial.printf("[LCD] ERROR: ledcAttach failed on GPIO%d, fallback HIGH.\n", TFT_BL);
      pinMode(TFT_BL, OUTPUT);
      digitalWrite(TFT_BL, HIGH);
    }
  }

  delay(150);
  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  tft.begin(20000000);
  tft.setRotation(1);
  tft.fillScreen(COL_BG);

  statusValid = false;
  menuDrawn   = false;
  diffDrawn   = false;
  hudDrawn    = false;

  Serial.printf("[LCD] Init OK (MOSI=%u SCK=%u CS=%u DC=%u RST=%u BL=%d bright=%u%%).\n",
                TFT_MOSI, TFT_SCK, TFT_CS, TFT_DC, TFT_RST, TFT_BL, initialBrightnessPct);
}

void displaySetBrightness(uint8_t percent) {
  if (percent > 100) percent = 100;
  if (!blPwmReady || currentBrightnessPct == percent) return;
  ledcWrite(TFT_BL, percentToPwmDuty(percent));
  currentBrightnessPct = percent;
}

uint8_t displayGetBrightness() {
  return (currentBrightnessPct < 0) ? 0 : static_cast<uint8_t>(currentBrightnessPct);
}

void displayDrawStatusBar(const char* title, uint16_t titleColor,
                          uint8_t volumePct, uint8_t brightPct, bool force) {
  if (volumePct > 100) volumePct = 100;
  if (brightPct > 100) brightPct = 100;

  if (force || !statusValid) {
    tft.fillRect(0, 0, 320, 26, COL_BAR);
    tft.drawFastHLine(0, 26, 320, COL_DIVIDER);
    statusValid    = true;
    lastTitle[0]   = '\0';
    lastTitleColor = 0;
    lastVolPct     = 255;
    lastBright     = 255;
  }

  if (force || strcmp(lastTitle, title) != 0 || lastTitleColor != titleColor) {
    strncpy(lastTitle, title, sizeof(lastTitle) - 1);
    lastTitle[sizeof(lastTitle) - 1] = '\0';
    lastTitleColor = titleColor;
    tft.fillRect(4, 3, 206, 20, COL_BAR);
    tft.setCursor(6, 5);
    tft.setTextColor(titleColor, COL_BAR);
    tft.setTextSize(2);
    tft.print(lastTitle);
  }

  if (force || lastVolPct != volumePct || lastBright != brightPct) {
    lastVolPct = volumePct;
    lastBright = brightPct;

    tft.fillRect(214, 2, 102, 22, COL_BAR);

    drawSpeakerIcon(216, 7, ILI9341_CYAN, volumePct);
    char buf[8];
    snprintf(buf, sizeof(buf), "%3u%%", volumePct);
    tft.setCursor(232, 9);
    tft.setTextColor(ILI9341_CYAN, COL_BAR);
    tft.setTextSize(1);
    tft.print(buf);

    drawSunIcon(273, 13, rgbTo565(255, 210, 60));
    snprintf(buf, sizeof(buf), "%3u%%", brightPct);
    tft.setCursor(283, 9);
    tft.setTextColor(rgbTo565(255, 210, 60), COL_BAR);
    tft.setTextSize(1);
    tft.print(buf);
  }
}

static void drawSingleMenuRow(uint8_t idx, const char* title, const char* desc, bool selected) {
  const int16_t y       = 36 + static_cast<int16_t>(idx) * 35;
  const uint16_t bg     = selected ? COL_SEL_BG : COL_ROW_BG;
  const uint16_t border = selected ? ILI9341_WHITE : rgbTo565(35, 45, 60);

  tft.fillRoundRect(8, y, 304, 30, 5, bg);
  tft.drawRoundRect(8, y, 304, 30, 5, border);

  tft.setCursor(16, y + 7);
  tft.setTextColor(ILI9341_WHITE, bg);
  tft.setTextSize(2);
  tft.print(title);

  tft.setCursor(172, y + 11);
  tft.setTextColor(selected ? ILI9341_YELLOW : COL_SUBTEXT, bg);
  tft.setTextSize(1);
  tft.print(desc);
}

void displayDrawMenu(const MenuEntry* entries, size_t count,
                     uint8_t selectedIndex, bool force) {
  hudDrawn  = false;
  diffDrawn = false;

  if (force || !menuDrawn) {
    tft.fillRect(0, 27, 320, 213, COL_BG);
    for (size_t i = 0; i < count; i++) {
      drawSingleMenuRow(static_cast<uint8_t>(i), entries[i].title, entries[i].desc,
                        i == selectedIndex);
    }

    tft.setCursor(10, 222);
    tft.setTextColor(COL_SUBTEXT, COL_BG);
    tft.setTextSize(1);
    tft.print("GORA/DOL: wybor trybu   OK: dalej / start");

    menuDrawn   = true;
    lastMenuSel = selectedIndex;
    return;
  }

  if (selectedIndex != lastMenuSel) {
    if (lastMenuSel < count) {
      drawSingleMenuRow(lastMenuSel, entries[lastMenuSel].title, entries[lastMenuSel].desc, false);
    }
    if (selectedIndex < count) {
      drawSingleMenuRow(selectedIndex, entries[selectedIndex].title, entries[selectedIndex].desc, true);
    }
    lastMenuSel = selectedIndex;
  }
}

static void drawDiffRow(uint8_t idx, const DiffScreenInfo& info, bool selected) {
  const uint16_t bg     = selected ? COL_SEL_BG : COL_ROW_BG;
  const uint16_t border = selected ? ILI9341_WHITE : rgbTo565(35, 45, 60);

  if (idx == 3) {
    // Compact back row
    const int16_t y = 182;
    tft.fillRoundRect(10, y, 300, 26, 5, bg);
    tft.drawRoundRect(10, y, 300, 26, 5, border);
    tft.setCursor(116, y + 9);
    tft.setTextColor(selected ? ILI9341_YELLOW : COL_SUBTEXT, bg);
    tft.setTextSize(1);
    tft.print("< WROC DO MENU");
    return;
  }

  const Difficulty d    = static_cast<Difficulty>(idx);
  const uint16_t dColor = difficultyColor(d);
  const int16_t y       = 46 + static_cast<int16_t>(idx) * 44;

  tft.fillRoundRect(10, y, 300, 38, 6, bg);
  tft.drawRoundRect(10, y, 300, 38, 6, border);
  tft.fillRoundRect(15, y + 6, 6, 26, 2, dColor);

  tft.setCursor(28, y + 11);
  tft.setTextColor(dColor, bg);
  tft.setTextSize(2);
  tft.print(difficultyToStr(d));

  tft.setCursor(112, y + 15);
  tft.setTextColor(selected ? ILI9341_WHITE : COL_SUBTEXT, bg);
  tft.setTextSize(1);
  tft.print(info.descs[idx]);
}

void displayDrawDifficultySelect(const DiffScreenInfo& info,
                                 uint8_t selectedIndex, bool force) {
  menuDrawn = false;
  hudDrawn  = false;

  if (force || !diffDrawn) {
    tft.fillRect(0, 27, 320, 213, COL_BG);

    tft.setCursor(12, 32);
    tft.setTextColor(COL_SUBTEXT, COL_BG);
    tft.setTextSize(1);
    tft.print("Wybierz poziom trudnosci:");

    for (uint8_t i = 0; i < 4; i++) {
      drawDiffRow(i, info, i == selectedIndex);
    }

    tft.setCursor(12, 222);
    tft.setTextColor(COL_SUBTEXT, COL_BG);
    tft.setTextSize(1);
    tft.print("GORA/DOL: poziom   OK: start / wroc");

    diffDrawn   = true;
    lastDiffSel = selectedIndex;
    return;
  }

  if (selectedIndex != lastDiffSel) {
    if (lastDiffSel < 4) drawDiffRow(lastDiffSel, info, false);
    if (selectedIndex < 4) drawDiffRow(selectedIndex, info, true);
    lastDiffSel = selectedIndex;
  }
}

static void drawMiniCell(uint8_t idx, RgbColor color, bool isTarget) {
  const int16_t col      = idx % 3;
  const int16_t row      = idx / 3;
  const int16_t x        = 192 + col * 42;
  const int16_t y        = 40 + row * 42;
  const uint16_t fill565 = (color == COLOR_OFF) ? rgbTo565(25, 25, 32) : rgbTo565(color);
  const uint16_t brd565  = isTarget ? ILI9341_WHITE : rgbTo565(90, 90, 105);

  tft.fillRoundRect(x, y, 36, 36, 5, fill565);
  tft.drawRoundRect(x, y, 36, 36, 5, brd565);
  if (isTarget) {
    tft.drawRoundRect(x + 1, y + 1, 34, 34, 4, brd565);
  }

  const uint16_t lum    = static_cast<uint16_t>(color.r) + color.g + color.b;
  const uint16_t txtCol = (lum > 380U) ? ILI9341_BLACK : ILI9341_WHITE;
  tft.setCursor(x + 15, y + 14);
  tft.setTextColor(txtCol, fill565);
  tft.setTextSize(1);
  tft.print(idx + 1);
}

static void copyCacheStr(char* dst, size_t dstSize, const char* src) {
  if (dstSize == 0) return;
  strncpy(dst, src, dstSize - 1);
  dst[dstSize - 1] = '\0';
}

void displayDrawHud(const HudView& hud, bool force) {
  menuDrawn = false;
  diffDrawn = false;

  if (force || !hudDrawn) {
    tft.fillRect(0, 27, 320, 213, COL_BG);
    tft.drawFastHLine(0, 210, 320, COL_DIVIDER);
    hudDrawn = true;
    memset(&lastHud, 0, sizeof(lastHud));
    lastHud.targetCell = 254;
    lastHud.timerPct   = 254;
    for (size_t i = 0; i < NUM_BUTTONS; i++) {
      drawMiniCell(static_cast<uint8_t>(i), hud.cells[i], i == hud.targetCell);
      lastHud.cells[i] = hud.cells[i];
    }
    lastHud.targetCell = hud.targetCell;
    force = true;
  }

  if (force || strcmp(lastHud.prompt, hud.prompt) != 0 ||
      lastHud.promptBg != hud.promptBg || lastHud.promptFg != hud.promptFg) {
    tft.fillRoundRect(6, 34, 176, 54, 6, hud.promptBg);
    tft.drawRoundRect(6, 34, 176, 54, 6, ILI9341_WHITE);

    const size_t len   = strlen(hud.prompt);
    const int16_t txtW = static_cast<int16_t>(len * 12);
    const int16_t tx   = 6 + (176 - txtW) / 2;
    tft.setCursor(tx < 10 ? 10 : tx, 53);
    tft.setTextColor(hud.promptFg, hud.promptBg);
    tft.setTextSize(2);
    tft.print(hud.prompt);

    copyCacheStr(lastHud.prompt, sizeof(lastHud.prompt), hud.prompt);
    lastHud.promptBg = hud.promptBg;
    lastHud.promptFg = hud.promptFg;
  }

  if (force || strcmp(lastHud.timerLabel, hud.timerLabel) != 0) {
    tft.fillRect(8, 94, 176, 12, COL_BG);
    if (hud.timerLabel[0] != '\0') {
      tft.setCursor(8, 96);
      tft.setTextColor(ILI9341_LIGHTGREY, COL_BG);
      tft.setTextSize(1);
      tft.print(hud.timerLabel);
    }
    copyCacheStr(lastHud.timerLabel, sizeof(lastHud.timerLabel), hud.timerLabel);
  }

  if (force || lastHud.timerPct != hud.timerPct || lastHud.timerBarColor != hud.timerBarColor) {
    if (hud.timerPct > 100) {
      tft.fillRect(8, 108, 174, 10, COL_BG);
    } else {
      if (force || lastHud.timerPct > 100) {
        tft.drawRect(8, 109, 172, 8, COL_DIVIDER);
      }
      const int16_t fillW = static_cast<int16_t>((static_cast<uint16_t>(hud.timerPct) * 170U) / 100U);
      if (fillW > 0) {
        tft.fillRect(9, 110, fillW, 6, hud.timerBarColor);
      }
      if (fillW < 170) {
        tft.fillRect(9 + fillW, 110, 170 - fillW, 6, COL_BAR_BG);
      }
    }
    lastHud.timerPct      = hud.timerPct;
    lastHud.timerBarColor = hud.timerBarColor;
  }

  if (force || strcmp(lastHud.metric1, hud.metric1) != 0) {
    tft.fillRect(8, 124, 176, 20, COL_BG);
    tft.setCursor(8, 126);
    tft.setTextColor(ILI9341_WHITE, COL_BG);
    tft.setTextSize(2);
    tft.print(hud.metric1);
    copyCacheStr(lastHud.metric1, sizeof(lastHud.metric1), hud.metric1);
  }

  if (force || strcmp(lastHud.metric2, hud.metric2) != 0) {
    tft.fillRect(8, 150, 176, 12, COL_BG);
    tft.setCursor(8, 152);
    tft.setTextColor(ILI9341_YELLOW, COL_BG);
    tft.setTextSize(1);
    tft.print(hud.metric2);
    copyCacheStr(lastHud.metric2, sizeof(lastHud.metric2), hud.metric2);
  }

  if (force || strcmp(lastHud.metric3, hud.metric3) != 0) {
    tft.fillRect(8, 166, 176, 12, COL_BG);
    tft.setCursor(8, 168);
    tft.setTextColor(ILI9341_LIGHTGREY, COL_BG);
    tft.setTextSize(1);
    tft.print(hud.metric3);
    copyCacheStr(lastHud.metric3, sizeof(lastHud.metric3), hud.metric3);
  }

  if (force || strcmp(lastHud.metric4, hud.metric4) != 0) {
    tft.fillRect(8, 182, 176, 12, COL_BG);
    tft.setCursor(8, 184);
    tft.setTextColor(ILI9341_CYAN, COL_BG);
    tft.setTextSize(1);
    tft.print(hud.metric4);
    copyCacheStr(lastHud.metric4, sizeof(lastHud.metric4), hud.metric4);
  }

  for (size_t i = 0; i < NUM_BUTTONS; i++) {
    const bool prevTgt = (lastHud.targetCell == i);
    const bool currTgt = (hud.targetCell == i);
    if (force || lastHud.cells[i] != hud.cells[i] || prevTgt != currTgt) {
      drawMiniCell(static_cast<uint8_t>(i), hud.cells[i], currTgt);
      lastHud.cells[i] = hud.cells[i];
    }
  }
  lastHud.targetCell = hud.targetCell;

  if (force || strcmp(lastHud.footer, hud.footer) != 0) {
    tft.fillRect(6, 218, 308, 16, COL_BG);
    tft.setCursor(8, 221);
    tft.setTextColor(COL_SUBTEXT, COL_BG);
    tft.setTextSize(1);
    tft.print(hud.footer);
    copyCacheStr(lastHud.footer, sizeof(lastHud.footer), hud.footer);
  }
}