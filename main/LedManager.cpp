#include "LedManager.h"
#include "Config.h"
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

static Adafruit_NeoPixel pixels(PIXEL_NUM, PIXEL_PIN, NEO_GRB + NEO_KHZ800);
static RgbColor logicalBuffer[PIXEL_NUM];
static uint32_t lastSentPacked[PIXEL_NUM];
static uint8_t  currentBrightness = LED_DEFAULT_BRIGHTNESS;
static bool     forceDirty        = true;

void initLed() {
  pixels.begin();
  // Keep hardware brightness at 255 and scale in software to avoid
  // destructive precision loss inside Adafruit_NeoPixel::setBrightness().
  pixels.setBrightness(255);
  currentBrightness = LED_DEFAULT_BRIGHTNESS;

  for (size_t i = 0; i < PIXEL_NUM; i++) {
    logicalBuffer[i]  = COLOR_OFF;
    lastSentPacked[i] = 0;
    pixels.setPixelColor(i, 0);
  }
  pixels.show();
  forceDirty = false;

  Serial.printf("[LED] Init OK (pin=%u count=%u brightness=%u).\n",
                PIXEL_PIN, static_cast<unsigned>(PIXEL_NUM), currentBrightness);
}

void ledSetBrightness(uint8_t brightness) {
  if (brightness != currentBrightness) {
    currentBrightness = brightness;
    forceDirty = true;
  }
}

uint8_t ledGetBrightness() {
  return currentBrightness;
}

void ledClear() {
  for (size_t i = 0; i < PIXEL_NUM; i++) {
    logicalBuffer[i] = COLOR_OFF;
  }
}

void ledSetAll(RgbColor color) {
  for (size_t i = 0; i < NUM_BUTTONS; i++) {
    ledSetButton(static_cast<uint8_t>(i), color);
  }
}

void ledSetButton(uint8_t btnIndex, RgbColor color) {
  if (btnIndex >= NUM_BUTTONS) return;
  const uint8_t physIdx = LED_INDEX_MAP[btnIndex];
  if (physIdx >= PIXEL_NUM) return;
  logicalBuffer[physIdx] = color;
}

RgbColor ledGetButton(uint8_t btnIndex) {
  if (btnIndex >= NUM_BUTTONS) return COLOR_OFF;
  const uint8_t physIdx = LED_INDEX_MAP[btnIndex];
  if (physIdx >= PIXEL_NUM) return COLOR_OFF;
  return logicalBuffer[physIdx];
}

void ledFlush() {
  bool anyChanged = false;

  for (size_t i = 0; i < PIXEL_NUM; i++) {
    const RgbColor scaled = scaleColor(logicalBuffer[i], currentBrightness);
    const uint32_t packed = pixels.Color(scaled.r, scaled.g, scaled.b);

    if (forceDirty || lastSentPacked[i] != packed) {
      lastSentPacked[i] = packed;
      pixels.setPixelColor(i, packed);
      anyChanged = true;
    }
  }

  forceDirty = false;
  if (anyChanged) {
    pixels.show();
  }
}