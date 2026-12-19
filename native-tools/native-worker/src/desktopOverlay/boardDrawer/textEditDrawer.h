#pragma once

#include "editableDrawer.h"
#include "imageDrawer.h"
#include "textEditor.h"

namespace magichat::nativeWorker::desktopOverlay {

class TextEditDrawer final : public EditableDrawer {
public:
  TextEditDrawer(const TextConfig& style, RECT desktop, std::function<void(HCURSOR)> onCursorChange);
  BoardOperationType getType() const override { return BoardOperationType::TEXT; }
  bool onMouseEvent(const MouseEvent& event) override;
  void onKeyboardEvent(const KeyboardEvent& event);
  void applyConfig(const TextConfig& config);
  bool shouldFinishOnToolbarPress() const { return !_editor; }
  bool hasFocus() const { return _editor && _editor->hasFocus(); }
  bool isComposing() const { return _editor && _editor->isComposing(); }
  std::unique_ptr<ImageDrawer> takeResult();
  bool isDirty() const override;
  RECT draw(Surface& surface) override;
  void onFinish() override;
  void clear() override;

private:
  RECT drawControl(Surface& surface) const override;
  EditHitTest hitTest(POINT position) const override;
  void onMove(POINT offset) override;
  void onResize(EditHitTest& hit, POINT offset) override;
  POINT origin() const;
  POINT screenPosition() const;
  SIZE size() const;
  void layout();
  void updateImage();

  TextConfig _style;
  TextConfig _configured;
  RECT _desktop;
  POINT _start{};
  POINT _end{};
  MouseButton _button = MouseButton::NONE;
  MouseButton _selectionButton = MouseButton::NONE;
  bool _autoWidth = false;
  LONG _minHeight = 0;
  ULONGLONG _lastClick = 0;
  POINT _clickPoint{};
  std::unique_ptr<TextEditor> _editor;
  std::unique_ptr<Surface> _image;
};
}