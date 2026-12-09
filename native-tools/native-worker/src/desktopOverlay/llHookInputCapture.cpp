#include "llHookInputCapture.h"

#include <utility>

namespace magichat::nativeWorker::desktopOverlay {

using magichat::native::requireWindows;

LLHookInputCapture::LLHookInputCapture(
  std::function<void(const MouseEvent&)> onMouseEvent,
  std::function<void(const KeyboardEvent&)> onKeyboardEvent,
  std::function<void()> onError
)
  : _onMouseEvent(std::move(onMouseEvent)), _onKeyboardEvent(std::move(onKeyboardEvent)), _onError(std::move(onError)) {
  _current = this;
  _mouseHook.reset(SetWindowsHookExW(WH_MOUSE_LL, mouseProcedure, GetModuleHandleW(nullptr), 0));
  requireWindows(_mouseHook != nullptr, "Install mouse trail mouse hook");
  _keyboardHook.reset(SetWindowsHookExW(WH_KEYBOARD_LL, keyboardProcedure, GetModuleHandleW(nullptr), 0));
  requireWindows(_keyboardHook != nullptr, "Install mouse trail keyboard hook");
}

LLHookInputCapture::~LLHookInputCapture() { _current = nullptr; }

LRESULT CALLBACK LLHookInputCapture::mouseProcedure(int code, WPARAM message, LPARAM data) {
  if (code == HC_ACTION && _current != nullptr) {
    try {
      const auto& input = *reinterpret_cast<const MSLLHOOKSTRUCT*>(data);
      MouseEvent event{MouseEventType::MOVE, input.pt.x, input.pt.y};
      switch (message) {
      case WM_MOUSEMOVE: break;
      case WM_LBUTTONDOWN: event.type = MouseEventType::BUTTON_DOWN; event.button = MouseButton::LEFT; break;
      case WM_LBUTTONUP: event.type = MouseEventType::BUTTON_UP; event.button = MouseButton::LEFT; break;
      case WM_RBUTTONDOWN: event.type = MouseEventType::BUTTON_DOWN; event.button = MouseButton::RIGHT; break;
      case WM_RBUTTONUP: event.type = MouseEventType::BUTTON_UP; event.button = MouseButton::RIGHT; break;
      case WM_MBUTTONDOWN: event.type = MouseEventType::BUTTON_DOWN; event.button = MouseButton::MIDDLE; break;
      case WM_MBUTTONUP: event.type = MouseEventType::BUTTON_UP; event.button = MouseButton::MIDDLE; break;
      case WM_XBUTTONDOWN:
      case WM_XBUTTONUP:
        event.type = message == WM_XBUTTONDOWN ? MouseEventType::BUTTON_DOWN : MouseEventType::BUTTON_UP;
        event.button = HIWORD(input.mouseData) == XBUTTON1 ? MouseButton::X1 : MouseButton::X2;
        break;
      case WM_MOUSEWHEEL:
      case WM_MOUSEHWHEEL:
        event.type = message == WM_MOUSEWHEEL ? MouseEventType::WHEEL : MouseEventType::HORIZONTAL_WHEEL;
        event.wheelDelta = static_cast<SHORT>(HIWORD(input.mouseData));
        break;
      default: return CallNextHookEx(nullptr, code, message, data);
      }
      _current->_onMouseEvent(event);
    } catch (...) { _current->_onError(); }
  }
  return CallNextHookEx(nullptr, code, message, data);
}

LRESULT CALLBACK LLHookInputCapture::keyboardProcedure(int code, WPARAM message, LPARAM data) {
  if (code == HC_ACTION && _current != nullptr) {
    try {
      const auto& input = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(data);
      const KeyboardEvent keyboard{input.scanCode, input.vkCode, (input.flags & LLKHF_EXTENDED) != 0,
        message == WM_KEYDOWN || message == WM_SYSKEYDOWN};
      _current->_onKeyboardEvent(keyboard);
    } catch (...) { _current->_onError(); }
  }
  return CallNextHookEx(nullptr, code, message, data);
}

}