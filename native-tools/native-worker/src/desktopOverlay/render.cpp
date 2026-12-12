#include "render.h"

#include <gdiplus.h>
#include <algorithm>
#include <utility>

namespace magichat::nativeWorker::desktopOverlay {

using magichat::native::requireWindows;
namespace {

void requireGraphics(Gdiplus::Status status) {
  if (status != Gdiplus::Ok) throw std::runtime_error("Desktop overlay graphics operation failed.");
}

}

Render::Render() {
  const Gdiplus::GdiplusStartupInput input;
  requireGraphics(Gdiplus::GdiplusStartup(&_graphicsToken, &input, nullptr));
  updateDisplayBounds();
}

Render::~Render() {
  _drawers.clear();
  _surface.reset();
  Gdiplus::GdiplusShutdown(_graphicsToken);
}

void Render::addDrawer(std::unique_ptr<IDrawer> drawer) {
  if (drawer == nullptr) {
    throw std::invalid_argument("Desktop overlay drawer must not be null.");
  }
  _drawers.push_back(std::move(drawer));
}

void Render::apply(const Config& config) {
  for (const auto& drawer : _drawers) {
    drawer->apply(config);
  }
}

void Render::onMouseEvent(const MouseEvent& event) {
  auto local = event;
  local.positionX -= _desktopRect.left;
  local.positionY -= _desktopRect.top;
  for (const auto& drawer : _drawers) {
    drawer->onMouseEvent(local);
  }
}

void Render::onKeyboardEvent(const KeyboardEvent& event) {
  for (const auto& drawer : _drawers) {
    drawer->onKeyboardEvent(event);
  }
}

void Render::showWindow(HWND window, bool isVisible) {
  if (_isVisible == isVisible) {
    return;
  }
  ShowWindow(window, isVisible ? SW_SHOWNOACTIVATE : SW_HIDE);
  _isVisible = isVisible;
}

void Render::raiseWindow(HWND window) {
  requireWindows(SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0,
    SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE), "Raise desktop overlay overlay");
}

void Render::updateDisplayBounds() {
  const auto desktopLeft = GetSystemMetrics(SM_XVIRTUALSCREEN);
  const auto desktopTop = GetSystemMetrics(SM_YVIRTUALSCREEN);
  const auto desktopRight = desktopLeft + GetSystemMetrics(SM_CXVIRTUALSCREEN);
  const auto desktopBottom = desktopTop + GetSystemMetrics(SM_CYVIRTUALSCREEN);
  const RECT bounds{desktopLeft, desktopTop, desktopRight, desktopBottom};
  if (EqualRect(&_desktopRect, &bounds)) return;
  _desktopRect = bounds;
  for (const auto& drawer : _drawers) {
    drawer->onDisplayBoundsChange(_desktopRect);
  }
}

void Render::prepareSurface() {
  const int width = _desktopRect.right - _desktopRect.left;
  const int height = _desktopRect.bottom - _desktopRect.top;
  if (!_surface || _surface->width() != width || _surface->height() != height) {
    _surface = std::make_unique<Surface>(width, height);
    _presentedRect = {};
  } else {
    _surface->clear();
  }
}

void Render::draw(HWND window) {
  if (std::none_of(_drawers.begin(), _drawers.end(), [](const auto& drawer) { return drawer->isDirty(); })) {
    showWindow(window, false);
    return;
  }

  prepareSurface();

  RECT contentRect{};
  for (const auto& drawer : _drawers) {
    const auto rect = drawer->draw(*_surface);
    if (IsRectEmpty(&rect)) continue;
    if (IsRectEmpty(&contentRect)) {
      contentRect = rect;
    } else {
      contentRect.left = std::min(contentRect.left, rect.left);
      contentRect.top = std::min(contentRect.top, rect.top);
      contentRect.right = std::max(contentRect.right, rect.right);
      contentRect.bottom = std::max(contentRect.bottom, rect.bottom);
    }
  }

  if (IsRectEmpty(&contentRect)) {
    showWindow(window, false);
    return;
  }

  RECT dirtyRect{};
  UnionRect(&dirtyRect, &_presentedRect, &contentRect);
  _surface->updateToWindow(window, {_desktopRect.left, _desktopRect.top}, dirtyRect);
  _presentedRect = contentRect;
  showWindow(window, true);
  raiseWindow(window);
}
}