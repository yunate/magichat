#include "editableDrawer.h"

namespace magichat::nativeWorker::desktopOverlay {

void EditableDrawer::enterEditing(POINT position) {
  _editing = true;
  _isDirty = true;
  setCursor(hitTest(position).cursor);
}

bool EditableDrawer::onMouseEvent(const MouseEvent& event) {
  if (!_editing) {
    return false;
  }
  const POINT position{event.positionX, event.positionY};
  if (_isDragging) {
    const bool release = event.type == MouseEventType::BUTTON_UP && event.button == _dragButton;
    if (!release && event.type != MouseEventType::MOVE) {
      return false;
    }
    const POINT offset{position.x - _previousPoint.x, position.y - _previousPoint.y};
    if (_hitTest.type == EditType::MOVE) {
      onMove(offset);
    } else {
      const auto previousCursor = _hitTest.cursor;
      onResize(_hitTest, offset);
      if (!release && previousCursor != _hitTest.cursor) {
        setCursor(_hitTest.cursor);
      }
    }
    _previousPoint = position;
    if (release) {
      resetDrag();
      setCursor(hitTest(position).cursor);
    }
    return true;
  }
  if (event.type == MouseEventType::MOVE) {
    setCursor(hitTest(position).cursor);
    return true;
  }
  if (event.type != MouseEventType::BUTTON_DOWN ||
      (event.button != MouseButton::LEFT && event.button != MouseButton::RIGHT)) {
    return false;
  }
  _hitTest = hitTest(position);
  if (_hitTest.type == EditType::NONE) {
    onFinish();
    return false;
  }
  _previousPoint = position;
  _dragButton = event.button;
  _isDragging = true;
  setCursor(_hitTest.cursor);
  return true;
}

void EditableDrawer::resetDrag() {
  _hitTest = {};
  _isDragging = false;
  _dragButton = MouseButton::NONE;
}

void EditableDrawer::onFinish() {
  resetDrag();
  _isDirty = _isDirty || _editing;
  _editing = false;
  BoardOperationDrawer::onFinish();
}

void EditableDrawer::clear() {
  resetDrag();
  _editing = false;
  _isFinished = false;
  _isCancelled = false;
  _isDirty = true;
  setCursor(LoadCursorW(nullptr, IDC_CROSS));
}

}