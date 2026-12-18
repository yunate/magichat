#pragma once

#include "boardOperationDrawer.h"
#include <vector>

namespace magichat::nativeWorker::desktopOverlay {

class PenDrawer final : public BoardOperationDrawer {
public:
  PenDrawer(const PencilConfig& config, std::function<void(HCURSOR)> onCursorChange)
    : BoardOperationDrawer(config, std::move(onCursorChange)) {}
  BoardOperationType getType() const override { return BoardOperationType::PENCIL; }
  bool onMouseEvent(const MouseEvent& event) override;
  RECT draw(Surface& surface) override;
  void clear() override;

private:
  std::vector<POINT> _points;
  MouseButton _button = MouseButton::NONE;
};

}