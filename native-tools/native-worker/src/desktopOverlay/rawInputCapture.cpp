#include "rawInputCapture.h"

#include <cstddef>
#include <utility>

namespace magichat::nativeWorker::desktopOverlay {

using magichat::native::requireWindows;

RawInputCapture::DeviceRegistration::~DeviceRegistration() {
  if (_isRegistered) {
    const RAWINPUTDEVICE device{0x01, _usage, RIDEV_REMOVE, nullptr};
    RegisterRawInputDevices(&device, 1, sizeof(device));
  }
}

void RawInputCapture::DeviceRegistration::registerTo(HWND window) {
  const RAWINPUTDEVICE device{0x01, _usage, RIDEV_INPUTSINK, window};
  requireWindows(RegisterRawInputDevices(&device, 1, sizeof(device)), "Register mouse trail raw input device");
  _isRegistered = true;
}

RawInputCapture::RawInputCapture(
  std::function<void(const MouseEvent&)> onMouseEvent,
  std::function<void(const KeyboardEvent&)> onKeyboardEvent,
  std::function<void()> onError
)
  : _onMouseEvent(std::move(onMouseEvent)), _onKeyboardEvent(std::move(onKeyboardEvent)), _onError(std::move(onError)) {
  const auto className = L"MagicHat.DesktopOverlay.RawInput." + std::to_wstring(GetCurrentThreadId());
  WNDCLASSEXW description{};
  description.cbSize = sizeof(description);
  description.lpfnWndProc = windowProc;
  description.hInstance = GetModuleHandleW(nullptr);
  description.lpszClassName = className.c_str();
  _windowClass.reset(RegisterClassExW(&description), description.hInstance);
  requireWindows(_windowClass.get() != 0, "Register mouse trail raw input window class");
  _window.reset(CreateWindowExW(0, className.c_str(), L"", 0, 0, 0, 0, 0,
    HWND_MESSAGE, nullptr, description.hInstance, this));
  requireWindows(_window != nullptr, "Create mouse trail raw input window");
  _mouseRegistration.registerTo(_window.get());
  _keyboardRegistration.registerTo(_window.get());
}

void RawInputCapture::readInput(HRAWINPUT handle) {
  RAWINPUT input{};
  UINT size = sizeof(input);
  const auto received = GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER));
  requireWindows(received != static_cast<UINT>(-1), "Read mouse trail raw input");
  if (received < sizeof(RAWINPUTHEADER) || input.header.dwSize != received || received > sizeof(input)) {
    throw std::runtime_error("Invalid mouse trail raw input size.");
  }
  if (input.header.dwType == RIM_TYPEMOUSE) {
    if (received < offsetof(RAWINPUT, data) + sizeof(RAWMOUSE)) {
      throw std::runtime_error("Incomplete mouse trail raw mouse input.");
    }
    onMouseInput(input.data.mouse);
  } else if (input.header.dwType == RIM_TYPEKEYBOARD) {
    if (received < offsetof(RAWINPUT, data) + sizeof(RAWKEYBOARD)) {
      throw std::runtime_error("Incomplete mouse trail raw keyboard input.");
    }
    onKeyboardInput(input.data.keyboard);
  }
}

void RawInputCapture::onMouseInput(const RAWMOUSE& input) {
  POINT position{};
  requireWindows(GetCursorPos(&position), "Read mouse trail raw input cursor position");
  if (input.lLastX != 0 || input.lLastY != 0 || (input.usFlags & MOUSE_MOVE_ABSOLUTE) != 0) {
    _onMouseEvent({MouseEventType::MOVE, position.x, position.y});
  }
  struct ButtonMapping {
    USHORT flag;
    MouseEventType type;
    MouseButton button;
  };
  constexpr ButtonMapping BUTTONS[]{
    {RI_MOUSE_LEFT_BUTTON_DOWN, MouseEventType::BUTTON_DOWN, MouseButton::LEFT},
    {RI_MOUSE_LEFT_BUTTON_UP, MouseEventType::BUTTON_UP, MouseButton::LEFT},
    {RI_MOUSE_RIGHT_BUTTON_DOWN, MouseEventType::BUTTON_DOWN, MouseButton::RIGHT},
    {RI_MOUSE_RIGHT_BUTTON_UP, MouseEventType::BUTTON_UP, MouseButton::RIGHT},
    {RI_MOUSE_MIDDLE_BUTTON_DOWN, MouseEventType::BUTTON_DOWN, MouseButton::MIDDLE},
    {RI_MOUSE_MIDDLE_BUTTON_UP, MouseEventType::BUTTON_UP, MouseButton::MIDDLE},
    {RI_MOUSE_BUTTON_4_DOWN, MouseEventType::BUTTON_DOWN, MouseButton::X1},
    {RI_MOUSE_BUTTON_4_UP, MouseEventType::BUTTON_UP, MouseButton::X1},
    {RI_MOUSE_BUTTON_5_DOWN, MouseEventType::BUTTON_DOWN, MouseButton::X2},
    {RI_MOUSE_BUTTON_5_UP, MouseEventType::BUTTON_UP, MouseButton::X2},
  };
  for (const auto& mapping : BUTTONS) {
    if ((input.usButtonFlags & mapping.flag) != 0) {
      _onMouseEvent({mapping.type, position.x, position.y, mapping.button});
    }
  }
  const auto wheelDelta = static_cast<SHORT>(input.usButtonData);
  if ((input.usButtonFlags & RI_MOUSE_WHEEL) != 0) {
    _onMouseEvent({MouseEventType::WHEEL, position.x, position.y, MouseButton::NONE, wheelDelta});
  }
  if ((input.usButtonFlags & RI_MOUSE_HWHEEL) != 0) {
    _onMouseEvent({MouseEventType::HORIZONTAL_WHEEL, position.x, position.y, MouseButton::NONE, wheelDelta});
  }
}

void RawInputCapture::onKeyboardInput(const RAWKEYBOARD& input) {
  if (input.VKey == 255 || input.MakeCode == KEYBOARD_OVERRUN_MAKE_CODE) return;
  const KeyboardEvent keyboard{input.MakeCode, input.VKey, (input.Flags & RI_KEY_E0) != 0,
    (input.Flags & RI_KEY_BREAK) == 0};
  _onKeyboardEvent(keyboard);
}

LRESULT CALLBACK RawInputCapture::windowProc(HWND window, UINT message, WPARAM word, LPARAM data) {
  if (message == WM_NCCREATE) {
    const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(data);
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
  }
  auto* capture = reinterpret_cast<RawInputCapture*>(GetWindowLongPtrW(window, GWLP_USERDATA));
  if (message == WM_INPUT && capture != nullptr) {
    try {
      capture->readInput(reinterpret_cast<HRAWINPUT>(data));
    } catch (...) {
      capture->_onError();
    }
  }
  return DefWindowProcW(window, message, word, data);
}

}