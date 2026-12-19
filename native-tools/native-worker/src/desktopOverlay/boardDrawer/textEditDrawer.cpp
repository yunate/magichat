#include "textEditDrawer.h"
#include "rectEditControl.h"

namespace magichat::nativeWorker::desktopOverlay {

TextEditDrawer::TextEditDrawer(const TextConfig& style, RECT desktop, std::function<void(HCURSOR)> onCursorChange)
  : EditableDrawer({}, std::move(onCursorChange)), _style(style), _configured(style), _desktop(desktop) {}

POINT TextEditDrawer::origin() const {
  return {std::min(_start.x, _end.x), std::min(_start.y, _end.y)};
}

POINT TextEditDrawer::screenPosition() const {
  const auto point = origin();
  return {_desktop.left + point.x, _desktop.top + point.y};
}

SIZE TextEditDrawer::size() const {
  return {std::clamp(std::abs(_end.x - _start.x), 1L, _desktop.right - _desktop.left),
    std::clamp(std::abs(_end.y - _start.y), 1L, _desktop.bottom - _desktop.top)};
}

void TextEditDrawer::layout() {
  const auto position = screenPosition();
  auto frame = size();
  const auto maxWidth = std::max(1L, std::min(_desktop.right - position.x, _desktop.right - _desktop.left));
  frame.cx = _autoWidth ? maxWidth : std::max(24L, frame.cx);
  _editor->place(position, frame);
  if (_autoWidth) {
    frame.cx = std::min(maxWidth, std::max(80L, _editor->contentWidth() + 12));
    _editor->place(position, frame);
  }
  frame.cy = std::min(_desktop.bottom - _desktop.top, std::max(_minHeight, _editor->contentHeight() + 4));
  _editor->place(position, frame);
  _end.x = _start.x + (_end.x < _start.x ? -frame.cx : frame.cx);
  _end.y = _start.y + (_end.y < _start.y ? -frame.cy : frame.cy);
  _editor->place(screenPosition(), frame);
}

bool TextEditDrawer::onMouseEvent(const MouseEvent& event) {
  const POINT point{event.positionX, event.positionY};
  if (!_editing) {
    if (_button == MouseButton::NONE) {
      if (event.type != MouseEventType::BUTTON_DOWN) {
        return false;
      }
      _button = event.button;
      _start = _end = point;
      onBegin();
      setCursor(LoadCursorW(nullptr, IDC_IBEAM));
    }
    _isDirty = true;
    if (event.type == MouseEventType::MOVE) {
      _end = point;
    } else if (event.type == MouseEventType::BUTTON_UP && event.button == _button) {
      _end = point;
      const auto corner = origin();
      auto frame = size();
      _autoWidth = frame.cx < GetSystemMetrics(SM_CXDRAG);
      _minHeight = _autoWidth ? 1 : frame.cy;
      frame.cx = _autoWidth ? 80 : std::max(24L, frame.cx);
      frame.cy = std::max(32L, frame.cy);
      _start = corner;
      _end = {corner.x + frame.cx, corner.y + frame.cy};
      _editor = std::make_unique<TextEditor>(screenPosition(), frame, _style);
      layout();
      enterEditing(point);
      setCursor(LoadCursorW(nullptr, IDC_IBEAM));
    }
    return true;
  }
  const auto corner = origin();
  const POINT local{point.x - corner.x, point.y - corner.y};
  if (_selectionButton != MouseButton::NONE) {
    if (event.type == MouseEventType::MOVE) {
      _editor->mouse(WM_MOUSEMOVE, local);
    } else if (event.type == MouseEventType::BUTTON_UP && event.button == _selectionButton) {
      _editor->mouse(WM_LBUTTONUP, local);
      _selectionButton = MouseButton::NONE;
    }
    return true;
  }
  if (!isDragging() && event.type == MouseEventType::BUTTON_DOWN &&
      (event.button == MouseButton::LEFT || event.button == MouseButton::RIGHT) && hitTest(point).cursor == LoadCursorW(nullptr, IDC_IBEAM)) {
    const auto now = GetTickCount64();
    const bool twice = _lastClick && now - _lastClick <= GetDoubleClickTime() &&
      std::abs(point.x - _clickPoint.x) <= GetSystemMetrics(SM_CXDOUBLECLK) / 2 &&
      std::abs(point.y - _clickPoint.y) <= GetSystemMetrics(SM_CYDOUBLECLK) / 2;
    _clickPoint = point;
    _lastClick = twice ? 0 : now;
    _selectionButton = event.button;
    _editor->mouse(twice ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN, local);
    return true;
  }
  return EditableDrawer::onMouseEvent(event);
}

void TextEditDrawer::applyConfig(const TextConfig& config) {
  if (_configured != config) {
    auto next = config;
    for (const auto flag : {&TextConfig::bold, &TextConfig::italic, &TextConfig::underline}) {
      if (next.*flag == _configured.*flag) {
        next.*flag = _style.*flag;
      }
    }
    _configured = config;
    _style = std::move(next);
    if (_editor) {
      _editor->apply(_style);
    }
    _isDirty = true;
  }
}

void TextEditDrawer::onKeyboardEvent(const KeyboardEvent& event) {
  if (!_editor || !event.isDown) {
    return;
  }
  if (event.virtualKey == 'B') {
    _style.bold = !_style.bold;
  } else if (event.virtualKey == 'I') {
    _style.italic = !_style.italic;
  } else if (event.virtualKey == 'U') {
    _style.underline = !_style.underline;
  } else {
    return;
  }
  _editor->apply(_style);
}

void TextEditDrawer::onMove(POINT offset) {
  RectEditControl::onMove(_start, _end, offset);
  _editor->place(screenPosition(), size());
  _isDirty = true;
}

void TextEditDrawer::onResize(EditHitTest& hit, POINT offset) {
  RectEditControl::onResize(_start, _end, hit, offset);
  _autoWidth = false;
  _minHeight = size().cy;
  layout();
  _isDirty = true;
}

EditHitTest TextEditDrawer::hitTest(POINT position) const {
  auto hit = RectEditControl::hitTest(_start, _end, position);
  const auto corner = origin();
  if (hit.type == EditType::NONE && position.x >= corner.x && position.y >= corner.y &&
      position.x < corner.x + size().cx && position.y < corner.y + size().cy) {
    hit.cursor = LoadCursorW(nullptr, IDC_IBEAM);
  }
  return hit;
}

RECT TextEditDrawer::drawControl(Surface& surface) const { return RectEditControl::drawControl(surface, _start, _end); }

bool TextEditDrawer::isDirty() const { return _isDirty || (_editor && _editor->isDirty()); }

void TextEditDrawer::updateImage() {
  if (_editor && _editor->needsRender()) {
    layout();
    _image = _editor->render(_style);
  }
}

RECT TextEditDrawer::draw(Surface& surface) {
  updateImage();
  const auto corner = origin();
  RECT bounds{};
  if (_image) {
    bounds = surface.drawAt(*_image, corner);
  }
  if (_editor) {
    _editor->drawSelection(surface, corner);
  }
  if (!_isFinished) {
    const auto controls = drawControl(surface);
    UnionRect(&bounds, &bounds, &controls);
  }
  _isDirty = false;
  return bounds;
}

void TextEditDrawer::onFinish() {
  updateImage();
  _editor.reset();
  EditableDrawer::onFinish();
}

std::unique_ptr<ImageDrawer> TextEditDrawer::takeResult() {
  if (!_image) {
    return nullptr;
  }
  return std::make_unique<ImageDrawer>(origin(), std::move(_image));
}

void TextEditDrawer::clear() {
  _editor.reset();
  _image.reset();
  _button = _selectionButton = MouseButton::NONE;
  EditableDrawer::clear();
}
}