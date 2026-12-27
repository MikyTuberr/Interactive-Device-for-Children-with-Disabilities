#pragma once
#include "GameMode.h"

class ReactionMode : public IGameMode {
public:
  const char* title() const override     { return "1. REAKCJA"; }
  const char* menuLabel() const override { return "1. REAKCJA"; }
  const char* menuDesc() const override  { return "Zlap swiatelko"; }
  const char* difficultyDesc(Difficulty diff) const override;

  void enter(Difficulty diff, uint32_t now) override;
  void exit() override;
  void update(uint32_t now) override;
  void onButton(uint8_t btnIndex, bool pressed, uint32_t now) override;
  void onMenuShort(MenuAction action, uint32_t now) override;
  bool isHudDirty() const override { return dirty; }
  void fillHud(HudView& out) override;

private:
  enum class State : uint8_t { TARGET_ACTIVE, CELEBRATE };
  void pickNextTarget(uint32_t now);

  Difficulty diff_          = Difficulty::EASY;
  State      state_         = State::TARGET_ACTIVE;
  uint8_t    targetBtn_     = 0;
  uint8_t    lastTarget_    = 255;
  uint8_t    colorIdx_      = 0;
  uint32_t   stateStartMs_  = 0;
  uint32_t   lastAnimMs_    = 0;
  uint32_t   lastHudTickMs_ = 0;
  uint32_t   hudNowMs_      = 0;
  uint32_t   hits_          = 0;
  uint32_t   streak_        = 0;
  uint32_t   lastRtMs_      = 0;
  uint64_t   totalRtMs_     = 0;
  bool       dirty          = true;
};

class ColorLearnMode : public IGameMode {
public:
  const char* title() const override     { return "2. KOLORY"; }
  const char* menuLabel() const override { return "2. KOLORY"; }
  const char* menuDesc() const override  { return "Sluchaj i wybierz"; }
  const char* difficultyDesc(Difficulty diff) const override;

  void enter(Difficulty diff, uint32_t now) override;
  void exit() override;
  void update(uint32_t now) override;
  void onButton(uint8_t btnIndex, bool pressed, uint32_t now) override;
  void onMenuShort(MenuAction action, uint32_t now) override;
  bool isHudDirty() const override { return dirty; }
  void fillHud(HudView& out) override;

private:
  enum class State : uint8_t { WAIT_ANSWER, CELEBRATE };
  void startRound(uint32_t now);
  void applyBoardLeds(uint32_t now);

  Difficulty diff_           = Difficulty::EASY;
  State      state_          = State::WAIT_ANSWER;
  uint8_t    btnColorIdx_[NUM_BUTTONS];
  bool       btnActive_[NUM_BUTTONS];
  bool       btnDimmed_[NUM_BUTTONS];
  uint8_t    targetBtn_      = 0;
  uint8_t    targetColor_    = 0;
  uint8_t    misses_         = 0;
  bool       pulseTarget_    = false;
  uint32_t   stateStartMs_   = 0;
  uint32_t   lastIdleMs_     = 0;
  uint32_t   repeatPromptAt_ = 0;
  uint32_t   lastAnimMs_     = 0;
  uint32_t   lastHudTickMs_  = 0;
  uint32_t   hudNowMs_       = 0;
  uint32_t   score_          = 0;
  uint32_t   streak_         = 0;
  bool       dirty           = true;
};

class MemoryMode : public IGameMode {
public:
  const char* title() const override     { return "3. PAMIEC"; }
  const char* menuLabel() const override { return "3. PAMIEC"; }
  const char* menuDesc() const override  { return "Powtorz sekwencje"; }
  const char* difficultyDesc(Difficulty diff) const override;

  void enter(Difficulty diff, uint32_t now) override;
  void exit() override;
  void update(uint32_t now) override;
  void onButton(uint8_t btnIndex, bool pressed, uint32_t now) override;
  void onMenuShort(MenuAction action, uint32_t now) override;
  bool isHudDirty() const override { return dirty; }
  void fillHud(HudView& out) override;

private:
  static constexpr uint8_t MAX_SEQ = 8;
  enum class State : uint8_t {
    PRE_SHOW,
    SHOW_ON,
    SHOW_OFF,
    WAIT_INPUT,
    LAST_NOTE_WAIT,
    RETRY_PAUSE,
    LEVEL_UP,
    GAME_WIN
  };

  void startReplay(uint32_t now);
  void generateSequence();

  Difficulty diff_         = Difficulty::EASY;
  State      state_        = State::PRE_SHOW;
  uint8_t    sequence_[MAX_SEQ];
  uint8_t    minLen_       = 1;
  uint8_t    maxLen_       = 4;
  uint8_t    currLen_      = 1;
  uint32_t   onMs_         = 900;
  uint32_t   offMs_        = 400;
  uint8_t    showIdx_      = 0;
  uint8_t    inputIdx_     = 0;
  uint8_t    retries_      = 0;
  uint8_t    flashBtn_     = 255;
  uint32_t   flashUntilMs_ = 0;
  uint32_t   stateStartMs_ = 0;
  uint32_t   lastAnimMs_   = 0;
  uint32_t   score_        = 0;
  bool       dirty         = true;
};

class FreePlayMode : public IGameMode {
public:
  const char* title() const override     { return "4. SWOBODNE"; }
  const char* menuLabel() const override { return "4. SWOBODNE"; }
  const char* menuDesc() const override  { return "Pianinko sensoryczne"; }
  const char* difficultyDesc(Difficulty diff) const override;
  bool hasDifficultySelect() const override { return false; }

  void enter(Difficulty diff, uint32_t now) override;
  void exit() override;
  void update(uint32_t now) override;
  void onButton(uint8_t btnIndex, bool pressed, uint32_t now) override;
  void onMenuShort(MenuAction action, uint32_t now) override;
  bool isHudDirty() const override { return dirty; }
  void fillHud(HudView& out) override;

private:
  uint32_t activeUntil_[NUM_BUTTONS];
  uint32_t activeDur_[NUM_BUTTONS];
  RgbColor activeColor_[NUM_BUTTONS];
  uint32_t lastAnimMs_ = 0;
  uint32_t pressCount_ = 0;
  bool     dirty       = true;
};

#if ENABLE_CLEAR_ALL_MODE
class ClearAllMode : public IGameMode {
public:
  const char* title() const override     { return "5. ZGAS WSZ"; }
  const char* menuLabel() const override { return "5. ZGAS WSZ"; }
  const char* menuDesc() const override  { return "Zgas wszystkie"; }
  const char* difficultyDesc(Difficulty diff) const override;

  void enter(Difficulty diff, uint32_t now) override;
  void exit() override;
  void update(uint32_t now) override;
  void onButton(uint8_t btnIndex, bool pressed, uint32_t now) override;
  void onMenuShort(MenuAction action, uint32_t now) override;
  bool isHudDirty() const override { return dirty; }
  void fillHud(HudView& out) override;

private:
  enum class State : uint8_t { PLAYING, ROUND_WIN };
  void startRound(uint32_t now);

  Difficulty diff_           = Difficulty::EASY;
  State      state_          = State::PLAYING;
  bool       lit_[NUM_BUTTONS];
  uint8_t    colorIdx_[NUM_BUTTONS];
  uint8_t    targetCount_    = 3;
  uint8_t    remaining_      = 0;
  uint8_t    cleared_        = 0;
  uint32_t   rounds_         = 0;
  uint32_t   stateStartMs_   = 0;
  uint32_t   lastAnimMs_     = 0;
  uint32_t   lastNoteMs_     = 0;
  bool       hasPlayedNote_  = false;
  bool       ledsDirty_      = false;
  bool       pendingNote_    = false;
  bool       pendingVictory_ = false;
  bool       dirty           = true;
};
#endif