#pragma once

#include "windowsResources.h"
#include <ddbase/ddexec_guard.hpp>
#include <gdiplus.h>
#include <stdexcept>

namespace magichat::nativeWorker::desktopOverlay {

inline void requireGraphics(Gdiplus::Status status,
  const char* message = "Desktop overlay graphics operation failed.") {
  if (status != Gdiplus::Ok) {
    throw std::runtime_error(message);
  }
}

inline dd::ddexec_guard initGdiPlus(const char* message = "Desktop overlay graphics operation failed.") {
  ULONG_PTR token = 0;
  const Gdiplus::GdiplusStartupInput input;
  requireGraphics(Gdiplus::GdiplusStartup(&token, &input, nullptr), message);
  return dd::ddexec_guard([token] { Gdiplus::GdiplusShutdown(token); });
}

}