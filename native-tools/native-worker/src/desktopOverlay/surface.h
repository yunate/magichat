#pragma once

#include "windowsResources.h"
#include <functional>

namespace Gdiplus {
class Graphics;
}

namespace magichat::nativeWorker::desktopOverlay {

class Surface {
public:
  Surface(int width, int height);
  ~Surface();
  Surface(const Surface&) = delete;
  Surface& operator=(const Surface&) = delete;

  int width() const { return _width; }
  int height() const { return _height; }
  BYTE* pixels() const { return static_cast<BYTE*>(_bits); }
  void clear();
  void withGraphics(const std::function<void(Gdiplus::Graphics&)>& draw);
  void updateToWindow(HWND window, const POINT& position, const RECT& dirtyRect);

private:
  int _width;
  int _height;
  native::OwnedDc _dc;
  native::OwnedBitmap _bitmap;
  void* _bits = nullptr;
  HGDIOBJ _previous = nullptr;
  bool _hasPresented = false;
};

}