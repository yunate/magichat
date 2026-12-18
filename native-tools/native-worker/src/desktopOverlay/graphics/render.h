#pragma once

#include "surface.h"
#include <ddbase/ddexec_guard.hpp>

namespace magichat::nativeWorker::desktopOverlay {

class Render {
public:
  virtual ~Render() = default;
  Render(const Render&) = delete;
  Render& operator=(const Render&) = delete;
  const RECT& displayBounds() const { return _desktopRect; }
  POINT toLocal(POINT position) const;
  bool updateDisplayBounds();
  void markDirty(bool isDirty);
  virtual bool isDirty() const;
  virtual bool draw(HWND window) = 0;

protected:
  explicit Render(const char* graphicsError = "Desktop overlay graphics operation failed.");
  Surface& surface() const { return *_surface; }
  void ensureSurface();
  void present(HWND window, const RECT& contentRect);

private:
  virtual void onDisplayBoundsChange() = 0;

  dd::ddexec_guard _shutdownGdiPlus;
  std::unique_ptr<Surface> _surface;
  RECT _desktopRect{};
  RECT _presentedRect{};
  bool _isDirty = false;
};

}