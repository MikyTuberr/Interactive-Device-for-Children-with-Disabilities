#pragma once
#include <stddef.h>
#include <stdint.h>
#include "Config.h"
#include "Types.h"

void initDisplay(uint8_t initialBrightnessPct = LCD_BRIGHTNESS_DEFAULT_PCT);
void displaySetBrightness(uint8_t percent);
uint8_t displayGetBrightness();

void displayDrawStatusBar(const char* title, uint16_t titleColor,
                          uint8_t volumePct, uint8_t brightPct,
                          bool force = false);

void displayDrawMenu(const MenuEntry* entries, size_t count,
                     uint8_t selectedIndex, bool force = false);

void displayDrawDifficultySelect(const DiffScreenInfo& info,
                                 uint8_t selectedIndex, bool force = false);

void displayDrawHud(const HudView& hud, bool force = false);