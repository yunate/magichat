#pragma once

#include "editableDrawer.h"

namespace magichat::nativeWorker::desktopOverlay {

class NumberDrawer final : public EditableDrawer {
public:
  NumberDrawer(const NumberConfig& style, unsigned number, unsigned generation, std::function<void(HCURSOR)> onCursorChange)
    : EditableDrawer({}, std::move(onCursorChange)), _style(style), _number(number), _generation(generation) {}

  BoardOperationType getType() const override { return BoardOperationType::NUMBER; }
  unsigned number() const { return _number; }
  unsigned generation() const { return _generation; }
  bool onMouseEvent(const MouseEvent& event) override;
  RECT draw(Surface& surface) override;

private:
  RECT drawControl(Surface& surface) const override;
  EditHitTest hitTest(POINT position) const override;
  void onMove(POINT offset) override;
  void onResize(EditHitTest&, POINT) override {}

  const NumberConfig _style;
  const unsigned _number;
  const unsigned _generation;
  POINT _center{};
};

}