#include "penDrawer.h"

#include <gdiplus.h>
#include <stdexcept>

namespace magichat::nativeWorker::desktopOverlay {
namespace {

void requireGraphics(Gdiplus::Status status) {
  if (status != Gdiplus::Ok) throw std::runtime_error("Desktop board pencil graphics operation failed.");
}

}

bool PenDrawer::onMouseEvent(const MouseEvent& event) {
  if (_isFinished) return false;
  const bool isRelease = event.type == MouseEventType::BUTTON_UP && event.button == _button;
  if (_button == MouseButton::NONE) {
    if (event.type != MouseEventType::BUTTON_DOWN ||
      (event.button != MouseButton::LEFT && event.button != MouseButton::RIGHT)) return false;
    _button = event.button;
    onBegin();
    setCursor(nullptr);
  } else {
    if (event.type != MouseEventType::MOVE && !isRelease) return false;
  }
  const POINT position{event.positionX, event.positionY};
  if (_points.empty() || _points.back().x != position.x || _points.back().y != position.y) {
    _points.push_back(position);
    _isDirty = true;
  }
  if (isRelease) onFinish();
  return true;
}

RECT PenDrawer::draw(Surface& surface) {
  if (_points.empty()) {
    _isDirty = false;
    return {};
  }
  POINT minimum = _points.front();
  POINT maximum = minimum;
  for (const auto& point : _points) {
    minimum.x = std::min(minimum.x, point.x);
    minimum.y = std::min(minimum.y, point.y);
    maximum.x = std::max(maximum.x, point.x);
    maximum.y = std::max(maximum.y, point.y);
  }
  const auto bounds = getBounds(minimum, maximum, surface);
  if (!IsRectEmpty(&bounds)) {
    const Gdiplus::Color color((static_cast<Gdiplus::ARGB>(_config.opacity * 255 / 100) << 24) | _config.color);
    surface.withGraphics([&](Gdiplus::Graphics& graphics) {
      const auto width = static_cast<float>(_config.width);
      if (_points.size() == 1) {
        Gdiplus::SolidBrush brush(color);
        requireGraphics(brush.GetLastStatus());
        requireGraphics(graphics.FillEllipse(&brush, static_cast<float>(_points.front().x) - width * 0.5f,
          static_cast<float>(_points.front().y) - width * 0.5f, width, width));
        return;
      }
      Gdiplus::GraphicsPath path;
      requireGraphics(path.GetLastStatus());
      for (std::size_t index = 1; index < _points.size(); ++index) {
        const auto& start = _points[index - 1];
        const auto& end = _points[index];
        requireGraphics(path.AddLine(static_cast<float>(start.x), static_cast<float>(start.y),
          static_cast<float>(end.x), static_cast<float>(end.y)));
      }
      Gdiplus::Pen pen(color, width);
      requireGraphics(pen.GetLastStatus());
      requireGraphics(pen.SetStartCap(Gdiplus::LineCapRound));
      requireGraphics(pen.SetEndCap(Gdiplus::LineCapRound));
      requireGraphics(pen.SetLineJoin(Gdiplus::LineJoinRound));
      requireGraphics(graphics.DrawPath(&pen, &path));
    });
  }
  _isDirty = false;
  return bounds;
}

void PenDrawer::clear() {
  if (_button != MouseButton::NONE && !_isFinished) onFinish();
  _points.clear();
  _button = MouseButton::NONE;
  _isFinished = false;
  _isDirty = true;
}

}