#pragma once
#include <stdint.h>
#include "Types.h"
#include "ButtonManager.h"

class IGameMode {
public:
  virtual ~IGameMode() = default;

  virtual const char* title() const = 0;
  virtual const char* menuLabel() const = 0;
  virtual const char* menuDesc() const = 0;
  virtual const char* difficultyDesc(Difficulty diff) const = 0;
  virtual bool hasDifficultySelect() const { return true; }

  virtual void enter(Difficulty diff, uint32_t now) = 0;
  virtual void exit() = 0;
  virtual void update(uint32_t now) = 0;
  virtual void onButton(uint8_t btnIndex, bool pressed, uint32_t now) = 0;
  virtual void onMenuShort(MenuAction action, uint32_t now) = 0;

  virtual bool isHudDirty() const = 0;
  virtual void fillHud(HudView& out) = 0;
  
};