#include "numberDrawer.h"
#include "../graphics/gdiPlus.h"

namespace magichat::nativeWorker::desktopOverlay {

bool NumberDrawer::onMouseEvent(const MouseEvent& event) {
  if (!_editing) {
    if (_isFinished || event.type != MouseEventType::BUTTON_DOWN) {
      return false;
    }
    _center = {event.positionX, event.positionY};
    onBegin();
    enterEditing(_center);
  }
  return EditableDrawer::onMouseEvent(event);
}

EditHitTest NumberDrawer::hitTest(POINT position) const {
  if (std::hypot(position.x - _center.x, position.y - _center.y) <= _style.diameter * 0.5) {
    return {position, EditType::MOVE, LoadCursorW(nullptr, IDC_SIZEALL)};
  }
  return {position, EditType::NONE, LoadCursorW(nullptr, IDC_CROSS)};
}

void NumberDrawer::onMove(POINT offset) {
  _center.x += offset.x;
  _center.y += offset.y;
  _isDirty = true;
}

RECT NumberDrawer::drawControl(Surface& surface) const {
  const auto radius = _style.diameter * 0.5f + 3;
  surface.withGraphics([&](Gdiplus::Graphics& graphics) {
    Gdiplus::Pen pen(Gdiplus::Color(200, 90, 90, 90), 1.0f);
    requireGraphics(pen.SetDashStyle(Gdiplus::DashStyleDash));
    requireGraphics(graphics.DrawEllipse(&pen, _center.x - radius, _center.y - radius, radius * 2, radius * 2));
  });
  const auto extent = static_cast<LONG>(std::ceil(radius));
  return getBounds({_center.x - extent, _center.y - extent}, {_center.x + extent, _center.y + extent}, surface);
}

RECT NumberDrawer::draw(Surface& surface) {
  const auto radius = _style.diameter * 0.5f;
  const auto digits = std::to_wstring(_number);
  const auto alpha = static_cast<Gdiplus::ARGB>(_style.opacity * 255 / 100) << 24;
  surface.withGraphics([&](Gdiplus::Graphics& graphics) {
    Gdiplus::FontFamily family(L"Segoe UI");
    Gdiplus::GraphicsPath glyphs;
    requireGraphics(glyphs.AddString(digits.c_str(), -1, &family, Gdiplus::FontStyleBold,
      static_cast<float>(_style.fontSize), Gdiplus::PointF(0, 0), Gdiplus::StringFormat::GenericTypographic()));
    Gdiplus::RectF ink;
    requireGraphics(glyphs.GetBounds(&ink));
    const auto scale = std::min(1.0f, 1.7f * radius / std::hypot(ink.Width, ink.Height));
    Gdiplus::Matrix transform(scale, 0, 0, scale, _center.x - (ink.X + ink.Width / 2) * scale,
      _center.y - (ink.Y + ink.Height / 2) * scale);
    requireGraphics(glyphs.Transform(&transform));
    Gdiplus::GraphicsPath disc;
    requireGraphics(disc.AddEllipse(_center.x - radius, _center.y - radius, radius * 2, radius * 2));
    requireGraphics(disc.AddPath(&glyphs, FALSE));
    Gdiplus::SolidBrush fill(Gdiplus::Color(alpha | _style.color));
    Gdiplus::SolidBrush text(Gdiplus::Color(alpha | _style.textColor));
    requireGraphics(graphics.FillPath(&fill, &disc));
    requireGraphics(graphics.FillPath(&text, &glyphs));
  });
  _isDirty = false;
  if (!_isFinished) {
    return drawControl(surface);
  }
  const auto extent = static_cast<LONG>(std::ceil(radius));
  return getBounds({_center.x - extent, _center.y - extent}, {_center.x + extent, _center.y + extent}, surface);
}

}