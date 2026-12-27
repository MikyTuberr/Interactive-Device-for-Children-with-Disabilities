#pragma once
#include <stddef.h>
#include <stdint.h>
#include "Config.h"

enum class ButtonSource : uint8_t {
  PCF8574_EXPANDER,
  ESP32_GPIO
};

enum class MenuAction : uint8_t {
  UP,
  OK,
  DOWN
};

struct Button {
  const ButtonSource source;
  const int8_t hardwareId;
  const uint8_t ledIndex;

  const char* label;
  const uint16_t uiColor;
  const uint8_t ledR;
  const uint8_t ledG;
  const uint8_t ledB;
  const int uiPosX;
  const int uiPosY;

  bool isPressed;
  bool lastRawPressed;
  uint32_t lastDebounceTime;
  uint32_t clickCount;
};

using ButtonCallback = void (*)(const Button& btn);
using MenuCallback   = void (*)(MenuAction action, bool pressed);

extern Button buttons[NUM_BUTTONS];

bool initButtons();
void processButtons(uint8_t expanderState, bool expanderValid, ButtonCallback onChange = nullptr);

void initMenuButtons();
void pollMenuButtons(MenuCallback onEvent);
const char* menuActionToStr(MenuAction action);