#pragma once

#include "windowsResources.h"
#include <functional>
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

// Low-level hooks support input interception; this implementation only observes and forwards input.
// Capturing input from elevated apps requires elevation as well, unless UIAccess is granted.
class LLHookInputCapture {
public:
  LLHookInputCapture(
    std::function<void(const MouseEvent&)> onMouseEvent,
    std::function<void(const KeyboardEvent&)> onKeyboardEvent,
    std::function<void()> onError
  );
  ~LLHookInputCapture();

private:
  static LRESULT CALLBACK mouseProcedure(int code, WPARAM message, LPARAM data);
  static LRESULT CALLBACK keyboardProcedure(int code, WPARAM message, LPARAM data);

  inline static thread_local LLHookInputCapture* _current = nullptr;
  std::function<void(const MouseEvent&)> _onMouseEvent;
  std::function<void(const KeyboardEvent&)> _onKeyboardEvent;
  std::function<void()> _onError;
  native::OwnedHook _mouseHook;
  native::OwnedHook _keyboardHook;
};

}