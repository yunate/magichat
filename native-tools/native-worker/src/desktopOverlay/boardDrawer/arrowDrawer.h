#pragma once

#include "editableDrawer.h"

namespace magichat::nativeWorker::desktopOverlay {

class ArrowDrawer final : public EditableDrawer {
public:
  ArrowDrawer(const ArrowConfig& config, std::function<void(HCURSOR)> onCursorChange)
    : EditableDrawer(config, std::move(onCursorChange)), _style(config.style) {}
  BoardOperationType getType() const override { return BoardOperationType::ARROW; }
  bool onMouseEvent(const MouseEvent& event) override;
  void onFinish() override;
  RECT draw(Surface& surface) override;
  void clear() override;

private:
  bool hasMinimumLength() const { return std::hypot(_end.x - _start.x, _end.y - _start.y) >= 3.0; }
  RECT drawControl(Surface& surface) const override;
  EditHitTest hitTest(POINT position) const override;
  void onMove(POINT offset) override;
  void onResize(EditHitTest& hit, POINT offset) override;

  const ArrowStyle _style;
  POINT _start{};
  POINT _end{};
  MouseButton _button = MouseButton::NONE;
};

}