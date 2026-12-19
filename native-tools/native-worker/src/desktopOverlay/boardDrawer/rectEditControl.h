#pragma once

#include "editHitTest.h"

namespace magichat::nativeWorker::desktopOverlay {

class Surface;

class RectEditControl final {
public:
  RectEditControl() = delete;
  static EditHitTest hitTest(POINT start, POINT end, POINT position);
  static void onMove(POINT& start, POINT& end, POINT offset);
  static POINT squareEnd(POINT start, POINT end);
  static void onResize(POINT& start, POINT& end, EditHitTest& hit, POINT offset, bool keepSquare = false);
  static RECT drawControl(Surface& surface, POINT start, POINT end);
};

}