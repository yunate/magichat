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
  clear();

  _graphicsBitmap = std::make_unique<Gdiplus::Bitmap>(width, height, width * 4, PixelFormat32bppPARGB, pixels());
  requireGraphics(_graphicsBitmap->GetLastStatus());
  _graphics = std::make_unique<Gdiplus::Graphics>(_graphicsBitmap.get());
  requireGraphics(_graphics->GetLastStatus());
  requireGraphics(_graphics->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias));
  _previous = SelectObject(_dc.get(), _bitmap.get());
  requireWindows(_previous != nullptr && _previous != HGDI_ERROR, "Select mouse trail bitmap");
}

Surface::~Surface() {
  _graphics.reset();
  _graphicsBitmap.reset();
  SelectObject(_dc.get(), _previous);
}

void Surface::printClient(HWND window, BYTE background) {
  std::memset(pixels(), background, static_cast<std::size_t>(width()) * height() * 4);
  SendMessageW(window, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(_dc.get()), PRF_CLIENT);
  GdiFlush();
}

RECT Surface::drawAt(const Surface& source, POINT origin) {
  withGraphics([&](Gdiplus::Graphics& graphics) {
    requireGraphics(graphics.DrawImage(source._graphicsBitmap.get(), static_cast<int>(origin.x), static_cast<int>(origin.y)));
  });
  const RECT frame{origin.x, origin.y, origin.x + source.width(), origin.y + source.height()};
  const RECT canvas{0, 0, width(), height()};
  RECT bounds{};
  IntersectRect(&bounds, &frame, &canvas);
  return bounds;
}

void Surface::clear() {
  std::memset(pixels(), 0, static_cast<std::size_t>(width()) * height() * 4);
}

void Surface::withGraphics(const std::function<void(Gdiplus::Graphics&)>& draw) {
  draw(*_graphics);
  _graphics->Flush(Gdiplus::FlushIntentionSync);
  requireGraphics(_graphics->GetLastStatus());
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

void Surface::composite(const Surface& source, const RECT& rect) {
  if (IsRectEmpty(&rect)) return;
  withGraphics([&](Gdiplus::Graphics& graphics) {
    requireGraphics(graphics.DrawImage(source._graphicsBitmap.get(),
      Gdiplus::Rect(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top),
      rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, Gdiplus::UnitPixel));
  });
}

}