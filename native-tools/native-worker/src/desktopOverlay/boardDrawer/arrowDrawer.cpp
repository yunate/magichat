#include "arrowDrawer.h"
#include "editHandle.h"
#include "../graphics/gdiPlus.h"

namespace magichat::nativeWorker::desktopOverlay {

bool ArrowDrawer::onMouseEvent(const MouseEvent& event) {
  if (_isFinished) {
    return false;
  }
  if (_editing) {
    return EditableDrawer::onMouseEvent(event);
  }
  const POINT position{event.positionX, event.positionY};
  if (_button == MouseButton::NONE) {
    if (event.type != MouseEventType::BUTTON_DOWN ||
        (event.button != MouseButton::LEFT && event.button != MouseButton::RIGHT)) {
      return false;
    }
    _button = event.button;
    _start = position;
    onBegin();
  } else if (event.type != MouseEventType::MOVE &&
      (event.type != MouseEventType::BUTTON_UP || event.button != _button)) {
    return false;
  }
  _end = position;
  _isDirty = true;
  if (event.type == MouseEventType::BUTTON_UP) {
    if (hasMinimumLength()) {
      enterEditing(position);
    } else {
      onFinish();
    }
  }
  return true;
}

void ArrowDrawer::onFinish() {
  _isCancelled = !hasMinimumLength();
  EditableDrawer::onFinish();
}

EditHitTest ArrowDrawer::hitTest(POINT position) const {
  const double dx = _end.x - _start.x;
  const double dy = _end.y - _start.y;
  const double offsetX = position.x - _start.x;
  const double offsetY = position.y - _start.y;
  const auto startDistance = std::hypot(offsetX, offsetY);
  const auto endDistance = std::hypot(offsetX - dx, offsetY - dy);
  if (std::min(startDistance, endDistance) <= 6.0) {
    const bool atStart = startDistance < endDistance;
    return {atStart ? _start : _end, EditType::RESIZE, LoadCursorW(nullptr, IDC_CROSS), atStart ? 0u : 1u};
  }
  const auto squared = dx * dx + dy * dy;
  const auto along = squared == 0 ? 0.0 : std::clamp((offsetX * dx + offsetY * dy) / squared, 0.0, 1.0);
  if (std::hypot(offsetX - along * dx, offsetY - along * dy) <= _config.width * 0.5 + 4.0) {
    return {position, EditType::MOVE, LoadCursorW(nullptr, IDC_SIZEALL)};
  }
  return {position, EditType::NONE, LoadCursorW(nullptr, IDC_CROSS)};
}

void ArrowDrawer::onMove(POINT offset) {
  _start.x += offset.x;
  _start.y += offset.y;
  _end.x += offset.x;
  _end.y += offset.y;
  _isDirty = true;
}

void ArrowDrawer::onResize(EditHitTest& hit, POINT offset) {
  auto& point = hit.controlIndex == 0 ? _start : _end;
  point.x += offset.x;
  point.y += offset.y;
  _isDirty = true;
}

RECT ArrowDrawer::drawControl(Surface& surface) const {
  const auto start = drawEditHandle(surface, _start);
  const auto end = drawEditHandle(surface, _end);
  RECT bounds{};
  UnionRect(&bounds, &start, &end);
  return bounds;
}

RECT ArrowDrawer::draw(Surface& surface) {
  _isDirty = false;
  if (_button == MouseButton::NONE || isCancelled()) {
    return {};
  }
  if (!hasMinimumLength()) {
    return drawControl(surface);
  }
  const auto dx = static_cast<float>(_end.x - _start.x);
  const auto dy = static_cast<float>(_end.y - _start.y);
  const auto length = std::hypot(dx, dy);
  const auto width = static_cast<float>(_config.width);
  const bool both = _style == ArrowStyle::DOUBLE;
  const auto head = std::min(6.0f + width * 3, length * (both ? 0.45f : 0.8f));
  const auto wing = head * 0.5f;
  const auto margin = _style == ArrowStyle::LINE ? 0L : static_cast<LONG>(std::ceil(wing));
  const POINT minimum{std::min(_start.x, _end.x) - margin, std::min(_start.y, _end.y) - margin};
  const POINT maximum{std::max(_start.x, _end.x) + margin, std::max(_start.y, _end.y) + margin};
  auto bounds = getBounds(minimum, maximum, surface);
  if (!IsRectEmpty(&bounds)) {
    const Gdiplus::Color color((static_cast<Gdiplus::ARGB>(_config.opacity * 255 / 100) << 24) | _config.color);
    surface.withGraphics([&](Gdiplus::Graphics& graphics) {
      Gdiplus::SolidBrush brush(color);
      requireGraphics(brush.GetLastStatus());
      const auto point = [&](float along, float across) {
        return Gdiplus::PointF(_start.x + (along * dx - across * dy) / length,
          _start.y + (along * dy + across * dx) / length);
      };
      const auto neck = length - head;
      if (_style == ArrowStyle::OPEN || _style == ArrowStyle::LINE) {
        Gdiplus::Pen pen(color, width);
        requireGraphics(pen.SetLineJoin(Gdiplus::LineJoinRound));
        Gdiplus::GraphicsPath path;
        requireGraphics(path.AddLine(point(0, 0), point(length, 0)));
        if (_style == ArrowStyle::OPEN) {
          requireGraphics(path.StartFigure());
          const Gdiplus::PointF tip[]{point(neck, wing), point(length, 0), point(neck, -wing)};
          requireGraphics(path.AddLines(tip, 3));
        }
        requireGraphics(graphics.DrawPath(&pen, &path));
        return;
      }
      const auto neckHalf = std::min(both ? width * 0.5f : width, wing * 0.5f);
      const auto tailHalf = both ? neckHalf : neckHalf * 0.125f;
      const auto tail = both ? head : 0.0f;
      const Gdiplus::PointF outline[]{point(tail, tailHalf), point(neck, neckHalf), point(neck, wing),
        point(length, 0), point(neck, -wing), point(neck, -neckHalf), point(tail, -tailHalf),
        point(head, -wing), point(0, 0), point(head, wing)};
      requireGraphics(graphics.FillPolygon(&brush, outline, both ? 10 : 7));
    });
  }
  if (!_isFinished) {
    const auto controls = drawControl(surface);
    UnionRect(&bounds, &bounds, &controls);
  }
  return bounds;
}

void ArrowDrawer::clear() {
  EditableDrawer::clear();
  _button = MouseButton::NONE;
}

}