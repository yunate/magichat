#include "surface.h"

#include <gdiplus.h>
#include <cstring>
#include <stdexcept>

namespace magichat::nativeWorker::desktopOverlay {

using magichat::native::requireWindows;

namespace {
void requireGraphics(Gdiplus::Status status) {
  if (status != Gdiplus::Ok) throw std::runtime_error("Desktop overlay graphics operation failed.");
}
}

Surface::Surface(int width, int height) : _width(width), _height(height), _dc(CreateCompatibleDC(nullptr)) {
  requireWindows(_dc != nullptr, "Create mouse trail drawing context");
  BITMAPINFO description{};
  description.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  description.bmiHeader.biWidth = width;
  description.bmiHeader.biHeight = -height;
  description.bmiHeader.biPlanes = 1;
  description.bmiHeader.biBitCount = 32;
  description.bmiHeader.biCompression = BI_RGB;
  _bitmap.reset(CreateDIBSection(_dc.get(), &description, DIB_RGB_COLORS, &_bits, nullptr, 0));
  requireWindows(_bitmap != nullptr, "Create mouse trail bitmap");
  _previous = SelectObject(_dc.get(), _bitmap.get());
  requireWindows(_previous != nullptr && _previous != HGDI_ERROR, "Select mouse trail bitmap");
  clear();
}

Surface::~Surface() { SelectObject(_dc.get(), _previous); }

void Surface::clear() {
  std::memset(pixels(), 0, static_cast<std::size_t>(width()) * height() * 4);
}

void Surface::withGraphics(const std::function<void(Gdiplus::Graphics&)>& draw) {
  Gdiplus::Bitmap bitmap(width(), height(), width() * 4, PixelFormat32bppPARGB, pixels());
  requireGraphics(bitmap.GetLastStatus());
  Gdiplus::Graphics graphics(&bitmap);
  requireGraphics(graphics.GetLastStatus());
  requireGraphics(graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias));
  draw(graphics);
}

void Surface::updateToWindow(HWND window, const POINT& position, const RECT& dirtyRect) {
  POINT source{};
  SIZE size{width(), height()};
  const RECT updateRect = _hasPresented ? dirtyRect : RECT{0, 0, width(), height()};
  BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
  UPDATELAYEREDWINDOWINFO update{};
  update.cbSize = sizeof(update);
  update.pptDst = &position;
  update.psize = &size;
  update.hdcSrc = _dc.get();
  update.pptSrc = &source;
  update.pblend = &blend;
  update.dwFlags = ULW_ALPHA;
  update.prcDirty = &updateRect;
  requireWindows(UpdateLayeredWindowIndirect(window, &update), "Present mouse trail overlay");
  _hasPresented = true;
}

}