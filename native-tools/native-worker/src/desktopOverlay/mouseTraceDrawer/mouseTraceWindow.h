#pragma once

#include "mouseTrailConfig.h"
#include "../graphics/llHookInputCapture.h"
#include "mouseTraceRender.h"
#include <ddwin/ddnative_window.h>
#include <memory>

namespace magichat::nativeWorker::desktopOverlay {

class MouseTraceWindow final : public dd::ddnative_window {
public:
  MouseTraceWindow();
  ~MouseTraceWindow();
  DDWIN_PROC_CHAIN_DEFINE(MouseTraceWindow, ddnative_window);
  void applyConfig(const MouseTrailConfig& config);
  void setActive(bool isActive);
  bool isActive() const { return _isActive; }
  void onMouseEvent(const MouseEvent& event);
  void onKeyboardEvent(const KeyboardEvent& event);
  bool win_proc(HWND window, UINT message, WPARAM word, LPARAM data, LRESULT& result);

private:
  bool init_window() override;
  void _syncResources();
  void draw();

  MouseTrailConfig _config{};
  std::unique_ptr<MouseTraceRender> _renderer;
  bool _isActive = false;
};

}