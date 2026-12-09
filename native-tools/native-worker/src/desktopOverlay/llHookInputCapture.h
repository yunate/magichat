#pragma once

#include "input.h"
#include <functional>

namespace magichat::nativeWorker::desktopOverlay {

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