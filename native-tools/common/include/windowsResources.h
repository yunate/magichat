#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace magichat::native {

inline void requireWindows(BOOL successful, const char* operation) {
  if (!successful) {
    const auto code = GetLastError();
    throw std::runtime_error(std::string(operation) + " failed (" + std::to_string(code) + ").");
  }
}

struct DcDeleter { void operator()(HDC handle) const { DeleteDC(handle); } };
struct BitmapDeleter { void operator()(HBITMAP handle) const { DeleteObject(handle); } };
struct HookDeleter { void operator()(HHOOK handle) const { UnhookWindowsHookEx(handle); } };
struct WindowDeleter {
  void operator()(HWND window) const noexcept { DestroyWindow(window); }
};

using OwnedDc = std::unique_ptr<std::remove_pointer_t<HDC>, DcDeleter>;
using OwnedBitmap = std::unique_ptr<std::remove_pointer_t<HBITMAP>, BitmapDeleter>;
using OwnedHook = std::unique_ptr<std::remove_pointer_t<HHOOK>, HookDeleter>;
using OwnedWindow = std::unique_ptr<std::remove_pointer_t<HWND>, WindowDeleter>;

class OwnedWindowClass {
public:
  OwnedWindowClass() = default;
  ~OwnedWindowClass() { reset(); }

  OwnedWindowClass(const OwnedWindowClass&) = delete;
  OwnedWindowClass& operator=(const OwnedWindowClass&) = delete;

  ATOM get() const noexcept { return _atom; }

  void reset(ATOM atom = 0, HINSTANCE instance = nullptr) noexcept {
    if (_atom != 0) {
      const auto classIdentifier = reinterpret_cast<LPCWSTR>(static_cast<ULONG_PTR>(_atom));
      UnregisterClassW(classIdentifier, _instance);
    }
    _atom = atom;
    _instance = instance;
  }

private:
  ATOM _atom = 0;
  HINSTANCE _instance = nullptr;
};

}