#pragma once

#include "windowsResources.h"
#include <cstddef>

namespace magichat::nativeWorker::desktopOverlay {

enum class EditType { NONE, MOVE, RESIZE };

struct EditHitTest {
  POINT point{};
  EditType type = EditType::NONE;
  HCURSOR cursor = nullptr; // Borrowed system cursor, valid throughout the gesture.
  std::size_t controlIndex = 0;
};

}