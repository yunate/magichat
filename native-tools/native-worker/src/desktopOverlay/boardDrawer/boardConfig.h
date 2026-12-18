#pragma once

#include <ddbase/dddef.h>
#include <optional>
#include <string>

namespace magichat::nativeWorker::desktopOverlay {

enum class BoardOperationType { PENCIL, RECTANGLE };

struct BoardStrokeConfig {
  dd::u32 color = 0xff6b8e;
  dd::u32 width = 6;
  dd::u32 opacity = 90;
};

using PencilConfig = BoardStrokeConfig;
enum class RectangleShape { RECTANGLE, CIRCLE, ELLIPSE };

struct RectangleConfig : BoardStrokeConfig {
  bool filled = false;
  RectangleShape shape = RectangleShape::RECTANGLE;
};

struct BoardConfig {
  static std::optional<BoardConfig> parseConfig(const std::string& text);

  std::string wakeKey = "ControlLeft";
  BoardOperationType left = BoardOperationType::PENCIL;
  BoardOperationType right = BoardOperationType::RECTANGLE;
  PencilConfig pencil{};
  RectangleConfig rectangle{};
  dd::u32 toolbarHandle = 0;
  dd::u32 toolbarProcessId = 0;
};

}