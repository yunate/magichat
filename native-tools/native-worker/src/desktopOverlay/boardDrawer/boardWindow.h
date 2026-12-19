#pragma once

#include "boardConfig.h"
#include "boardWakeKey.h"
#include "boardRender.h"
#include <ddwin/ddnative_window.h>
#include <functional>
#include <memory>

namespace magichat::nativeWorker::desktopOverlay {

class BoardWindow final : public dd::ddnative_window {
public:
  explicit BoardWindow(std::function<void(bool)> onActiveChange);
  ~BoardWindow();
  DDWIN_PROC_CHAIN_DEFINE(BoardWindow, ddnative_window);
  void applyConfig(const BoardConfig& config);
  void setActive(bool isActive);
  void finishCurrentOperation();
  void undo();
  void redo();
  unsigned nextNumber() const { return _renderer ? _renderer->nextNumber() : 1; }
  void setNextNumber(unsigned value);
  bool isActive() const { return _isActive; }
  bool onMouseEvent(const MouseEvent& event);
  bool onKeyboardEvent(const KeyboardEvent& event);
  bool win_proc(HWND window, UINT message, WPARAM word, LPARAM data, LRESULT& result);

private:
  bool init_window() override;
  void _syncResources();
  void _attachToolbar();
  void _detachToolbar();
  bool _hitToolbar(POINT position) const;
  bool _routeToToolbar(const MouseEvent& event);
  void setCursor(HCURSOR cursor);
  void draw();

  std::function<void(bool)> _onActiveChange;
  unsigned _publishedNumber = 0;
  BoardConfig _config{};
  BoardWakeKey _wakeKey;
  std::unique_ptr<BoardRender> _renderer;
  // Owned by the system or an operation in _renderer; replace before releasing that owner.
  HCURSOR _cursor = LoadCursorW(nullptr, IDC_CROSS);
  bool _isActive = false;
  ULONGLONG _lastRaiseTime = 0;

  // Electron owns the toolbar and keeps it alive until the board detaches.
  HWND _toolbarHwnd = nullptr;
  unsigned _pressedButtons = 0;
  bool _isToolbarGesture = false;
  bool _activateText = false;
};

}