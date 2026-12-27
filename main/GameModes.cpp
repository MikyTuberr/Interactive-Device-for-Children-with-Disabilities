#include "GameModes.h"
#include "LedManager.h"
#include "AudioManager.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

static void copyStr(char* dst, size_t dstSize, const char* src) {
  if (dstSize == 0) return;
  strncpy(dst, src, dstSize - 1);
  dst[dstSize - 1] = '\0';
}

static void resetHud(HudView& out) {
  memset(&out, 0, sizeof(out));
  out.targetCell = 255;
  out.timerPct   = 255;
}

static void shuffleArray(uint8_t* arr, size_t n) {
  for (size_t i = n; i > 1; i--) {
    const size_t j    = static_cast<size_t>(random(static_cast<long>(i)));
    const uint8_t tmp = arr[i - 1];
    arr[i - 1]        = arr[j];
    arr[j]            = tmp;
  }
}

static uint8_t gentlePulse(uint32_t elapsedMs) {
  const uint32_t phase = elapsedMs % 1400U;
  const uint32_t tri   = (phase < 700U) ? phase : (1400U - phase);
  return static_cast<uint8_t>(125U + (tri * 130U) / 700U);
}

// =========================================================================
// 1. REACTION MODE
// =========================================================================
static void formatTimeoutDesc(char* dst, size_t dstSize, uint32_t ms) {
  const uint32_t whole = ms / 1000U;
  const uint32_t tenths = (ms % 1000U) / 100U;
  if (tenths == 0U) {
    snprintf(dst, dstSize, "Zmiana celu co %lu s", static_cast<unsigned long>(whole));
  } else {
    snprintf(dst, dstSize, "Zmiana celu co %lu.%lu s",
             static_cast<unsigned long>(whole), static_cast<unsigned long>(tenths));
  }
}

const char* ReactionMode::difficultyDesc(Difficulty diff) const {
  if (diff == Difficulty::EASY) return "Bez limitu czasu";
  // Separate static buffers because DisplayManager reads both descriptions into one struct
  if (diff == Difficulty::MEDIUM) {
    static char medDesc[28];
    formatTimeoutDesc(medDesc, sizeof(medDesc), REACTION_MED_TIMEOUT_MS);
    return medDesc;
  }
  static char hardDesc[28];
  formatTimeoutDesc(hardDesc, sizeof(hardDesc), REACTION_HARD_TIMEOUT_MS);
  return hardDesc;
}

void ReactionMode::enter(Difficulty diff, uint32_t now) {
  diff_       = diff;
  lastTarget_ = 255;
  hits_       = 0;
  streak_     = 0;
  lastRtMs_   = 0;
  totalRtMs_  = 0;
  pickNextTarget(now);
}

void ReactionMode::exit() {
  ledClear();
  ledFlush();
  audioStop();
}

void ReactionMode::pickNextTarget(uint32_t now) {
  uint8_t next = 0;
  do {
    next = static_cast<uint8_t>(random(NUM_BUTTONS));
  } while (next == lastTarget_);

  targetBtn_     = next;
  lastTarget_    = next;
  colorIdx_      = static_cast<uint8_t>(random(LEARN_COLOR_COUNT));
  state_         = State::TARGET_ACTIVE;
  stateStartMs_  = now;
  lastAnimMs_    = now;
  lastHudTickMs_ = now;
  hudNowMs_      = now;

  ledClear();
  ledSetButton(targetBtn_, COLOR_PALETTE[colorIdx_].led);
  ledFlush();
  dirty = true;
}

void ReactionMode::update(uint32_t now) {
  hudNowMs_ = now;

  if (state_ == State::TARGET_ACTIVE) {
    if (now - lastAnimMs_ >= 50U) {
      lastAnimMs_ = now;
      const uint8_t p = gentlePulse(now - stateStartMs_);
      ledClear();
      ledSetButton(targetBtn_, scaleColor(COLOR_PALETTE[colorIdx_].led, p));
      ledFlush();
    }

    if (diff_ != Difficulty::EASY) {
      if (now - lastHudTickMs_ >= 100U) {
        lastHudTickMs_ = now;
        dirty          = true;
      }

      const uint32_t timeoutMs = (diff_ == Difficulty::MEDIUM)
                                 ? REACTION_MED_TIMEOUT_MS
                                 : REACTION_HARD_TIMEOUT_MS;
      if (now - stateStartMs_ >= timeoutMs) {
        streak_ = 0;
        audioPlayTrack(AUDIO_TRACK_SOFT_TIMEOUT);
        pickNextTarget(now);
      }
    }
    return;
  }

  if (now - stateStartMs_ >= REACTION_CELEBRATE_MS) {
    pickNextTarget(now);
  }
}

void ReactionMode::onButton(uint8_t btnIndex, bool pressed, uint32_t now) {
  if (!pressed || state_ != State::TARGET_ACTIVE) return;
  if (btnIndex != targetBtn_) return;

  const uint32_t rt = now - stateStartMs_;
  lastRtMs_   = rt;
  totalRtMs_ += rt;
  hits_++;
  streak_++;

  state_        = State::CELEBRATE;
  stateStartMs_ = now;
  hudNowMs_     = now;
  audioPlayTrack(AUDIO_TRACK_CORRECT);

  ledSetAll(scaleColor(COLOR_PALETTE[colorIdx_].led, 90));
  ledSetButton(targetBtn_, COLOR_PALETTE[colorIdx_].led);
  ledFlush();
  dirty = true;
}

void ReactionMode::onMenuShort(MenuAction action, uint32_t now) {
  if (action == MenuAction::OK) {
    pickNextTarget(now);
  }
}

void ReactionMode::fillHud(HudView& out) {
  resetHud(out);
  copyStr(out.title, sizeof(out.title), title());

  if (state_ == State::CELEBRATE) {
    copyStr(out.prompt, sizeof(out.prompt), "BRAWO!");
    out.promptBg = rgbTo565(20, 175, 45);
    out.promptFg = rgbTo565(255, 255, 255);
    out.timerPct = 255;
  } else {
  snprintf(out.prompt, sizeof(out.prompt), "KLIKNIJ: %u", targetBtn_ + 1);
    out.promptBg = COLOR_PALETTE[colorIdx_].uiBg565;
    out.promptFg = COLOR_PALETTE[colorIdx_].uiFg565;

    const uint32_t elapsed = hudNowMs_ - stateStartMs_;
    if (diff_ == Difficulty::EASY) {
      copyStr(out.timerLabel, sizeof(out.timerLabel), "LIMIT CZASU: BRAK");
      out.timerPct = 255;
    } else {
      const uint32_t timeoutMs = (diff_ == Difficulty::MEDIUM)
                                 ? REACTION_MED_TIMEOUT_MS
                                 : REACTION_HARD_TIMEOUT_MS;
      const uint32_t rem = (elapsed >= timeoutMs) ? 0U : (timeoutMs - elapsed);
      snprintf(out.timerLabel, sizeof(out.timerLabel), "ZMIANA ZA: %lu s",
               static_cast<unsigned long>((rem + 999U) / 1000U));
      out.timerPct = static_cast<uint8_t>((rem * 100U) / timeoutMs);
      // Shift bar to orange-red during the final third of the countdown
      out.timerBarColor = (rem * 3U <= timeoutMs)
                          ? rgbTo565(255, 80, 40)
                          : rgbTo565(60, 210, 90);
    }
  }

  snprintf(out.metric1, sizeof(out.metric1), "WYNIK: %lu", static_cast<unsigned long>(hits_));
  if (hits_ > 0) {
    const uint32_t avg = static_cast<uint32_t>(totalRtMs_ / hits_);
    snprintf(out.metric2, sizeof(out.metric2), "SREDNI CZAS: %lu ms",
             static_cast<unsigned long>(avg));
    snprintf(out.metric3, sizeof(out.metric3), "OSTATNI: %lu ms",
             static_cast<unsigned long>(lastRtMs_));
    snprintf(out.metric4, sizeof(out.metric4), "SERIA: %lu   (%s)",
             static_cast<unsigned long>(streak_), difficultyToStr(diff_));
  } else {
    copyStr(out.metric2, sizeof(out.metric2), "SREDNI CZAS: --");
    copyStr(out.metric3, sizeof(out.metric3), "OSTATNI: --");
    snprintf(out.metric4, sizeof(out.metric4), "POZIOM: %s", difficultyToStr(diff_));
  }

  copyStr(out.footer, sizeof(out.footer), "OK: inny cel | Przytrzymaj OK: MENU");

  for (size_t i = 0; i < NUM_BUTTONS; i++) {
    out.cells[i] = (state_ == State::TARGET_ACTIVE && i == targetBtn_)
                   ? COLOR_PALETTE[colorIdx_].led
                   : (state_ == State::CELEBRATE ? scaleColor(COLOR_PALETTE[colorIdx_].led, 120) : COLOR_OFF);
  }
  out.targetCell = (state_ == State::TARGET_ACTIVE) ? targetBtn_ : 255;
  dirty = false;
}

// =========================================================================
// 2. COLOR LEARNING MODE
// =========================================================================
const char* ColorLearnMode::difficultyDesc(Difficulty diff) const {
  if (diff == Difficulty::EASY)   return "2 wybory (4 kolory)";
  if (diff == Difficulty::MEDIUM) return "4 wybory (6 kolorow)";
  return "6 wyborow (8 kolorow)";
}

void ColorLearnMode::enter(Difficulty diff, uint32_t now) {
  diff_   = diff;
  score_  = 0;
  streak_ = 0;
  startRound(now);
}

void ColorLearnMode::exit() {
  ledClear();
  ledFlush();
  audioStop();
}

void ColorLearnMode::startRound(uint32_t now) {
  uint8_t choiceCount = 2;
  uint8_t poolSize    = 4;
  if (diff_ == Difficulty::MEDIUM) {
    choiceCount = 4;
    poolSize    = 6;
  } else if (diff_ == Difficulty::HARD) {
    choiceCount = 6;
    poolSize    = LEARN_COLOR_COUNT;
  }

  uint8_t btnOrder[NUM_BUTTONS];
  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    btnOrder[i]     = i;
    btnActive_[i]   = false;
    btnDimmed_[i]   = false;
    btnColorIdx_[i] = 0;
  }
  shuffleArray(btnOrder, NUM_BUTTONS);

  uint8_t colOrder[LEARN_COLOR_COUNT];
  for (uint8_t i = 0; i < poolSize; i++) {
    colOrder[i] = i;
  }
  shuffleArray(colOrder, poolSize);

  for (uint8_t i = 0; i < choiceCount; i++) {
    const uint8_t b = btnOrder[i];
    btnActive_[b]   = true;
    btnColorIdx_[b] = colOrder[i];
  }

  const uint8_t tgtIdx = static_cast<uint8_t>(random(choiceCount));
  targetBtn_      = btnOrder[tgtIdx];
  targetColor_    = colOrder[tgtIdx];
  misses_         = 0;
  pulseTarget_    = false;
  repeatPromptAt_ = 0;
  state_          = State::WAIT_ANSWER;
  stateStartMs_   = now;
  lastIdleMs_     = now;
  lastAnimMs_     = now;
  lastHudTickMs_  = now;
  hudNowMs_       = now;

  applyBoardLeds(now);
  audioPlayTrack(COLOR_PALETTE[targetColor_].audioTrack);
  dirty = true;
}

void ColorLearnMode::applyBoardLeds(uint32_t now) {
  ledClear();
  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    if (!btnActive_[i]) continue;
    RgbColor c = COLOR_PALETTE[btnColorIdx_[i]].led;
    if (btnDimmed_[i]) {
      c = scaleColor(c, 28);
    } else if (pulseTarget_ && i == targetBtn_) {
      c = scaleColor(c, gentlePulse(now));
    }
    ledSetButton(i, c);
  }
  ledFlush();
}

void ColorLearnMode::update(uint32_t now) {
  hudNowMs_ = now;

  if (state_ == State::WAIT_ANSWER) {
    if (repeatPromptAt_ != 0 && static_cast<int32_t>(now - repeatPromptAt_) >= 0) {
      repeatPromptAt_ = 0;
      lastIdleMs_     = now;
      audioPlayTrack(COLOR_PALETTE[targetColor_].audioTrack);
      dirty = true;
    } else if (repeatPromptAt_ == 0 && (now - lastIdleMs_ >= COLOR_IDLE_REPEAT_MS)) {
      // Auto-repeat the spoken color name after inactivity
      lastIdleMs_ = now;
      audioPlayTrack(COLOR_PALETTE[targetColor_].audioTrack);
      dirty = true;
    }

    if (now - lastHudTickMs_ >= 100U) {
      lastHudTickMs_ = now;
      dirty          = true;
    }

    if (pulseTarget_ && (now - lastAnimMs_ >= 50U)) {
      lastAnimMs_ = now;
      applyBoardLeds(now);
    }
    return;
  }

  if (now - stateStartMs_ >= COLOR_CELEBRATE_MS) {
    startRound(now);
  }
}

void ColorLearnMode::onButton(uint8_t btnIndex, bool pressed, uint32_t now) {
  if (!pressed || state_ != State::WAIT_ANSWER) return;
  if (btnIndex >= NUM_BUTTONS || !btnActive_[btnIndex]) return;

  lastIdleMs_ = now; // Reset inactivity timer on any active press
  hudNowMs_   = now;

  if (btnIndex == targetBtn_) {
    score_++;
    streak_++;
    state_          = State::CELEBRATE;
    stateStartMs_   = now;
    repeatPromptAt_ = 0;
    audioPlayTrack(AUDIO_TRACK_CORRECT);

    ledSetAll(scaleColor(COLOR_PALETTE[targetColor_].led, 110));
    ledSetButton(targetBtn_, COLOR_PALETTE[targetColor_].led);
    ledFlush();
    dirty = true;
  } else if (!btnDimmed_[btnIndex]) {
    btnDimmed_[btnIndex] = true;
    misses_++;
    streak_ = 0;
    audioPlayTrack(AUDIO_TRACK_RETRY);

    if (misses_ >= 2) {
      pulseTarget_    = true;
      repeatPromptAt_ = now + COLOR_MISS_REPEAT_MS;
    }
    applyBoardLeds(now);
    dirty = true;
  }
}

void ColorLearnMode::onMenuShort(MenuAction action, uint32_t now) {
  if (action == MenuAction::OK && state_ == State::WAIT_ANSWER) {
    lastIdleMs_ = now;
    hudNowMs_   = now;
    audioPlayTrack(COLOR_PALETTE[targetColor_].audioTrack);
    dirty = true;
  }
}

void ColorLearnMode::fillHud(HudView& out) {
  resetHud(out);
  copyStr(out.title, sizeof(out.title), title());

  if (state_ == State::CELEBRATE) {
    copyStr(out.prompt, sizeof(out.prompt), "BRAWO!");
    out.promptBg = COLOR_PALETTE[targetColor_].uiBg565;
    out.promptFg = COLOR_PALETTE[targetColor_].uiFg565;
    out.timerPct = 255;
  } else {
    copyStr(out.prompt, sizeof(out.prompt), COLOR_PALETTE[targetColor_].nameAscii);
    out.promptBg = COLOR_PALETTE[targetColor_].uiBg565;
    out.promptFg = COLOR_PALETTE[targetColor_].uiFg565;

    const uint32_t elapsed = hudNowMs_ - lastIdleMs_;
    const uint32_t rem     = (elapsed >= COLOR_IDLE_REPEAT_MS)
                             ? 0U
                             : (COLOR_IDLE_REPEAT_MS - elapsed);
    snprintf(out.timerLabel, sizeof(out.timerLabel), "POWTORKA ZA: %lu s",
             static_cast<unsigned long>((rem + 999U) / 1000U));
    out.timerPct      = static_cast<uint8_t>((rem * 100U) / COLOR_IDLE_REPEAT_MS);
    out.timerBarColor = rgbTo565(40, 190, 230);
  }

  snprintf(out.metric1, sizeof(out.metric1), "WYNIK: %lu", static_cast<unsigned long>(score_));
  snprintf(out.metric2, sizeof(out.metric2), "SERIA: %lu", static_cast<unsigned long>(streak_));
  snprintf(out.metric3, sizeof(out.metric3), "POMYLKI: %u", misses_);
  snprintf(out.metric4, sizeof(out.metric4), "POZIOM: %s", difficultyToStr(diff_));
  copyStr(out.footer, sizeof(out.footer), "OK: powtorz kolor | Przytrzymaj OK: MENU");

  for (size_t i = 0; i < NUM_BUTTONS; i++) {
    if (state_ == State::CELEBRATE) {
      out.cells[i] = (i == targetBtn_)
                     ? COLOR_PALETTE[targetColor_].led
                     : scaleColor(COLOR_PALETTE[targetColor_].led, 90);
    } else if (btnActive_[i]) {
      out.cells[i] = btnDimmed_[i]
                     ? scaleColor(COLOR_PALETTE[btnColorIdx_[i]].led, 45)
                     : COLOR_PALETTE[btnColorIdx_[i]].led;
    } else {
      out.cells[i] = COLOR_OFF;
    }
  }
  out.targetCell = (state_ == State::WAIT_ANSWER && pulseTarget_) ? targetBtn_ : 255;
  dirty = false;
}

// =========================================================================
// 3. MEMORY MODE (Sequence + Piano)
// =========================================================================
const char* MemoryMode::difficultyDesc(Difficulty diff) const {
  if (diff == Difficulty::EASY)   return "1-4 kroki (wolno)";
  if (diff == Difficulty::MEDIUM) return "2-6 krokow (srednio)";
  return "3-8 krokow (szybko)";
}

void MemoryMode::enter(Difficulty diff, uint32_t now) {
  diff_  = diff;
  score_ = 0;
  if (diff_ == Difficulty::EASY) {
    minLen_ = 1; maxLen_ = 4; onMs_ = 900; offMs_ = 400;
  } else if (diff_ == Difficulty::MEDIUM) {
    minLen_ = 2; maxLen_ = 6; onMs_ = 650; offMs_ = 300;
  } else {
    minLen_ = 3; maxLen_ = 8; onMs_ = 450; offMs_ = 250;
  }
  currLen_  = minLen_;
  retries_  = 0;
  flashBtn_ = 255;
  generateSequence();
  startReplay(now);
}

void MemoryMode::exit() {
  ledClear();
  ledFlush();
  audioStop();
}

void MemoryMode::generateSequence() {
  for (uint8_t i = 0; i < MAX_SEQ; i++) {
    sequence_[i] = static_cast<uint8_t>(random(NUM_BUTTONS));
  }
}

void MemoryMode::startReplay(uint32_t now) {
  state_        = State::PRE_SHOW;
  stateStartMs_ = now;
  showIdx_      = 0;
  inputIdx_     = 0;
  flashBtn_     = 255;
  ledClear();
  ledFlush();
  dirty = true;
}

void MemoryMode::update(uint32_t now) {
  if (state_ == State::WAIT_INPUT && flashBtn_ != 255 &&
      static_cast<int32_t>(now - flashUntilMs_) >= 0) {
    flashBtn_ = 255;
    ledClear();
    ledFlush();
    dirty = true;
  }

  switch (state_) {
    case State::PRE_SHOW:
      if (now - stateStartMs_ >= 600U) {
        const uint8_t b = sequence_[showIdx_];
        state_        = State::SHOW_ON;
        stateStartMs_ = now;
        ledClear();
        ledSetButton(b, COLOR_PALETTE[b % LEARN_COLOR_COUNT].led);
        ledFlush();
        audioPlayTrack(AUDIO_TRACK_NOTE_BASE + b);
        dirty = true;
      }
      break;

    case State::SHOW_ON:
      if (now - stateStartMs_ >= onMs_) {
        state_        = State::SHOW_OFF;
        stateStartMs_ = now;
        ledClear();
        ledFlush();
        dirty = true;
      }
      break;

    case State::SHOW_OFF:
      if (now - stateStartMs_ >= offMs_) {
        showIdx_++;
        if (showIdx_ >= currLen_) {
          state_    = State::WAIT_INPUT;
          inputIdx_ = 0;
          dirty     = true;
        } else {
          const uint8_t b = sequence_[showIdx_];
          state_        = State::SHOW_ON;
          stateStartMs_ = now;
          ledClear();
          ledSetButton(b, COLOR_PALETTE[b % LEARN_COLOR_COUNT].led);
          ledFlush();
          audioPlayTrack(AUDIO_TRACK_NOTE_BASE + b);
          dirty = true;
        }
      }
      break;

    case State::LAST_NOTE_WAIT:
      // Let the final piano note finish before playing the success/victory SFX
      if (now - stateStartMs_ >= MEMORY_FINAL_NOTE_MS) {
        flashBtn_ = 255;
        if (currLen_ >= maxLen_) {
          state_        = State::GAME_WIN;
          stateStartMs_ = now;
          lastAnimMs_   = now;
          audioPlayTrack(AUDIO_TRACK_VICTORY);
        } else {
          currLen_++;
          retries_      = 0;
          state_        = State::LEVEL_UP;
          stateStartMs_ = now;
          ledSetAll({0, 140, 20});
          ledFlush();
          audioPlayTrack(AUDIO_TRACK_CORRECT);
        }
        dirty = true;
      }
      break;

    case State::RETRY_PAUSE:
    case State::LEVEL_UP:
      if (now - stateStartMs_ >= 1100U) {
        startReplay(now);
      }
      break;

    case State::GAME_WIN:
      if (now - lastAnimMs_ >= 50U) {
        lastAnimMs_ = now;
        const uint8_t base = static_cast<uint8_t>((now - stateStartMs_) / 8U);
        for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
          ledSetButton(i, wheelColor(static_cast<uint8_t>(base + i * 28U)));
        }
        ledFlush();
      }
      if (now - stateStartMs_ >= 2400U) {
        currLen_ = minLen_;
        retries_ = 0;
        generateSequence();
        startReplay(now);
      }
      break;

    case State::WAIT_INPUT:
    default:
      break;
  }
}

void MemoryMode::onButton(uint8_t btnIndex, bool pressed, uint32_t now) {
  if (!pressed || state_ != State::WAIT_INPUT) return;
  if (btnIndex >= NUM_BUTTONS) return;

  flashBtn_     = btnIndex;
  flashUntilMs_ = now + 260U;
  ledClear();
  ledSetButton(btnIndex, COLOR_PALETTE[btnIndex % LEARN_COLOR_COUNT].led);
  ledFlush();
  dirty = true;

  if (btnIndex == sequence_[inputIdx_]) {
    audioPlayTrack(AUDIO_TRACK_NOTE_BASE + btnIndex);
    inputIdx_++;
    if (inputIdx_ >= currLen_) {
      score_++;
      state_        = State::LAST_NOTE_WAIT;
      stateStartMs_ = now;
      flashUntilMs_ = now + MEMORY_FINAL_NOTE_MS;
    }
  } else {
    retries_++;
    if (retries_ >= 2 && currLen_ > minLen_) {
      currLen_--;
      retries_ = 0;
    }
    state_        = State::RETRY_PAUSE;
    stateStartMs_ = now;
    audioPlayTrack(AUDIO_TRACK_RETRY);

    const uint8_t expected = sequence_[inputIdx_];
    ledClear();
    ledSetButton(expected, scaleColor(COLOR_PALETTE[expected % LEARN_COLOR_COUNT].led, 170));
    ledFlush();
    dirty = true;
  }
}

void MemoryMode::onMenuShort(MenuAction action, uint32_t now) {
  if (action == MenuAction::OK && state_ == State::WAIT_INPUT) {
    startReplay(now);
  }
}

void MemoryMode::fillHud(HudView& out) {
  resetHud(out);
  copyStr(out.title, sizeof(out.title), title());

  switch (state_) {
    case State::PRE_SHOW:
    case State::SHOW_ON:
    case State::SHOW_OFF:
      copyStr(out.prompt, sizeof(out.prompt), "OGLADAJ...");
      out.promptBg = rgbTo565(30, 80, 180);
      out.promptFg = rgbTo565(255, 255, 255);
      break;
    case State::WAIT_INPUT:
    case State::LAST_NOTE_WAIT:
      copyStr(out.prompt, sizeof(out.prompt), "POWTORZ!");
      out.promptBg = rgbTo565(220, 140, 0);
      out.promptFg = rgbTo565(0, 0, 0);
      break;
    case State::RETRY_PAUSE:
      copyStr(out.prompt, sizeof(out.prompt), "ZOBACZ TU");
      out.promptBg = rgbTo565(170, 60, 40);
      out.promptFg = rgbTo565(255, 255, 255);
      break;
    case State::LEVEL_UP:
    case State::GAME_WIN:
      copyStr(out.prompt, sizeof(out.prompt), "BRAWO!");
      out.promptBg = rgbTo565(20, 175, 45);
      out.promptFg = rgbTo565(255, 255, 255);
      break;
  }

  snprintf(out.metric1, sizeof(out.metric1), "DLUGOSC: %u/%u", currLen_, maxLen_);
  snprintf(out.metric2, sizeof(out.metric2), "KROK: %u/%u", inputIdx_, currLen_);
  snprintf(out.metric3, sizeof(out.metric3), "WYNIK: %lu", static_cast<unsigned long>(score_));
  snprintf(out.metric4, sizeof(out.metric4), "POZIOM: %s", difficultyToStr(diff_));
  copyStr(out.footer, sizeof(out.footer), "OK: pokaz ponownie | Przytrzymaj OK: MENU");

  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    out.cells[i] = ledGetButton(i);
  }
  out.targetCell = (state_ == State::SHOW_ON) ? sequence_[showIdx_]
                 : (state_ == State::RETRY_PAUSE ? sequence_[inputIdx_] : 255);
  dirty = false;
}

// =========================================================================
// 4. FREE PLAY MODE (Sensory Piano - light wave only, no difficulty select)
// =========================================================================
const char* FreePlayMode::difficultyDesc(Difficulty diff) const {
  (void)diff;
  return "";
}

void FreePlayMode::enter(Difficulty diff, uint32_t now) {
  (void)diff;
  pressCount_ = 0;
  lastAnimMs_ = now;
  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    activeUntil_[i] = 0;
    activeDur_[i]   = 1;
    activeColor_[i] = COLOR_OFF;
  }
  ledClear();
  ledFlush();
  dirty = true;
}

void FreePlayMode::exit() {
  ledClear();
  ledFlush();
  audioStop();
}

void FreePlayMode::update(uint32_t now) {
  if (now - lastAnimMs_ < 40U) return;
  lastAnimMs_ = now;

  bool changed = false;
  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    if (activeUntil_[i] == 0) continue;
    if (static_cast<int32_t>(now - activeUntil_[i]) >= 0) {
      activeUntil_[i] = 0;
      ledSetButton(i, COLOR_OFF);
      changed = true;
    } else {
      const uint32_t rem  = activeUntil_[i] - now;
      const uint8_t scale = static_cast<uint8_t>((rem * 255U) / activeDur_[i]);
      ledSetButton(i, scaleColor(activeColor_[i], scale));
      changed = true;
    }
  }
  if (changed) {
    ledFlush();
    dirty = true;
  }
}

void FreePlayMode::onButton(uint8_t btnIndex, bool pressed, uint32_t now) {
  if (!pressed || btnIndex >= NUM_BUTTONS) return;
  pressCount_++;
  audioPlayTrack(AUDIO_TRACK_NOTE_BASE + btnIndex);

  const RgbColor col     = COLOR_PALETTE[btnIndex % LEARN_COLOR_COUNT].led;
  const uint32_t mainDur = 1500U;
  const uint32_t waveDur = 700U;

  activeColor_[btnIndex] = col;
  activeDur_[btnIndex]   = mainDur;
  activeUntil_[btnIndex] = now + mainDur;
  ledSetButton(btnIndex, col);

  // Soft wave on orthogonal neighbors
  const int8_t r     = btnIndex / 3;
  const int8_t c     = btnIndex % 3;
  const int8_t dr[4] = {-1, 1, 0, 0};
  const int8_t dc[4] = {0, 0, -1, 1};
  const RgbColor wave = scaleColor(col, 110);

  for (uint8_t k = 0; k < 4; k++) {
    const int8_t nr = r + dr[k];
    const int8_t nc = c + dc[k];
    if (nr < 0 || nr > 2 || nc < 0 || nc > 2) continue;
    const uint8_t nIdx = static_cast<uint8_t>(nr * 3 + nc);
    if (activeUntil_[nIdx] != 0 &&
        static_cast<int32_t>(activeUntil_[nIdx] - (now + waveDur)) > 0) {
      continue;
    }
    activeColor_[nIdx] = wave;
    activeDur_[nIdx]   = waveDur;
    activeUntil_[nIdx] = now + waveDur;
    ledSetButton(nIdx, wave);
  }

  ledFlush();
  dirty = true;
}

void FreePlayMode::onMenuShort(MenuAction action, uint32_t now) {
  (void)now;
  if (action == MenuAction::OK) {
    for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
      activeUntil_[i] = 0;
    }
    ledClear();
    ledFlush();
    audioPlayTrack(AUDIO_TRACK_MENU_TICK);
    dirty = true;
  }
}

void FreePlayMode::fillHud(HudView& out) {
  resetHud(out);
  copyStr(out.title, sizeof(out.title), title());
  copyStr(out.prompt, sizeof(out.prompt), "GRAJ SWOBODNIE");
  out.promptBg = rgbTo565(30, 120, 140);
  out.promptFg = rgbTo565(255, 255, 255);

  snprintf(out.metric1, sizeof(out.metric1), "KLIKNIEC: %lu", static_cast<unsigned long>(pressCount_));
  copyStr(out.metric2, sizeof(out.metric2), "EFEKT: fala swiatla");
  copyStr(out.footer, sizeof(out.footer), "OK: wyczysc diody | Przytrzymaj OK: MENU");

  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    out.cells[i] = ledGetButton(i);
  }
  dirty = false;
}

// =========================================================================
// 5. CLEAR ALL MODE (3x3 Scanning, short tick SFX to avoid multi-press dissonance)
// =========================================================================
#if ENABLE_CLEAR_ALL_MODE
const char* ClearAllMode::difficultyDesc(Difficulty diff) const {
  if (diff == Difficulty::EASY)   return "3 zapalone przyciski";
  if (diff == Difficulty::MEDIUM) return "5 zapalonych przyciskow";
  return "Wszystkie 9 przyciskow";
}

void ClearAllMode::enter(Difficulty diff, uint32_t now) {
  diff_   = diff;
  rounds_ = 0;
  if (diff_ == Difficulty::EASY)        targetCount_ = 3;
  else if (diff_ == Difficulty::MEDIUM) targetCount_ = 5;
  else                                  targetCount_ = 9;
  startRound(now);
}

void ClearAllMode::exit() {
  ledClear();
  ledFlush();
  audioStop();
}

void ClearAllMode::startRound(uint32_t now) {
  uint8_t order[NUM_BUTTONS];
  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    order[i] = i;
    lit_[i]  = false;
  }
  shuffleArray(order, NUM_BUTTONS);

  ledClear();
  for (uint8_t i = 0; i < targetCount_; i++) {
    const uint8_t b = order[i];
    lit_[b]      = true;
    colorIdx_[b] = i % LEARN_COLOR_COUNT;
    ledSetButton(b, COLOR_PALETTE[colorIdx_[b]].led);
  }
  ledFlush();

  remaining_      = targetCount_;
  cleared_        = 0;
  state_          = State::PLAYING;
  stateStartMs_   = now;
  lastAnimMs_     = now;
  lastNoteMs_     = 0;
  hasPlayedNote_  = false;
  ledsDirty_      = false;
  pendingNote_    = false;
  pendingVictory_ = false;
  dirty           = true;
}

void ClearAllMode::update(uint32_t now) {
  if (ledsDirty_) {
    ledFlush();
    ledsDirty_ = false;
  }

  if (pendingVictory_) {
    pendingVictory_ = false;
    pendingNote_    = false;
    audioPlayTrack(AUDIO_TRACK_VICTORY);
  } else if (pendingNote_) {
    pendingNote_ = false;
    if (AUDIO_TRACK_CLEAR_HIT > 0 &&
        (!hasPlayedNote_ || (now - lastNoteMs_ >= AUDIO_MIN_EFFECT_INTERVAL_MS))) {
      hasPlayedNote_ = true;
      lastNoteMs_    = now;
      audioPlayTrack(AUDIO_TRACK_CLEAR_HIT);
    }
  }

  if (state_ != State::ROUND_WIN) return;

  if (now - lastAnimMs_ >= 50U) {
    lastAnimMs_ = now;
    const uint8_t base = static_cast<uint8_t>((now - stateStartMs_) / 8U);
    for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
      ledSetButton(i, wheelColor(static_cast<uint8_t>(base + i * 28U)));
    }
    ledFlush();
    dirty = true;
  }

  if (now - stateStartMs_ >= 2200U) {
    startRound(now);
  }
}

void ClearAllMode::onButton(uint8_t btnIndex, bool pressed, uint32_t now) {
  if (!pressed || state_ != State::PLAYING) return;
  if (btnIndex >= NUM_BUTTONS || !lit_[btnIndex]) return;

  lit_[btnIndex] = false;
  cleared_++;
  remaining_--;
  ledSetButton(btnIndex, COLOR_OFF);
  ledsDirty_ = true;
  dirty      = true;

  if (remaining_ == 0) {
    rounds_++;
    state_          = State::ROUND_WIN;
    stateStartMs_   = now;
    lastAnimMs_     = now;
    pendingNote_    = false;
    pendingVictory_ = true;
  } else {
    pendingNote_ = true;
  }
}

void ClearAllMode::onMenuShort(MenuAction action, uint32_t now) {
  if (action == MenuAction::OK) {
    startRound(now);
  }
}

void ClearAllMode::fillHud(HudView& out) {
  resetHud(out);
  copyStr(out.title, sizeof(out.title), title());

  if (state_ == State::ROUND_WIN) {
    copyStr(out.prompt, sizeof(out.prompt), "WYGRANA!");
    out.promptBg = rgbTo565(20, 175, 45);
    out.promptFg = rgbTo565(255, 255, 255);
  } else {
    snprintf(out.prompt, sizeof(out.prompt), "ZOSTALO: %u", remaining_);
    out.promptBg = rgbTo565(130, 40, 180);
    out.promptFg = rgbTo565(255, 255, 255);
  }

  snprintf(out.metric1, sizeof(out.metric1), "RUNDY: %lu", static_cast<unsigned long>(rounds_));
  snprintf(out.metric2, sizeof(out.metric2), "POSTEP: %u/%u", cleared_, targetCount_);
  snprintf(out.metric4, sizeof(out.metric4), "POZIOM: %s", difficultyToStr(diff_));
  copyStr(out.footer, sizeof(out.footer), "OK: nowa plansza | Przytrzymaj OK: MENU");

  for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
    out.cells[i] = (state_ == State::ROUND_WIN) ? ledGetButton(i)
                 : (lit_[i] ? COLOR_PALETTE[colorIdx_[i]].led : COLOR_OFF);
  }
  dirty = false;
}
#endif