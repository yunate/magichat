#pragma once

#include "boardOperationDrawer.h"
#include "editHitTest.h"

namespace magichat::nativeWorker::desktopOverlay {

class EditableDrawer : public BoardOperationDrawer {
public:
  bool onMouseEvent(const MouseEvent& event) override;
  void onFinish() override;
  void clear() override;

protected:
  using BoardOperationDrawer::BoardOperationDrawer;

  virtual RECT drawControl(Surface& surface) const = 0;
  virtual EditHitTest hitTest(POINT position) const = 0;
  virtual void onMove(POINT offset) = 0;
  virtual void onResize(EditHitTest& hit, POINT offset) = 0;

  void enterEditing(POINT position);
  bool isDragging() const { return _isDragging; }
  bool _editing = false;

private:
  void resetDrag();

  EditHitTest _hitTest{};
  bool _isDragging = false;
  POINT _previousPoint{};
  MouseButton _dragButton = MouseButton::NONE;
};

}