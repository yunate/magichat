#include "boardWindow.h"
#include "../../app.h"
#include "../../workerProtocol.h"
#include <ddbase/windows/ddmoudle_utils.h>
#include <ddwin/ddwindow_utils.hpp>
#include <dwmapi.h>
#include <exception>
#include <utility>

#pragma comment(lib, "dwmapi.lib")

namespace magichat::nativeWorker::desktopOverlay {
namespace {

constexpr ULONGLONG RAISE_INTERVAL_MS = 250;

void setToolbarOwner(HWND toolbar, HWND owner) {
  SetLastError(ERROR_SUCCESS);
  const auto previous = SetWindowLongPtrW(toolbar, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(owner));
  native::requireWindows(previous != 0 || GetLastError() == ERROR_SUCCESS, "Set desktop board toolbar owner");
}

}

BoardWindow::BoardWindow(std::function<void(bool)> onActiveChange)
  : ddnative_window(L"MagicHat Desktop Board"), _onActiveChange(std::move(onActiveChange)) {
  _wakeKey.setKey(physicalKey(_config.wakeKey));
}

BoardWindow::~BoardWindow() { setActive(false); }

void BoardWindow::applyConfig(const BoardConfig& config) {
  if (config.toolbarHandle != _config.toolbarHandle || config.toolbarProcessId != _config.toolbarProcessId) {
    _detachToolbar();
  }
  _config = config;
  _wakeKey.setKey(physicalKey(config.wakeKey));
  if (_renderer) {
    _renderer->apply(config);
    _attachToolbar();
    return;
  }
  _syncResources();
}

bool BoardWindow::init_window() {
  if (m_hWnd) return true;
  if (!register_window_class()) return false;
  m_hWnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
    get_class_name(), m_title.c_str(), WS_POPUP, 0, 0, 1, 1,
    nullptr, nullptr, dd::ddmoudle_utils::get_moudleW(), this);
  return m_hWnd != nullptr;
}

void BoardWindow::finishCurrentOperation() {
  if (_renderer) {
    _renderer->finishCurrentOperation();
  }
}

void BoardWindow::undo() {
  if (_renderer) {
    _renderer->undo();
  }
}

void BoardWindow::redo() {
  if (_renderer) {
    _renderer->redo();
  }
}

void BoardWindow::setNextNumber(unsigned value) {
  if (_renderer) {
    _renderer->setNextNumber(value);
  }
}

void BoardWindow::setActive(bool isActive) {
  _isActive = isActive;
  _syncResources();
  _wakeKey.resetSequence();
}

void BoardWindow::_syncResources() {
  if (_isActive) {
    if (!_renderer) {
      _renderer = std::make_unique<BoardRender>(_config, [this](HCURSOR cursor) { setCursor(cursor); });
      _publishedNumber = 0;
    }
    native::requireWindows(init_window(), "Create desktop board window");
    _attachToolbar();
    native::requireWindows(SetTimer(m_hWnd, 1, 10, nullptr) != 0, "Start desktop board frame timer");
    _renderer->setIdleCursor();
    _renderer->markDirty(true);
  } else {
    _pressedButtons = 0;
    _activateText = false;
    setCursor(LoadCursorW(nullptr, IDC_ARROW));
    if (m_hWnd) {
      _detachToolbar();
      KillTimer(m_hWnd, 1);
      DestroyWindow(m_hWnd);
    }
    _renderer.reset();
  }
}

void BoardWindow::_attachToolbar() {
  if (_toolbarHwnd) {
    return;
  }
  const auto toolbar = static_cast<HWND>(ULongToHandle(_config.toolbarHandle));
  DWORD processId = 0;
  if (!toolbar || !GetWindowThreadProcessId(toolbar, &processId) || processId != _config.toolbarProcessId) {
    return;
  }
  const BOOL disableTransitions = TRUE;
  (void)DwmSetWindowAttribute(toolbar, DWMWA_TRANSITIONS_FORCEDISABLED,
    &disableTransitions, sizeof(disableTransitions));
  setToolbarOwner(toolbar, m_hWnd);
  _toolbarHwnd = toolbar;
  native::requireWindows(ShowWindowAsync(toolbar, SW_SHOWNOACTIVATE), "Show desktop board toolbar");
}

void BoardWindow::_detachToolbar() {
  const auto toolbar = std::exchange(_toolbarHwnd, nullptr);
  if (toolbar && GetWindow(toolbar, GW_OWNER) == m_hWnd) {
    native::requireWindows(ShowWindowAsync(toolbar, SW_HIDE), "Hide desktop board toolbar");
    setToolbarOwner(toolbar, nullptr);
  }
}

bool BoardWindow::_hitToolbar(POINT position) const {
  return _toolbarHwnd && GetAncestor(WindowFromPoint(position), GA_ROOT) == _toolbarHwnd;
}

bool BoardWindow::_routeToToolbar(const MouseEvent& event) {
  if (_pressedButtons == 0) {
    _isToolbarGesture = _hitToolbar({event.positionX, event.positionY});
  }
  const auto mask = 1u << static_cast<unsigned>(event.button);
  if (event.type == MouseEventType::BUTTON_DOWN) {
    _pressedButtons |= mask;
  } else if (event.type == MouseEventType::BUTTON_UP) {
    _pressedButtons &= ~mask;
  }
  return _isToolbarGesture;
}

bool BoardWindow::onMouseEvent(const MouseEvent& event) {
  if (!_isActive) {
    return false;
  }
  const bool firstDown = _pressedButtons == 0 && event.type == MouseEventType::BUTTON_DOWN;
  if (_routeToToolbar(event)) {
    if (firstDown) {
      _renderer->onToolbarPress();
    }
    return false;
  }
  auto local = event;
  const auto position = _renderer->toLocal({event.positionX, event.positionY});
  local.positionX = position.x;
  local.positionY = position.y;
  const bool textDown = firstDown && !_renderer->acceptsKeyboardInput() &&
    ((event.button == MouseButton::LEFT && _config.left == BoardOperationType::TEXT) ||
     (event.button == MouseButton::RIGHT && _config.right == BoardOperationType::TEXT)) &&
    WindowFromPoint({event.positionX, event.positionY}) == m_hWnd;
  _renderer->onMouseEvent(local);
  _activateText = textDown && !_renderer->acceptsKeyboardInput();
  return !_activateText;
}

bool BoardWindow::onKeyboardEvent(const KeyboardEvent& event) {
  if (_wakeKey.onKeyboardEvent(event, GetTickCount64())) {
    _onActiveChange(!_isActive);
    return true;
  }
  if (_renderer && _renderer->acceptsKeyboardInput()) {
    if (_renderer->isComposing()) {
      return false;
    }
    const bool shortcut = _wakeKey.isCtrlDown() && !_wakeKey.isAltDown();
    if (event.virtualKey == VK_ESCAPE || (shortcut && (event.virtualKey == 'B' || event.virtualKey == 'I' || event.virtualKey == 'U'))) {
      if (event.isDown) {
        _renderer->onKeyboardEvent(event);
      }
      return true;
    }
    if (shortcut && event.virtualKey == VK_RETURN) {
      if (event.isDown) {
        _renderer->finishCurrentOperation();
      }
      return true;
    }
    return false;
  }
  if (!_isActive) return false;
  if ((event.virtualKey == 'Z' || event.virtualKey == 'Y') &&
      _wakeKey.isCtrlDown() && !_wakeKey.isShiftDown() && !_wakeKey.isAltDown()) {
    if (event.isDown) {
      if (event.virtualKey == 'Z') {
        undo();
      } else {
        redo();
      }
    }
  } else {
    _renderer->onKeyboardEvent(event);
  }
  return true;
}

void BoardWindow::setCursor(HCURSOR cursor) {
  _cursor = cursor;
  if (m_hWnd) SetCursor(cursor);
}

void BoardWindow::draw() {
  const auto number = nextNumber();
  if (_publishedNumber != number && App::get_instance().hasSocket()) {
    const auto id = static_cast<dd::u32>(HostMessageId::DESKTOP_BOARD_NEXT_NUMBER);
    App::get_instance().getSocket().send(encodeUInt32(id) + static_cast<char>(number));
    _publishedNumber = number;
  }
  const bool hasDrawn = _renderer->draw(m_hWnd);
  const auto now = GetTickCount64();
  if (hasDrawn && !dd::ddwindow_utils::is_show(m_hWnd)) {
    ShowWindow(m_hWnd, SW_SHOWNOACTIVATE);
    native::requireWindows(dd::ddwindow_utils::raise_window(m_hWnd), "Raise desktop board window");
    _lastRaiseTime = now;
  } else if (now - _lastRaiseTime >= RAISE_INTERVAL_MS) {
    _lastRaiseTime = now;
    POINT cursor{};
    if (GetCursorPos(&cursor) && _hitToolbar(cursor)) {
      return;
    }
    native::requireWindows(dd::ddwindow_utils::raise_window(m_hWnd), "Raise desktop board window");
  }
}

bool BoardWindow::win_proc(HWND window, UINT message, WPARAM word, LPARAM data, LRESULT& result) {
  result = 0;
  if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) {
    return true;
  }
  try {
    switch (message) {
      case WM_NCHITTEST: result = HTCLIENT; return true;
      case WM_MOUSEACTIVATE: result = _activateText ? MA_ACTIVATE : MA_NOACTIVATE; return true;
      case WM_SETCURSOR:
        if (!_isActive || LOWORD(data) != HTCLIENT) return false;
        SetCursor(_cursor);
        result = TRUE;
        return true;
      case WM_ERASEBKGND: result = 1; return true;
      case WM_PAINT: ValidateRect(window, nullptr); return true;
      case WM_TIMER:
        if (word != 1 || !_isActive) return false;
        draw();
        return true;
      case WM_DISPLAYCHANGE:
      case WM_DPICHANGED:
        if (_renderer && _renderer->updateDisplayBounds() && _isActive) _onActiveChange(false);
        return true;
      case WM_CLOSE: _onActiveChange(false); return true;
      case WM_NCDESTROY: m_hWnd = nullptr; return false;
      default: return false;
    }
  } catch (...) {
    std::terminate();
  }
}

}