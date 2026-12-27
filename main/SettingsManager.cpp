#include "SettingsManager.h"
#include "Config.h"
#include "Types.h"
#include <Arduino.h>
#include <Preferences.h>

static constexpr const char* KEY_VOLUME = "vol";
static constexpr const char* KEY_BRIGHT = "bright";

static Preferences prefs;
static uint8_t     savedVol      = AUDIO_DEFAULT_VOLUME;
static uint8_t     savedBright   = LCD_BRIGHTNESS_DEFAULT_PCT;
static uint8_t     pendingVol    = AUDIO_DEFAULT_VOLUME;
static uint8_t     pendingBright = LCD_BRIGHTNESS_DEFAULT_PCT;
static bool        dirty         = false;
static uint32_t    lastChangeMs  = 0;

static uint8_t clampU8(uint8_t val, uint8_t minVal, uint8_t maxVal) {
  if (val < minVal) return minVal;
  if (val > maxVal) return maxVal;
  return val;
}

SettingsData loadSettings() {
  SettingsData data = { AUDIO_DEFAULT_VOLUME, LCD_BRIGHTNESS_DEFAULT_PCT };

  if (prefs.begin(SETTINGS_NVS_NAMESPACE, false)) {
    const uint8_t rawVol    = prefs.getUChar(KEY_VOLUME, AUDIO_DEFAULT_VOLUME);
    const uint8_t rawBright = prefs.getUChar(KEY_BRIGHT, LCD_BRIGHTNESS_DEFAULT_PCT);
    prefs.end();

    data.volume        = clampU8(rawVol, AUDIO_MIN_VOLUME, AUDIO_MAX_VOLUME);
    data.brightnessPct = clampU8(rawBright, LCD_BRIGHTNESS_MIN_PCT, LCD_BRIGHTNESS_MAX_PCT);
    Serial.printf("[CFG] Loaded vol=%u/%u (%u%%) bright=%u%%\n",
                  data.volume, AUDIO_MAX_VOLUME,
                  audioVolumeToPercent(data.volume), data.brightnessPct);
  } else {
    Serial.println(F("[CFG] ERROR: NVS open failed, using defaults."));
  }

  savedVol      = data.volume;
  savedBright   = data.brightnessPct;
  pendingVol    = data.volume;
  pendingBright = data.brightnessPct;
  dirty         = false;
  return data;
}

void notifySettingsChanged(uint8_t volume, uint8_t brightnessPct, uint32_t now) {
  pendingVol    = clampU8(volume, AUDIO_MIN_VOLUME, AUDIO_MAX_VOLUME);
  pendingBright = clampU8(brightnessPct, LCD_BRIGHTNESS_MIN_PCT, LCD_BRIGHTNESS_MAX_PCT);

  if (pendingVol == savedVol && pendingBright == savedBright) {
    dirty = false;
    return;
  }

  dirty        = true;
  lastChangeMs = now;
}

void updateSettingsPersistence(uint32_t now) {
  if (!dirty || (now - lastChangeMs < SETTINGS_SAVE_DELAY_MS)) {
    return;
  }

  if (pendingVol == savedVol && pendingBright == savedBright) {
    dirty = false;
    return;
  }

  if (!prefs.begin(SETTINGS_NVS_NAMESPACE, false)) {
    Serial.println(F("[CFG] ERROR: NVS save failed."));
    dirty = false;
    return;
  }

  bool ok = true;
  if (pendingVol != savedVol) {
    if (prefs.putUChar(KEY_VOLUME, pendingVol) == sizeof(uint8_t)) {
      savedVol = pendingVol;
    } else {
      ok = false;
    }
  }
  if (pendingBright != savedBright) {
    if (prefs.putUChar(KEY_BRIGHT, pendingBright) == sizeof(uint8_t)) {
      savedBright = pendingBright;
    } else {
      ok = false;
    }
  }
  prefs.end();

  dirty = false;
  if (ok) {
    Serial.printf("[CFG] Saved vol=%u/%u (%u%%) bright=%u%%\n",
                  savedVol, AUDIO_MAX_VOLUME,
                  audioVolumeToPercent(savedVol), savedBright);
  } else {
    Serial.println(F("[CFG] WARNING: partial NVS write failure."));
  }
}