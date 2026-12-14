#pragma once

#include "iDrawer.h"
#include <ddbase/ddexec_guard.hpp>
#include <memory>
#include <vector>

namespace magichat::nativeWorker::desktopOverlay {

class Render {
public:
  Render();
  Render(const Render&) = delete;
  Render& operator=(const Render&) = delete;
  void addDrawer(std::unique_ptr<IDrawer> drawer);
  void setExclusiveDrawer(IDrawer* drawer);
  void apply(const Config& config);
  bool onMouseEvent(const MouseEvent& event);
  void onKeyboardEvent(const KeyboardEvent& input);
  bool updateDisplayBounds();
  void draw(HWND window);

private:
  void showWindow(HWND window, bool isVisible);
  static void raiseWindow(HWND window);
  void prepareSurface();

  dd::ddexec_guard _shutdownGdiPlus;
  std::unique_ptr<Surface> _surface;
  std::vector<std::unique_ptr<IDrawer>> _drawers;
  IDrawer* _exclusiveDrawer = nullptr;
  RECT _desktopRect{};
  RECT _presentedRect{};
  bool _isVisible = false;
  bool _needsPresent = false;
};

}