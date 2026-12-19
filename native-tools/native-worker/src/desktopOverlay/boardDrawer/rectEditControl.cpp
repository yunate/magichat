#include "rectEditControl.h"
#include "../graphics/gdiPlus.h"
#include "../graphics/surface.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <numeric>

namespace magichat::nativeWorker::desktopOverlay {
namespace {

enum class ResizeAxis { BOTH, X, Y };

constexpr std::array controlAxes{
  ResizeAxis::BOTH, ResizeAxis::BOTH, ResizeAxis::BOTH, ResizeAxis::BOTH,
  ResizeAxis::Y, ResizeAxis::X, ResizeAxis::Y, ResizeAxis::X,
};

std::array<POINT, controlAxes.size()> controlPoints(POINT start, POINT end) {
  const auto centerX = std::midpoint(std::min(start.x, end.x), std::max(start.x, end.x));
  const auto centerY = std::midpoint(std::min(start.y, end.y), std::max(start.y, end.y));
  return {{start, {end.x, start.y}, end, {start.x, end.y},
    {centerX, start.y}, {end.x, centerY}, {centerX, end.y}, {start.x, centerY}}};
}

HCURSOR resizeCursor(ResizeAxis axis, POINT point, POINT start, POINT end) {
  if (axis == ResizeAxis::Y) {
    return LoadCursorW(nullptr, IDC_SIZENS);
  }
  if (axis == ResizeAxis::X) {
    return LoadCursorW(nullptr, IDC_SIZEWE);
  }
  const bool diagonal = (point.x == std::min(start.x, end.x)) == (point.y == std::min(start.y, end.y));
  return LoadCursorW(nullptr, diagonal ? IDC_SIZENWSE : IDC_SIZENESW);
}

}

EditHitTest RectEditControl::hitTest(POINT start, POINT end, POINT position) {
  constexpr LONG radius = 5;
  LONG nearest = 2 * radius * radius + 1;
  const auto controls = controlPoints(start, end);
  auto selected = controls.size();
  for (std::size_t index = 0; index < controls.size(); ++index) {
    const auto point = controls[index];
    const auto dx = std::abs(position.x - point.x);
    const auto dy = std::abs(position.y - point.y);
    if (dx <= radius && dy <= radius && dx * dx + dy * dy < nearest) {
      nearest = dx * dx + dy * dy;
      selected = index;
    }
  }
  if (selected != controls.size()) {
    const auto point = controls[selected];
    return {point, EditType::RESIZE, resizeCursor(controlAxes[selected], point, start, end), selected};
  }
  const auto [left, right] = std::minmax(start.x, end.x);
  const auto [top, bottom] = std::minmax(start.y, end.y);
  const bool horizontal = position.x >= left && position.x <= right &&
    (std::abs(position.y - top) <= 4 || std::abs(position.y - bottom) <= 4);
  const bool vertical = position.y >= top && position.y <= bottom &&
    (std::abs(position.x - left) <= 4 || std::abs(position.x - right) <= 4);
  if (horizontal || vertical) {
    return {position, EditType::MOVE, LoadCursorW(nullptr, IDC_SIZEALL)};
  }
  return {position, EditType::NONE, LoadCursorW(nullptr, IDC_CROSS)};
}

void RectEditControl::onMove(POINT& start, POINT& end, POINT offset) {
  start.x += offset.x;
  start.y += offset.y;
  end.x += offset.x;
  end.y += offset.y;
}

POINT RectEditControl::squareEnd(POINT start, POINT end) {
  const auto dx = end.x - start.x;
  const auto dy = end.y - start.y;
  const auto side = std::min(std::abs(dx), std::abs(dy));
  return {start.x + (dx < 0 ? -side : side), start.y + (dy < 0 ? -side : side)};
}

void RectEditControl::onResize(POINT& start, POINT& end, EditHitTest& hit, POINT offset, bool keepSquare) {
  auto& point = hit.point;
  const auto axis = controlAxes.at(hit.controlIndex);
  if (axis != ResizeAxis::Y) {
    if (point.x == start.x) {
      start.x = end.x;
    }
    point.x += offset.x;
    end.x = point.x;
  }
  if (axis != ResizeAxis::X) {
    if (point.y == start.y) {
      start.y = end.y;
    }
    point.y += offset.y;
    end.y = point.y;
  }
  if (axis == ResizeAxis::BOTH && start.x != end.x && start.y != end.y) {
    hit.cursor = resizeCursor(axis, end, start, end);
  }
  if (!keepSquare) {
    return;
  }
  if (axis == ResizeAxis::BOTH) {
    end = squareEnd(start, end);
  } else if (axis == ResizeAxis::X) {
    const auto side = std::abs(end.x - start.x);
    start.y = point.y - side / 2;
    end.y = start.y + side;
  } else {
    const auto side = std::abs(end.y - start.y);
    start.x = point.x - side / 2;
    end.x = start.x + side;
  }
}

RECT RectEditControl::drawControl(Surface& surface, POINT start, POINT end) {
  const auto [left, right] = std::minmax(start.x, end.x);
  const auto [top, bottom] = std::minmax(start.y, end.y);
  const RECT canvas{0, 0, surface.width(), surface.height()};
  const RECT frame{left - 3, top - 3, right + 4, bottom + 4};
  RECT bounds{};
  if (!IntersectRect(&bounds, &frame, &canvas)) {
    return {};
  }
  surface.withGraphics([&](Gdiplus::Graphics& graphics) {
    Gdiplus::Pen line(Gdiplus::Color(190, 70, 70, 70), 1.0f);
    requireGraphics(line.SetDashStyle(Gdiplus::DashStyleDash));
    requireGraphics(graphics.DrawRectangle(&line, static_cast<int>(left), static_cast<int>(top),
      static_cast<int>(right - left), static_cast<int>(bottom - top)));
  });
  auto* pixels = reinterpret_cast<DWORD*>(surface.pixels());
  for (const auto point : controlPoints(start, end)) {
    const RECT handle{point.x - 3, point.y - 3, point.x + 4, point.y + 4};
    RECT visible{};
    if (!IntersectRect(&visible, &handle, &canvas)) {
      continue;
    }
    for (auto row = visible.top; row < visible.bottom; ++row) {
      for (auto column = visible.left; column < visible.right; ++column) {
        const bool border = std::abs(column - point.x) == 3 || std::abs(row - point.y) == 3;
        pixels[row * surface.width() + column] = border ? 0xffffffffu : 0xff242424u;
      }
    }
  }
  return bounds;
}

}