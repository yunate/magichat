#pragma once

#include "mouseTraceDrawer.h"
#include "../graphics/render.h"

namespace magichat::nativeWorker::desktopOverlay {

class MouseTraceRender final : public Render {
public:
  explicit MouseTraceRender(const MouseTrailConfig& config);
  void apply(const MouseTrailConfig& config);
  void onMouseEvent(const MouseEvent& event);
  void onKeyboardEvent(const KeyboardEvent& event);
  bool isDirty() const override;
  bool draw(HWND window) override;

private:
  void onDisplayBoundsChange() override;

  MouseTraceDrawer _drawer;
};

}