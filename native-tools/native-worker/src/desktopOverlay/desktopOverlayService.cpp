#include "desktopOverlayService.h"
#include "llHookInputCapture.h"
#include "render.h"
#include "mouseTraceDrawer.h"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace magichat::nativeWorker {

DesktopOverlayService::DesktopOverlayService() = default;
DesktopOverlayService::~DesktopOverlayService() { releaseResources(); }

std::optional<Bytes> DesktopOverlayService::onMessage(MessageId id, const Bytes& message) {
  if (id == MessageId::MOUSE_TRAIL_UPDATE_CONFIG) {
    return handleUpdateConfig(message);
  }

  return std::nullopt;
}

Bytes DesktopOverlayService::handleUpdateConfig(const Bytes& message) {
  auto config = decodeConfig(message);
  if (config.mouseTrailConfig.isEnabled) {
    if (_window != nullptr) {
      apply(config);
    } else {
      createResources(config);
    }
  } else {
    releaseResources();
  }
  return {};
}

void DesktopOverlayService::createResources(const desktopOverlay::Config& config) {
  try {
    _renderer = std::make_unique<desktopOverlay::Render>();
    _renderer->addDrawer(std::make_unique<desktopOverlay::MouseTraceDrawer>(config));
    _input = std::make_unique<desktopOverlay::LLHookInputCapture>(
      [this](const desktopOverlay::MouseEvent& event) { _renderer->onMouseEvent(event); },
      [this](const desktopOverlay::KeyboardEvent& input) { _renderer->onKeyboardEvent(input); },
      [this] { fail(); });
    registerWindowClass();
    createOverlayWindow();
    native::requireWindows(SetTimer(_window.get(), 1, 10, nullptr) != 0,
      "Start desktop overlay frame timer");
  } catch (...) {
    releaseResources();
    throw;
  }
}

void DesktopOverlayService::registerWindowClass() {
  _windowClassName = L"MagicHat.DesktopOverlay." + std::to_wstring(GetCurrentThreadId());
  WNDCLASSEXW description{};
  description.cbSize = sizeof(description);
  description.lpfnWndProc = windowProc;
  description.hInstance = GetModuleHandleW(nullptr);
  description.lpszClassName = _windowClassName.c_str();
  _windowClass.reset(RegisterClassExW(&description), description.hInstance);
  native::requireWindows(_windowClass.get() != 0, "Register desktop overlay window class");
}

void DesktopOverlayService::createOverlayWindow() {
  _window.reset(CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
    _windowClassName.c_str(), L"MagicHat Desktop Overlay", WS_POPUP, 0, 0, 1, 1,
    nullptr, nullptr, GetModuleHandleW(nullptr), this));
  native::requireWindows(_window != nullptr, "Create desktop overlay overlay");
}

void DesktopOverlayService::releaseResources() {
  if (_window != nullptr) KillTimer(_window.get(), 1);
  _input.reset();
  _window.reset();
  _windowClass.reset();
  _windowClassName.clear();
  _renderer.reset();
}

void DesktopOverlayService::apply(const desktopOverlay::Config& config) {
  _renderer->apply(config);
}

void DesktopOverlayService::fail() {
  const auto error = std::current_exception();
  releaseResources();
  try { std::rethrow_exception(error); }
  catch (const std::exception& cause) {
    std::cerr << "Desktop overlay runtime failed: " << cause.what() << '\n';
  } catch (...) {
    std::cerr << "Desktop overlay runtime failed.\n";
  }
  std::_Exit(EXIT_FAILURE);
}

void DesktopOverlayService::draw() {
  _renderer->draw(_window.get());
}

LRESULT CALLBACK DesktopOverlayService::windowProc(HWND window, UINT message, WPARAM word, LPARAM data) {
  if (message == WM_NCCREATE) {
    const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(data);
    SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
  }

  auto* service = reinterpret_cast<DesktopOverlayService*>(GetWindowLongPtrW(window, GWLP_USERDATA));
  if (message == WM_NCHITTEST) return HTTRANSPARENT;
  if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
  if (message == WM_ERASEBKGND) return 1;
  if (message == WM_PAINT) { ValidateRect(window, nullptr); return 0; }
  if ((message == WM_DISPLAYCHANGE || message == WM_DPICHANGED) && service != nullptr) {
    if (service->_renderer != nullptr) service->_renderer->updateDisplayBounds();
    return 0;
  }
  if (message == WM_CLOSE && service != nullptr) {
    service->releaseResources();
    return 0;
  }

  if (message == WM_TIMER && word == 1 && service != nullptr && service->_renderer != nullptr) {
    try {
      service->draw();
    } catch (...) {
      service->fail();
    }
    return 0;
  }
  return DefWindowProcW(window, message, word, data);
}

desktopOverlay::Config DesktopOverlayService::decodeConfig(const Bytes& message) {
  constexpr std::size_t HEADER_LENGTH = 20;
  if (message.size() < HEADER_LENGTH + 1) {
    throw std::runtime_error("Incomplete desktop overlay configuration.");
  }
  const auto keyLength = static_cast<std::size_t>(message[3]);
  if (message[0] > 1 || message[1] > 1 || message[2] > 1
      || keyLength == 0 || keyLength > 64 || message.size() != HEADER_LENGTH + keyLength) {
    throw std::runtime_error("Invalid desktop overlay configuration header.");
  }
  std::string triggerKey(message.begin() + HEADER_LENGTH, message.end());
  const auto isLetter = [](char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
  };
  if (!isLetter(triggerKey.front()) || triggerKey == "Unidentified"
      || !std::all_of(triggerKey.begin(), triggerKey.end(), [&](char character) {
        return isLetter(character) || (character >= '0' && character <= '9');
      })) {
    throw std::runtime_error("Invalid desktop overlay physical key code.");
  }
  const auto color = readUInt32(message, 4);
  const auto width = readUInt32(message, 8);
  const auto duration = readUInt32(message, 12);
  const auto opacity = readUInt32(message, 16);
  if (color > 0xffffff || width < 1 || width > 24
      || duration < 100 || duration > 2000 || opacity < 10 || opacity > 100) {
    throw std::runtime_error("Invalid desktop overlay appearance configuration.");
  }
  return {{
    message[0] != 0,
    static_cast<desktopOverlay::TriggerMode>(message[1]),
    std::move(triggerKey),
    color,
    width,
    duration,
    opacity,
    message[2] != 0,
  }};
}
}