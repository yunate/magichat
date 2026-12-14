#pragma once

#include "llHookInputCapture.h"
#include <array>

namespace magichat::nativeWorker::desktopOverlay {

class BoardWakeKey {
public:
  void setKey(PhysicalKey key) {
    _key = key;
    resetSequence();
  }

  void resetSequence() { _hasPreviousPress = false; }

  bool onKeyboardEvent(const KeyboardEvent& event, bool isActive, ULONGLONG now) {
    const auto index = event.scanCode != 0
      ? (event.scanCode & 0xffu) + (event.isExtended ? 256u : 0u)
      : 512u + (event.virtualKey & 0xffu);
    const bool wasDown = _keysDown[index];
    _keysDown[index] = event.isDown;
    if (!event.isDown || wasDown) return false;
    const bool matches = _key.scanCode == 0 ? event.virtualKey == _key.virtualKey
      : event.scanCode == _key.scanCode && event.isExtended == _key.isExtended;
    if (matches && (isActive || (_hasPreviousPress && _previousKeyIndex == index && now - _previousPressTime < 300))) {
      resetSequence();
      return true;
    }
    _previousKeyIndex = index;
    _previousPressTime = now;
    _hasPreviousPress = true;
    return false;
  }

private:
  PhysicalKey _key{};
  std::array<bool, 768> _keysDown{};
  UINT _previousKeyIndex = 0;
  ULONGLONG _previousPressTime = 0;
  bool _hasPreviousPress = false;
};

}