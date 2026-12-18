#include "rectangleDrawer.h"

#include <cstdlib>
#include <gdiplus.h>
#include <stdexcept>

namespace magichat::nativeWorker::desktopOverlay {
namespace {

void requireGraphics(Gdiplus::Status status) {
  if (status != Gdiplus::Ok) throw std::runtime_error("Desktop board rectangle graphics operation failed.");
}

}

bool RectangleDrawer::onMouseEvent(const MouseEvent& event) {
  if (_isFinished) return false;
  POINT position{event.positionX, event.positionY};
  if (_button == MouseButton::NONE) {
    if (event.type != MouseEventType::BUTTON_DOWN ||
      (event.button != MouseButton::LEFT && event.button != MouseButton::RIGHT)) return false;
    _button = event.button;
    _start = position;
    _end = position;
    _isDirty = true;
    onBegin();
    return true;
  }
  const bool isRelease = event.type == MouseEventType::BUTTON_UP && event.button == _button;
  if (event.type != MouseEventType::MOVE && !isRelease) return false;
  if (_shape == RectangleShape::CIRCLE) {
    const auto dx = position.x - _start.x;
    const auto dy = position.y - _start.y;
    const auto side = std::min(std::abs(dx), std::abs(dy));
    position.x = _start.x + (dx < 0 ? -side : side);
    position.y = _start.y + (dy < 0 ? -side : side);
  }
  if (_end.x != position.x || _end.y != position.y) {
    _end = position;
    _isDirty = true;
  }
  if (isRelease) onFinish();
  return true;
}

RECT RectangleDrawer::draw(Surface& surface) {
  if (_button == MouseButton::NONE) {
    _isDirty = false;
    return {};
  }
  const POINT minimum{std::min(_start.x, _end.x), std::min(_start.y, _end.y)};
  const POINT maximum{std::max(_start.x, _end.x), std::max(_start.y, _end.y)};
  const auto bounds = getBounds(minimum, maximum, surface);
  if (!IsRectEmpty(&bounds)) {
    const Gdiplus::RectF frame(static_cast<float>(minimum.x), static_cast<float>(minimum.y),
      static_cast<float>(maximum.x) - minimum.x, static_cast<float>(maximum.y) - minimum.y);
    const Gdiplus::Color color((static_cast<Gdiplus::ARGB>(_config.opacity * 255 / 100) << 24) | _config.color);
    surface.withGraphics([&](Gdiplus::Graphics& graphics) {
      if (_filled && minimum.x != maximum.x && minimum.y != maximum.y) {
        Gdiplus::SolidBrush brush(color);
        requireGraphics(brush.GetLastStatus());
        requireGraphics(_shape == RectangleShape::RECTANGLE
          ? graphics.FillRectangle(&brush, frame) : graphics.FillEllipse(&brush, frame));
        return;
      }
      Gdiplus::Pen pen(color, static_cast<float>(_config.width));
      requireGraphics(pen.GetLastStatus());
      requireGraphics(pen.SetLineJoin(Gdiplus::LineJoinRound));
      requireGraphics(pen.SetStartCap(Gdiplus::LineCapRound));
      requireGraphics(pen.SetEndCap(Gdiplus::LineCapRound));
      if (minimum.x == maximum.x && minimum.y == maximum.y) {
        Gdiplus::SolidBrush brush(color);
        requireGraphics(brush.GetLastStatus());
        const auto width = static_cast<float>(_config.width);
        requireGraphics(graphics.FillEllipse(&brush, static_cast<float>(minimum.x) - width * 0.5f,
          static_cast<float>(minimum.y) - width * 0.5f, width, width));
      } else if (minimum.x == maximum.x || minimum.y == maximum.y) {
        requireGraphics(graphics.DrawLine(&pen, static_cast<float>(_start.x), static_cast<float>(_start.y),
          static_cast<float>(_end.x), static_cast<float>(_end.y)));
      } else {
        requireGraphics(_shape == RectangleShape::RECTANGLE
          ? graphics.DrawRectangle(&pen, frame) : graphics.DrawEllipse(&pen, frame));
      }
    });
  }
  _isDirty = false;
  return bounds;
}

void RectangleDrawer::clear() {
  if (_button != MouseButton::NONE && !_isFinished) onFinish();
  _button = MouseButton::NONE;
  _start = {};
  _end = {};
  _isFinished = false;
  _isDirty = true;
}

}