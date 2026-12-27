#pragma once
#include <stddef.h>
#include <stdint.h>
#include "Types.h"

void initLed();
void ledSetBrightness(uint8_t brightness);
uint8_t ledGetBrightness();

void ledClear();
void ledSetAll(RgbColor color);
void ledSetButton(uint8_t btnIndex, RgbColor color);
RgbColor ledGetButton(uint8_t btnIndex);
void ledFlush();