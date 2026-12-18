#include "mouseTraceRender.h"

namespace magichat::nativeWorker::desktopOverlay {

MouseTraceRender::MouseTraceRender(const MouseTrailConfig& config)
  : _drawer(config) {
  updateDisplayBounds();
}

void MouseTraceRender::apply(const MouseTrailConfig& config) {
  _drawer.apply(config);
}

void MouseTraceRender::onMouseEvent(const MouseEvent& event) {
  _drawer.onMouseEvent(event);
}

void MouseTraceRender::onKeyboardEvent(const KeyboardEvent& event) {
  _drawer.onKeyboardEvent(event);
}

void MouseTraceRender::onDisplayBoundsChange() {
  markDirty(true);
  _drawer.onDisplayBoundsChange(displayBounds());
}

bool MouseTraceRender::isDirty() const {
  return Render::isDirty() || _drawer.isDirty();
}

bool MouseTraceRender::draw(HWND window) {
  if (!isDirty()) {
    return false;
  }
  ensureSurface();
  surface().clear();
  const auto contentRect = _drawer.draw(surface());
  present(window, contentRect);
  markDirty(false);
  return true;
}
}