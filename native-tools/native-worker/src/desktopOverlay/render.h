#pragma once

#include "iDrawer.h"
#include <memory>
#include <vector>

namespace magichat::nativeWorker::desktopOverlay {

class Render {
public:
  Render();
  ~Render();
  Render(const Render&) = delete;
  Render& operator=(const Render&) = delete;
  void addDrawer(std::unique_ptr<IDrawer> drawer);
  void apply(const Config& config);
  void onMouseEvent(const MouseEvent& event);
  void onKeyboardEvent(const KeyboardEvent& input);
  void updateDisplayBounds();
  void draw(HWND window);

private:
  void showWindow(HWND window, bool isVisible);
  static void raiseWindow(HWND window);
  void prepareSurface();

  ULONG_PTR _graphicsToken = 0;
  std::unique_ptr<Surface> _surface;
  std::vector<std::unique_ptr<IDrawer>> _drawers;
  RECT _desktopRect{};
  RECT _presentedRect{};
  bool _isVisible = false;
};

}