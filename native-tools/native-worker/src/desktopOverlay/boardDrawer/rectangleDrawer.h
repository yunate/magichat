#pragma once

#include "editableDrawer.h"

namespace magichat::nativeWorker::desktopOverlay {

class RectangleDrawer final : public EditableDrawer {
public:
  RectangleDrawer(const RectangleConfig& config, std::function<void(HCURSOR)> onCursorChange)
    : EditableDrawer(config, std::move(onCursorChange)), _filled(config.filled), _shape(config.shape) {}
  BoardOperationType getType() const override { return BoardOperationType::RECTANGLE; }
  bool onMouseEvent(const MouseEvent& event) override;
  void onFinish() override;
  RECT draw(Surface& surface) override;
  void clear() override;

private:
  bool hasArea() const { return _start.x != _end.x && _start.y != _end.y; }
  RECT drawControl(Surface& surface) const override;
  EditHitTest hitTest(POINT position) const override;
  void onMove(POINT offset) override;
  void onResize(EditHitTest& hit, POINT offset) override;
  void setPoints(POINT start, POINT end);

  const bool _filled;
  const RectangleShape _shape;
  POINT _start{};
  POINT _end{};
  MouseButton _button = MouseButton::NONE;
};

}