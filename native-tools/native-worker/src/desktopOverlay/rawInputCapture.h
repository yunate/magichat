#pragma once

#include "input.h"
#include <functional>

namespace magichat::nativeWorker::desktopOverlay {

// Retained for reference; DesktopOverlayService uses LLHookInputCapture.
// Raw Input only observes device input; it cannot modify or suppress input delivery.
// In the tested non-elevated setup, WM_INPUT stops when an elevated app is foreground.
// RIDEV_INPUTSINK enables background delivery, not elevation or UIAccess.
class RawInputCapture {
public:
  RawInputCapture(
    std::function<void(const MouseEvent&)> onMouseEvent,
    std::function<void(const KeyboardEvent&)> onKeyboardEvent,
    std::function<void()> onError
  );

private:
  class DeviceRegistration {
  public:
    explicit DeviceRegistration(USHORT usage) : _usage(usage) {}
    ~DeviceRegistration();
    DeviceRegistration(const DeviceRegistration&) = delete;
    DeviceRegistration& operator=(const DeviceRegistration&) = delete;
    void registerTo(HWND window);

  private:
    USHORT _usage;
    bool _isRegistered = false;
  };

  void readInput(HRAWINPUT handle);
  void onMouseInput(const RAWMOUSE& input);
  void onKeyboardInput(const RAWKEYBOARD& input);
  static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM word, LPARAM data);

  std::function<void(const MouseEvent&)> _onMouseEvent;
  std::function<void(const KeyboardEvent&)> _onKeyboardEvent;
  std::function<void()> _onError;
  native::OwnedWindowClass _windowClass;
  native::OwnedWindow _window;
  DeviceRegistration _mouseRegistration{0x02};
  DeviceRegistration _keyboardRegistration{0x06};
};

}