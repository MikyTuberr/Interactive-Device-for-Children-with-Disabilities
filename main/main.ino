#include <Arduino.h>
#include <Wire.h>
#include "Config.h"
#include "Types.h"
#include "AudioManager.h"
#include "ButtonManager.h"
#include "DisplayManager.h"
#include "EncoderManager.h"
#include "LedManager.h"
#include "SettingsManager.h"
#include "GameModes.h"

// ==========================================
// GAME MODES (statically allocated, no heap)
// ==========================================
static ReactionMode   modeReaction;
static ColorLearnMode modeColor;
static MemoryMode     modeMemory;
static FreePlayMode   modeFree;
#if ENABLE_CLEAR_ALL_MODE
static ClearAllMode   modeClear;
#endif

static IGameMode* const ALL_MODES[] = {
  &modeReaction,
  &modeColor,
  &modeMemory,
  &modeFree,
#if ENABLE_CLEAR_ALL_MODE
  &modeClear
#endif
};

static constexpr size_t MODE_COUNT = sizeof(ALL_MODES) / sizeof(ALL_MODES[0]);
static MenuEntry menuEntries[MODE_COUNT];

// ==========================================
// APPLICATION STATE
// ==========================================
enum class AppState : uint8_t {
  MAIN_MENU,
  DIFFICULTY_SELECT,
  IN_GAME
};

static AppState   appState        = AppState::MAIN_MENU;
static uint8_t    menuCursor      = 0;
static uint8_t    selectedModeIdx = 0;
static uint8_t    diffCursor      = 0;
static Difficulty difficulty      = Difficulty::EASY;
static IGameMode* activeMode      = nullptr;

static uint32_t lastI2cPollMs     = 0;
static bool     pcfOk             = false;

static bool     okHeld            = false;
static bool     okLongFired       = false;
static uint32_t okDownMs          = 0;

static bool     forceRedraw       = true;
static uint32_t lastStatusMs      = 0;

static constexpr uint16_t COL_MENU_TITLE = rgbTo565(255, 210, 60);
static constexpr uint16_t COL_GAME_TITLE = rgbTo565(255, 255, 255);

static void syncLedBrightnessFromLcd(uint8_t lcdPct) {
  if (!BRIGHT_ENC_SCALES_LEDS) return;
  const uint32_t spanLcd = LCD_BRIGHTNESS_MAX_PCT - LCD_BRIGHTNESS_MIN_PCT;
  const uint32_t spanLed = LED_MAX_BRIGHTNESS - LED_MIN_BRIGHTNESS;
  const uint8_t ledVal = (spanLcd == 0)
    ? LED_DEFAULT_BRIGHTNESS
    : static_cast<uint8_t>(LED_MIN_BRIGHTNESS +
                           ((static_cast<uint32_t>(lcdPct - LCD_BRIGHTNESS_MIN_PCT) * spanLed) / spanLcd));
  ledSetBrightness(ledVal);
  ledFlush();
}

static void enterMenu() {
  if (activeMode) {
    activeMode->exit();
    activeMode = nullptr;
  }
  okHeld      = false;
  okLongFired = false;
  appState    = AppState::MAIN_MENU;
  forceRedraw = true;
  ledClear();
  ledFlush();
  audioPlayTrack(AUDIO_TRACK_MENU_TICK);
}

static void enterDifficultySelect(uint8_t modeIndex) {
  if (modeIndex >= MODE_COUNT) return;
  selectedModeIdx = modeIndex;
  diffCursor      = static_cast<uint8_t>(difficulty);
  appState        = AppState::DIFFICULTY_SELECT;
  forceRedraw     = true;
  audioPlayTrack(AUDIO_TRACK_MENU_TICK);
}

static void enterMode(uint8_t modeIndex) {
  if (modeIndex >= MODE_COUNT) return;
  activeMode  = ALL_MODES[modeIndex];
  okHeld      = false;
  okLongFired = false;
  appState    = AppState::IN_GAME;
  forceRedraw = true;
  activeMode->enter(difficulty, millis());
}

static void onGameButtonEvent(const Button& btn) {
  Serial.printf("[BTN] %s -> %s\n", btn.label, btn.isPressed ? "DOWN" : "UP");
  if (appState == AppState::IN_GAME && activeMode) {
    activeMode->onButton(btn.ledIndex, btn.isPressed, millis());
  }
}

static void onMenuButtonEvent(MenuAction action, bool pressed) {
  const uint32_t now = millis();

  if (appState == AppState::MAIN_MENU) {
    if (!pressed) return;
    if (action == MenuAction::UP) {
      menuCursor = (menuCursor == 0) ? static_cast<uint8_t>(MODE_COUNT - 1) : (menuCursor - 1);
      audioPlayTrack(AUDIO_TRACK_MENU_TICK);
    } else if (action == MenuAction::DOWN) {
      menuCursor = static_cast<uint8_t>((menuCursor + 1) % MODE_COUNT);
      audioPlayTrack(AUDIO_TRACK_MENU_TICK);
    } else if (action == MenuAction::OK) {
      if (ALL_MODES[menuCursor]->hasDifficultySelect()) {
        enterDifficultySelect(menuCursor);
      } else {
        enterMode(menuCursor);
      }
    }
    return;
  }

  if (appState == AppState::DIFFICULTY_SELECT) {
    if (!pressed) return;
    if (action == MenuAction::UP) {
      diffCursor = (diffCursor == 0) ? 3U : (diffCursor - 1U);
      audioPlayTrack(AUDIO_TRACK_MENU_TICK);
    } else if (action == MenuAction::DOWN) {
      diffCursor = static_cast<uint8_t>((diffCursor + 1U) % 4U);
      audioPlayTrack(AUDIO_TRACK_MENU_TICK);
    } else if (action == MenuAction::OK) {
      if (diffCursor == 3) {
        enterMenu();
      } else {
        difficulty = static_cast<Difficulty>(diffCursor);
        enterMode(selectedModeIdx);
      }
    }
    return;
  }

  // In game: short OK triggers mode action; long OK (>= MENU_LONG_PRESS_MS) returns to menu
  if (action == MenuAction::OK) {
    if (pressed) {
      okHeld      = true;
      okLongFired = false;
      okDownMs    = now;
    } else if (okHeld) {
      okHeld = false;
      if (!okLongFired && activeMode) {
        activeMode->onMenuShort(MenuAction::OK, now);
      }
    }
    return;
  }

  if (pressed && activeMode) {
    activeMode->onMenuShort(action, now);
  }
}

static void onEncoderEvent(EncoderId id, int32_t delta) {
  if (id == EncoderId::BRIGHTNESS) {
    const uint8_t oldPct = displayGetBrightness();
    int32_t pct = static_cast<int32_t>(oldPct) + delta * LCD_BRIGHTNESS_STEP_PCT;
    if (pct < LCD_BRIGHTNESS_MIN_PCT) pct = LCD_BRIGHTNESS_MIN_PCT;
    if (pct > LCD_BRIGHTNESS_MAX_PCT) pct = LCD_BRIGHTNESS_MAX_PCT;
    const uint8_t newPct = static_cast<uint8_t>(pct);

    if (newPct != oldPct) {
      displaySetBrightness(newPct);
      syncLedBrightnessFromLcd(newPct);
      notifySettingsChanged(audioGetVolume(), newPct, millis());
    }
  } else if (id == EncoderId::VOLUME) {
    const uint8_t oldVol = audioGetVolume();
    int32_t vol = static_cast<int32_t>(oldVol) + delta * AUDIO_VOLUME_STEP;
    if (vol < AUDIO_MIN_VOLUME) vol = AUDIO_MIN_VOLUME;
    if (vol > AUDIO_MAX_VOLUME) vol = AUDIO_MAX_VOLUME;
    const uint8_t newVol = static_cast<uint8_t>(vol);

    if (newVol != oldVol) {
      audioSetVolume(newVol);
      notifySettingsChanged(newVol, displayGetBrightness(), millis());
    }
  }
}

static bool pollPcf8574(uint8_t& outState) {
  const uint8_t got = Wire.requestFrom(PCF_ADDR, static_cast<uint8_t>(1));
  if (got != 1) return false;
  outState = Wire.read();
  return true;
}

void setup() {
  Serial.begin(115200);
  randomSeed(esp_random());

  for (size_t i = 0; i < MODE_COUNT; i++) {
    menuEntries[i].title = ALL_MODES[i]->menuLabel();
    menuEntries[i].desc  = ALL_MODES[i]->menuDesc();
  }

  const SettingsData saved = loadSettings();

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setTimeOut(I2C_TIMEOUT_MS);

  pcfOk = initButtons();
  initMenuButtons();
  initLed();
  initDisplay(saved.brightnessPct);
  syncLedBrightnessFromLcd(displayGetBrightness());
  initEncoders();
  initAudio(saved.volume);

  appState    = AppState::MAIN_MENU;
  forceRedraw = true;

  Serial.printf("[SYS] Ready. Version %s\n", APP_VERSION);
}

void loop() {
  updateAudio();
  pollEncoders(onEncoderEvent);
  updateSettingsPersistence(millis());
  pollMenuButtons(onMenuButtonEvent);

  const uint32_t afterMenuMs = millis();
  if (appState == AppState::IN_GAME && okHeld && !okLongFired &&
      (afterMenuMs - okDownMs >= MENU_LONG_PRESS_MS)) {
    okLongFired = true;
    enterMenu();
  }

  if (afterMenuMs - lastI2cPollMs >= I2C_POLL_RATE_MS) {
    lastI2cPollMs = afterMenuMs;
    uint8_t expState = 0xFF;
    const bool valid = pollPcf8574(expState);
    if (valid != pcfOk) {
      pcfOk = valid;
      Serial.printf("[I2C] PCF8574 %s\n", pcfOk ? "RECOVERED" : "LOST");
    }
    processButtons(expState, valid, onGameButtonEvent);
  }

  const uint32_t frameNow = millis();
  const bool isMainMenu   = (appState == AppState::MAIN_MENU);
  const char* barTitle    = isMainMenu
    ? "WYBIERZ TRYB"
    : (appState == AppState::DIFFICULTY_SELECT
        ? ALL_MODES[selectedModeIdx]->title()
        : (activeMode ? activeMode->title() : "GRA"));
  const uint16_t barColor = isMainMenu ? COL_MENU_TITLE : COL_GAME_TITLE;

  if (forceRedraw || (frameNow - lastStatusMs >= 100U)) {
    lastStatusMs = frameNow;
    displayDrawStatusBar(barTitle, barColor,
                         audioVolumeToPercent(audioGetVolume()),
                         displayGetBrightness(), forceRedraw);
  }

  if (appState == AppState::MAIN_MENU) {
    displayDrawMenu(menuEntries, MODE_COUNT, menuCursor, forceRedraw);
    forceRedraw = false;
  } else if (appState == AppState::DIFFICULTY_SELECT) {
    const IGameMode* m = ALL_MODES[selectedModeIdx];
    const DiffScreenInfo info = {
      m->title(),
      {
        m->difficultyDesc(Difficulty::EASY),
        m->difficultyDesc(Difficulty::MEDIUM),
        m->difficultyDesc(Difficulty::HARD)
      }
    };
    displayDrawDifficultySelect(info, diffCursor, forceRedraw);
    forceRedraw = false;
  } else if (activeMode) {
    activeMode->update(frameNow);
    if (forceRedraw || activeMode->isHudDirty()) {
      HudView hud;
      activeMode->fillHud(hud);
      displayDrawHud(hud, forceRedraw);
      forceRedraw = false;
    }
  }
}