#pragma once

#include "surface.h"

namespace magichat::nativeWorker::desktopOverlay {

class IDrawer {
public:
  virtual ~IDrawer() = default;
  virtual void onDisplayBoundsChange(const RECT& bounds) = 0;
  virtual bool isDirty() const = 0;
  virtual RECT draw(Surface& surface) = 0;
  virtual void clear() = 0;
};

}