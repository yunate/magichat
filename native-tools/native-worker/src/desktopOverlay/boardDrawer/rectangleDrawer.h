#pragma once

#include "boardOperationDrawer.h"

namespace magichat::nativeWorker::desktopOverlay {

class RectangleDrawer final : public BoardOperationDrawer {
public:
  RectangleDrawer(const RectangleConfig& config, std::function<void(HCURSOR)> onCursorChange)
    : BoardOperationDrawer(config, std::move(onCursorChange)), _filled(config.filled), _shape(config.shape) {}
  BoardOperationType getType() const override { return BoardOperationType::RECTANGLE; }
  bool onMouseEvent(const MouseEvent& event) override;
  RECT draw(Surface& surface) override;
  void clear() override;

private:
  const bool _filled;
  const RectangleShape _shape;
  POINT _start{};
  POINT _end{};
  MouseButton _button = MouseButton::NONE;
};

}