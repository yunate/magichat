#pragma once

#include "windowsResources.h"
#include <string_view>

namespace magichat::nativeWorker::desktopOverlay {

struct PhysicalKey {
  UINT scanCode;
  bool isExtended;
  UINT virtualKey;
};

PhysicalKey physicalKey(std::string_view code);

enum class MouseEventType { MOVE, BUTTON_DOWN, BUTTON_UP, WHEEL, HORIZONTAL_WHEEL };
enum class MouseButton { NONE, LEFT, RIGHT, MIDDLE, X1, X2 };

struct MouseEvent {
  MouseEventType type;
  LONG positionX;
  LONG positionY;
  MouseButton button = MouseButton::NONE;
  int wheelDelta = 0;
};

struct KeyboardEvent {
  UINT scanCode;
  UINT virtualKey;
  bool isExtended;
  bool isDown;
};

}