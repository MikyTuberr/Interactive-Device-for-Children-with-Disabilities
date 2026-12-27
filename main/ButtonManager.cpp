#include "ButtonManager.h"
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ILI9341.h>

#define GRID_X(idx) (START_X + (((idx) % GRID_COLS) * COL_WIDTH))
#define GRID_Y(idx) (START_Y + (((idx) / GRID_COLS) * ROW_HEIGHT))

Button buttons[NUM_BUTTONS] = {
  {ButtonSource::PCF8574_EXPANDER, 0, 0, "B0", ILI9341_RED,     255, 0,   0,   GRID_X(0), GRID_Y(0), false, false, 0, 0},
  {ButtonSource::PCF8574_EXPANDER, 1, 1, "B1", ILI9341_BLUE,    0,   0,   255, GRID_X(1), GRID_Y(1), false, false, 0, 0},
  {ButtonSource::PCF8574_EXPANDER, 2, 2, "B2", ILI9341_GREEN,   0,   255, 0,   GRID_X(2), GRID_Y(2), false, false, 0, 0},
  // Middle row hardware mapping reversed: UI button 4 <-> PCF8574 P5, UI button 6 <-> PCF8574 P3
  {ButtonSource::PCF8574_EXPANDER, 5, 3, "B3", ILI9341_YELLOW,  255, 255, 0,   GRID_X(3), GRID_Y(3), false, false, 0, 0},
  {ButtonSource::PCF8574_EXPANDER, 4, 4, "B4", ILI9341_CYAN,    0,   255, 255, GRID_X(4), GRID_Y(4), false, false, 0, 0},
  {ButtonSource::PCF8574_EXPANDER, 3, 5, "B5", ILI9341_MAGENTA, 255, 0,   255, GRID_X(5), GRID_Y(5), false, false, 0, 0},
  {ButtonSource::PCF8574_EXPANDER, 6, 6, "B6", ILI9341_ORANGE,  255, 128, 0,   GRID_X(6), GRID_Y(6), false, false, 0, 0},
  {ButtonSource::PCF8574_EXPANDER, 7, 7, "B7", ILI9341_PINK,    255, 192, 203, GRID_X(7), GRID_Y(7), false, false, 0, 0},
  {ButtonSource::ESP32_GPIO, DIRECT_BTN_PIN, 8, "B8", ILI9341_WHITE, 255, 255, 255, GRID_X(8), GRID_Y(8), false, false, 0, 0}
};

struct MenuButton {
  const MenuAction action;
  const int8_t pin;
  bool isPressed;
  bool lastRawPressed;
  uint32_t lastDebounceTime;
};

static MenuButton menuButtons[] = {
  {MenuAction::UP,   MENU_BTN_UP_PIN,   false, false, 0},
  {MenuAction::OK,   MENU_BTN_OK_PIN,   false, false, 0},
  {MenuAction::DOWN, MENU_BTN_DOWN_PIN, false, false, 0}
};

static constexpr size_t MENU_BTN_COUNT = sizeof(menuButtons) / sizeof(menuButtons[0]);

static bool updateDebounce(bool rawPressed,
                           bool& lastRawPressed,
                           bool& stablePressed,
                           uint32_t& lastDebounceTime,
                           uint32_t debounceDelayMs,
                           uint32_t now) {
  if (rawPressed != lastRawPressed) {
    lastRawPressed   = rawPressed;
    lastDebounceTime = now;
  }

  if ((now - lastDebounceTime) >= debounceDelayMs && rawPressed != stablePressed) {
    stablePressed = rawPressed;
    return true;
  }

  return false;
}

bool initButtons() {
  Wire.beginTransmission(PCF_ADDR);
  Wire.write(0xFF);
  const uint8_t err = Wire.endTransmission();

  if (err == 0) {
    Serial.printf("[I2C] PCF8574 (0x%02X) OK.\n", PCF_ADDR);
  } else {
    Serial.printf("[I2C] PCF8574 (0x%02X) ERROR err=%u.\n", PCF_ADDR, err);
  }

  for (size_t i = 0; i < NUM_BUTTONS; i++) {
    if (buttons[i].source != ButtonSource::ESP32_GPIO) continue;
    if (buttons[i].hardwareId < 0) {
      Serial.printf("[BTN] %s disabled (pin=-1).\n", buttons[i].label);
      continue;
    }
    pinMode(buttons[i].hardwareId, INPUT_PULLUP);
    Serial.printf("[BTN] %s on GPIO%d (INPUT_PULLUP).\n", buttons[i].label, buttons[i].hardwareId);
  }

  return (err == 0);
}

void processButtons(uint8_t expanderState, bool expanderValid, ButtonCallback onChange) {
  const uint32_t now = millis();

  for (size_t i = 0; i < NUM_BUTTONS; i++) {
    Button& btn = buttons[i];
    bool rawPressed = false;

    if (btn.source == ButtonSource::PCF8574_EXPANDER) {
      if (!expanderValid) continue;
      rawPressed = ((expanderState & (1U << btn.hardwareId)) == 0);
    } else {
      if (btn.hardwareId < 0) continue;
      rawPressed = (digitalRead(btn.hardwareId) == LOW);
    }

    if (updateDebounce(rawPressed, btn.lastRawPressed, btn.isPressed,
                       btn.lastDebounceTime, MATRIX_DEBOUNCE_DELAY_MS, now)) {
      if (btn.isPressed) {
        btn.clickCount++;
      }
      if (onChange) {
        onChange(btn);
      }
    }
  }
}

void initMenuButtons() {
  for (size_t i = 0; i < MENU_BTN_COUNT; i++) {
    if (menuButtons[i].pin < 0) {
      Serial.printf("[MENU] %s disabled.\n", menuActionToStr(menuButtons[i].action));
      continue;
    }
    pinMode(menuButtons[i].pin, INPUT_PULLUP);
    Serial.printf("[MENU] %s on GPIO%d (INPUT_PULLUP).\n",
                  menuActionToStr(menuButtons[i].action), menuButtons[i].pin);
  }
}

void pollMenuButtons(MenuCallback onEvent) {
  const uint32_t now = millis();

  for (size_t i = 0; i < MENU_BTN_COUNT; i++) {
    MenuButton& btn = menuButtons[i];
    if (btn.pin < 0) continue;

    const bool rawPressed = (digitalRead(btn.pin) == LOW);
    if (updateDebounce(rawPressed, btn.lastRawPressed, btn.isPressed,
                       btn.lastDebounceTime, MENU_DEBOUNCE_DELAY_MS, now)) {
      if (onEvent) {
        onEvent(btn.action, btn.isPressed);
      }
    }
  }
}

const char* menuActionToStr(MenuAction action) {
  switch (action) {
    case MenuAction::UP:   return "UP";
    case MenuAction::OK:   return "OK";
    case MenuAction::DOWN: return "DOWN";
    default:               return "UNKNOWN";
  }
}