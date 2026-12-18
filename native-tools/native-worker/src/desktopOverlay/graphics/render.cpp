#include "render.h"
#include "gdiPlus.h"

namespace magichat::nativeWorker::desktopOverlay {

Render::Render(const char* graphicsError) : _shutdownGdiPlus(initGdiPlus(graphicsError)) {
}

POINT Render::toLocal(POINT position) const {
  return {position.x - _desktopRect.left, position.y - _desktopRect.top};
}

bool Render::updateDisplayBounds() {
  const auto left = GetSystemMetrics(SM_XVIRTUALSCREEN);
  const auto top = GetSystemMetrics(SM_YVIRTUALSCREEN);
  const RECT bounds{left, top, left + GetSystemMetrics(SM_CXVIRTUALSCREEN), top + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
  if (EqualRect(&_desktopRect, &bounds)) {
    return false;
  }
  _desktopRect = bounds;
  onDisplayBoundsChange();
  return true;
}

void Render::markDirty(bool isDirty) {
  _isDirty = isDirty;
}

bool Render::isDirty() const {
  return _isDirty;
}

void Render::ensureSurface() {
  const int width = _desktopRect.right - _desktopRect.left;
  const int height = _desktopRect.bottom - _desktopRect.top;
  if (_surface && _surface->width() == width && _surface->height() == height) {
    return;
  }
  _surface = std::make_unique<Surface>(width, height);
  _presentedRect = {};
}

void Render::present(HWND window, const RECT& contentRect) {
  RECT dirtyRect{};
  if (!UnionRect(&dirtyRect, &_presentedRect, &contentRect)) {
    dirtyRect = {0, 0, _surface->width(), _surface->height()};
  }
  _surface->updateToWindow(window, {_desktopRect.left, _desktopRect.top}, dirtyRect);
  _presentedRect = contentRect;
}

}