#include "mouseTraceWindow.h"
#include <ddbase/windows/ddmoudle_utils.h>
#include <ddwin/ddwindow_utils.hpp>
#include <exception>

namespace magichat::nativeWorker::desktopOverlay {

MouseTraceWindow::MouseTraceWindow() : ddnative_window(L"MagicHat Mouse Trace") {}

MouseTraceWindow::~MouseTraceWindow() { setActive(false); }

bool MouseTraceWindow::init_window() {
  if (m_hWnd) {
    return true;
  }

  if (!register_window_class()) {
    return false;
  }

  m_hWnd = CreateWindowExW(
    WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
    get_class_name(), m_title.c_str(), WS_POPUP, 0, 0, 1, 1,
    nullptr, nullptr, dd::ddmoudle_utils::get_moudleW(), this
  );

  return m_hWnd != nullptr;
}

void MouseTraceWindow::applyConfig(const MouseTrailConfig& config) {
  _config = config;
  if (_renderer) {
    _renderer->apply(config);
  }
  _syncResources();
}

void MouseTraceWindow::setActive(bool isActive) {
  _isActive = isActive;
  _syncResources();
}

void MouseTraceWindow::_syncResources() {
  if (_isActive && _config.isEnabled) {
    if (!_renderer) {
      _renderer = std::make_unique<MouseTraceRender>(_config);
    }
    native::requireWindows(init_window(), "Create mouse trace window");
    native::requireWindows(SetTimer(m_hWnd, 1, 10, nullptr) != 0, "Start mouse trace frame timer");
    _renderer->markDirty(true);
  } else {
    if (m_hWnd) {
      KillTimer(m_hWnd, 1);
      DestroyWindow(m_hWnd);
    }
    _renderer.reset();
  }
}

void MouseTraceWindow::onMouseEvent(const MouseEvent& event) {
  if (!_renderer) {
    return;
  }
  auto local = event;
  const auto position = _renderer->toLocal({event.positionX, event.positionY});
  local.positionX = position.x;
  local.positionY = position.y;
  _renderer->onMouseEvent(local);
}

void MouseTraceWindow::onKeyboardEvent(const KeyboardEvent& event) {
  if (_renderer) {
    _renderer->onKeyboardEvent(event);
  }
}

void MouseTraceWindow::draw() {
  if (!_renderer->draw(m_hWnd)) return;
  if (!dd::ddwindow_utils::is_show(m_hWnd)) ShowWindow(m_hWnd, SW_SHOWNOACTIVATE);
  native::requireWindows(dd::ddwindow_utils::raise_window(m_hWnd), "Raise mouse trace window");
}

bool MouseTraceWindow::win_proc(HWND window, UINT message, WPARAM word, LPARAM, LRESULT& result) {
  result = 0;
  try {
    switch (message) {
      case WM_NCHITTEST: result = HTTRANSPARENT; return true;
      case WM_MOUSEACTIVATE: result = MA_NOACTIVATE; return true;
      case WM_ERASEBKGND: result = 1; return true;
      case WM_PAINT: ValidateRect(window, nullptr); return true;
      case WM_TIMER:
        if (word != 1 || !_renderer) return false;
        draw();
        return true;
      case WM_DISPLAYCHANGE:
      case WM_DPICHANGED:
        if (_renderer) _renderer->updateDisplayBounds();
        return true;
      case WM_CLOSE: return true;
      case WM_NCDESTROY: m_hWnd = nullptr; return false;
      default: return false;
    }
  } catch (...) {
    std::terminate();
  }
}

}