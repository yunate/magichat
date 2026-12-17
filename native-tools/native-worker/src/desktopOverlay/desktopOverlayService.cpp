#include "desktopOverlayService.h"
#include "llHookInputCapture.h"
#include "render.h"
#include "mouseTraceDrawer.h"
#include "boardDrawer/boardDrawer.h"
#include "ddbase/windows/ddmoudle_utils.h"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <utility>

namespace magichat::nativeWorker {

DesktopOverlayService::DesktopOverlayService() : ddnative_window(L"MagicHat Desktop Overlay") {}
DesktopOverlayService::~DesktopOverlayService() { _releaseResources(); }

std::optional<std::string> DesktopOverlayService::onMessage(MessageId id, const std::string& message) {
  if (id != MessageId::MOUSE_TRAIL_UPDATE_CONFIG && id != MessageId::DESKTOP_BOARD_UPDATE_CONFIG) return std::nullopt;
  auto config = desktopOverlay::decodeConfig(id, message, _config);
  if (config.mouseTrailConfig.isEnabled || config.boardConfig) {
    if (m_hWnd) _renderer->apply(config);
    else _createResources(config);
  } else {
    _releaseResources();
  }
  _config = std::move(config);
  return std::string{};
}

bool DesktopOverlayService::init_window() {
  if (m_hWnd) return true;
  if (!register_window_class()) return false;
  m_hWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
    get_class_name(), m_title.c_str(), WS_POPUP, 0, 0, 1, 1,
    nullptr, nullptr, dd::ddmoudle_utils::get_moudleW(), this);
  return m_hWnd != nullptr;
}

void DesktopOverlayService::_createResources(const desktopOverlay::Config& config) {
  try {
    _renderer = std::make_unique<desktopOverlay::Render>();
    _renderer->addDrawer(std::make_unique<desktopOverlay::BoardDrawer>(config, *_renderer, *this));
    _renderer->addDrawer(std::make_unique<desktopOverlay::MouseTraceDrawer>(config));
    native::requireWindows(init_window(), "Create desktop overlay window");
    native::requireWindows(SetTimer(m_hWnd, 1, 10, nullptr) != 0, "Start desktop overlay frame timer");
    _input = std::make_unique<desktopOverlay::LLHookInputCapture>(
      [this](const desktopOverlay::MouseEvent& event) { return _renderer->onMouseEvent(event); },
      [this](const desktopOverlay::KeyboardEvent& input) { return _renderer->onKeyboardEvent(input); },
      [this] { _fail(); });
  } catch (...) {
    _releaseResources();
    throw;
  }
}

void DesktopOverlayService::_releaseResources() {
  const auto previousCursor = _windowConfig.cursor;
  _windowConfig = {};
  if (previousCursor != _windowConfig.cursor) _applyCursor();
  if (m_hWnd) KillTimer(m_hWnd, 1);
  _input.reset();
  if (m_hWnd) DestroyWindow(m_hWnd);
  _renderer.reset();
  _hasInputSurface = false;
}

void DesktopOverlayService::_fail() {
  const auto error = std::current_exception();
  _releaseResources();
  try { std::rethrow_exception(error); }
  catch (const std::exception& cause) {
    std::cerr << "Desktop overlay runtime failed: " << cause.what() << '\n';
  } catch (...) {
    std::cerr << "Desktop overlay runtime failed.\n";
  }
  std::_Exit(EXIT_FAILURE);
}

void DesktopOverlayService::_draw() {
  _renderer->draw(m_hWnd);
  _applyWindowConfig();
}

void DesktopOverlayService::setWindowConfig(const desktopOverlay::WindowConfig& config) {
  const bool hasCursorChanged = _windowConfig.cursor != config.cursor;
  _windowConfig = config;
  if (config.isTransparent) {
    _hasInputSurface = false;
    if (m_hWnd) _applyWindowConfig();
  }
  if (hasCursorChanged && m_hWnd) _applyCursor();
}

bool DesktopOverlayService::hasInputSurface() const { return _hasInputSurface; }

void DesktopOverlayService::_applyCursor() {
  SetCursor(_windowConfig.cursor);
}

void DesktopOverlayService::_applyWindowConfig() {
  const auto style = GetWindowLongPtrW(m_hWnd, GWL_EXSTYLE);
  const auto nextStyle = _windowConfig.isTransparent ? style | WS_EX_TRANSPARENT : style & ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT);
  if (nextStyle != style) {
    native::requireWindows(SetWindowLongPtrW(m_hWnd, GWL_EXSTYLE, nextStyle) != 0,
      "Update desktop overlay input style");
  }
  _hasInputSurface = !_windowConfig.isTransparent;
}

bool DesktopOverlayService::win_proc(HWND window, UINT message, WPARAM word, LPARAM data, LRESULT& result) {
  result = 0;
  if (_hasInputSurface && message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) return true;
  try {
    switch (message) {
      case WM_NCHITTEST:
        result = _hasInputSurface ? HTCLIENT : HTTRANSPARENT;
        return true;
      case WM_SETCURSOR:
        if (LOWORD(data) != HTCLIENT) return false;
        _applyCursor();
        result = TRUE;
        return true;
      case WM_MOUSEACTIVATE:
        result = MA_NOACTIVATE;
        return true;
      case WM_ERASEBKGND:
        result = 1;
        return true;
      case WM_PAINT:
        ValidateRect(window, nullptr);
        return true;
      case WM_DISPLAYCHANGE:
      case WM_DPICHANGED:
        if (_renderer) _renderer->updateDisplayBounds();
        return true;
      case WM_CLOSE:
        _releaseResources();
        return true;
      case WM_NCDESTROY:
        m_hWnd = nullptr;
        return false;
      case WM_TIMER:
        if (word != 1 || !_renderer) return false;
        _draw();
        return true;
      default:
        return false;
    }
  } catch (...) {
    _fail();
    return true;
  }
}

}