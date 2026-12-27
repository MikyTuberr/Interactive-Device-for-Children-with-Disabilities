#pragma once
#include <stdint.h>

struct SettingsData {
  uint8_t volume;
  uint8_t brightnessPct;
};

SettingsData loadSettings();
void notifySettingsChanged(uint8_t volume, uint8_t brightnessPct, uint32_t now);
void updateSettingsPersistence(uint32_t now);