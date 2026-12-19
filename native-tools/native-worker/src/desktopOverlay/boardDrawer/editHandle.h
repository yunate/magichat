#pragma once

#include "../graphics/surface.h"
#include <cstdlib>

namespace magichat::nativeWorker::desktopOverlay {

inline RECT drawEditHandle(Surface& surface, POINT point) {
  const RECT canvas{0, 0, surface.width(), surface.height()};
  const RECT handle{point.x - 3, point.y - 3, point.x + 4, point.y + 4};
  RECT visible{};
  if (!IntersectRect(&visible, &handle, &canvas)) {
    return {};
  }
  auto* pixels = reinterpret_cast<DWORD*>(surface.pixels());
  for (auto row = visible.top; row < visible.bottom; ++row) {
    for (auto column = visible.left; column < visible.right; ++column) {
      const bool border = std::abs(column - point.x) == 3 || std::abs(row - point.y) == 3;
      pixels[row * surface.width() + column] = border ? 0xffffffffu : 0xff242424u;
    }
  }
  return visible;
}

}