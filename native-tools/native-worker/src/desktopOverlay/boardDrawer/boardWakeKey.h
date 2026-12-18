#pragma once

#include "../graphics/llHookInputCapture.h"
#include <array>

namespace magichat::nativeWorker::desktopOverlay {

class BoardWakeKey {
public:
  void setKey(PhysicalKey key) {
    _key = key;
    resetSequence();
  }

  void resetSequence() { _hasPreviousPress = false; }

  bool isCtrlDown() const { return isKeyDown(0x1d, VK_CONTROL, VK_LCONTROL, VK_RCONTROL); }
  bool isAltDown() const { return isKeyDown(0x38, VK_MENU, VK_LMENU, VK_RMENU); }
  bool isShiftDown() const {
    return _keysDown[0x2a] || _keysDown[0x36] || _keysDown[512u + VK_SHIFT] ||
      _keysDown[512u + VK_LSHIFT] || _keysDown[512u + VK_RSHIFT];
  }

  bool onKeyboardEvent(const KeyboardEvent& event, ULONGLONG now) {
    const auto index = event.scanCode != 0
      ? (event.scanCode & 0xffu) + (event.isExtended ? 256u : 0u)
      : 512u + (event.virtualKey & 0xffu);
    const bool wasDown = _keysDown[index];
    _keysDown[index] = event.isDown;
    if (!event.isDown || wasDown) return false;
    const bool matches = _key.scanCode == 0 ? event.virtualKey == _key.virtualKey
      : event.scanCode == _key.scanCode && event.isExtended == _key.isExtended;
    if (matches && _hasPreviousPress && _previousKeyIndex == index && now - _previousPressTime < 300) {
      resetSequence();
      return true;
    }
    _previousKeyIndex = index;
    _previousPressTime = now;
    _hasPreviousPress = true;
    return false;
  }

private:
  bool isKeyDown(UINT scanCode, UINT genericKey, UINT leftKey, UINT rightKey) const {
    return _keysDown[scanCode] || _keysDown[scanCode + 256u] || _keysDown[512u + genericKey] ||
      _keysDown[512u + leftKey] || _keysDown[512u + rightKey];
  }

  PhysicalKey _key{};
  std::array<bool, 768> _keysDown{};
  UINT _previousKeyIndex = 0;
  ULONGLONG _previousPressTime = 0;
  bool _hasPreviousPress = false;
};

}