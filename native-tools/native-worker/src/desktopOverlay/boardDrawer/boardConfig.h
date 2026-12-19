#pragma once

#include <ddbase/dddef.h>
#include <optional>
#include <string>

namespace magichat::nativeWorker::desktopOverlay {

enum class BoardOperationType { PENCIL, RECTANGLE, TEXT, ARROW, NUMBER };

struct NumberConfig {
  int diameter = 32;
  int fontSize = 18;
  dd::u32 color = 0xef4444;
  dd::u32 textColor = 0xffffff;
  int opacity = 100;
};

struct TextConfig {
  std::wstring fontFamily = L"Microsoft YaHei UI";
  int fontSize = 24;
  bool bold = false;
  bool italic = false;
  bool underline = false;
  dd::u32 color = 0xff6b8e;
  int opacity = 100;
  bool operator==(const TextConfig&) const = default;
};

struct BoardStrokeConfig {
  dd::u32 color = 0xff6b8e;
  dd::u32 width = 6;
  dd::u32 opacity = 90;
};

using PencilConfig = BoardStrokeConfig;
enum class ArrowStyle { LINE, SOLID, OPEN, DOUBLE };

struct ArrowConfig : BoardStrokeConfig {
  ArrowStyle style = ArrowStyle::SOLID;
};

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
  TextConfig text{};
  ArrowConfig arrow{};
  NumberConfig number{};
};

}