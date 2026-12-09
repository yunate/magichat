#pragma once

#include "config.h"
#include "input.h"
#include "surface.h"

namespace magichat::nativeWorker::desktopOverlay {

class IDrawer {
public:
  virtual ~IDrawer() = default;
  virtual void apply(const Config& config) = 0;
  virtual void onMouseEvent(const MouseEvent& event) = 0;
  virtual void onKeyboardEvent(const KeyboardEvent& input) = 0;
  virtual void onDisplayBoundsChange(const RECT& bounds) = 0;
  virtual bool isEmpty() const = 0;
  virtual RECT draw(Surface& surface) = 0;
};

}