#include "boardConfig.h"
#include "../graphics/llHookInputCapture.h"
#include "colorUtil.h"
#include "jsonUtil.h"
#include <stdexcept>

namespace magichat::nativeWorker::desktopOverlay {
namespace json = native::jsonUtil;

static BoardOperationType parseTool(const std::string& tool) {
  if (tool == "pencil") {
    return BoardOperationType::PENCIL;
  }
  if (tool == "rectangle") {
    return BoardOperationType::RECTANGLE;
  }
  if (tool == "text") {
    return BoardOperationType::TEXT;
  }
  if (tool == "arrow") {
    return BoardOperationType::ARROW;
  }
  if (tool == "number") {
    return BoardOperationType::NUMBER;
  }
  throw std::runtime_error("Invalid desktop board tool.");
}

static ArrowStyle parseArrowStyle(const std::string& style) {
  if (style == "solid") {
    return ArrowStyle::SOLID;
  }
  if (style == "open") {
    return ArrowStyle::OPEN;
  }
  if (style == "double") {
    return ArrowStyle::DOUBLE;
  }
  if (style == "line") {
    return ArrowStyle::LINE;
  }
  throw std::runtime_error("Invalid desktop board arrow style.");
}

static TextConfig parseText(const json::Object& config) {
  const auto& family = json::as_str(config, "fontFamily");
  const auto size = json::as_s64(config, "fontSize");
  const auto opacity = json::as_s64(config, "opacity");
  wchar_t name[LF_FACESIZE]{};
  if (family.find('\0') != std::string::npos ||
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, family.c_str(), -1, name, LF_FACESIZE) <= 1 ||
      size < 6 || size > 144 || opacity < 10 || opacity > 100) {
    throw std::runtime_error("Invalid desktop board text configuration.");
  }
  return {name, static_cast<int>(size), json::as_boolean(config, "bold"), json::as_boolean(config, "italic"),
    json::as_boolean(config, "underline"), native::colorUtil::rgb(json::as_str(config, "color"), "color"), static_cast<int>(opacity)};
}

static RectangleShape parseShape(const json::Object& rectangle) {
  if (!rectangle.contains("shape")) {
    return RectangleShape::RECTANGLE;
  }
  const auto& shape = json::as_str(rectangle, "shape");
  if (shape == "rectangle") {
    return RectangleShape::RECTANGLE;
  }
  if (shape == "circle") {
    return RectangleShape::CIRCLE;
  }
  if (shape == "ellipse") {
    return RectangleShape::ELLIPSE;
  }
  throw std::runtime_error("Invalid desktop board rectangle shape.");
}

static BoardStrokeConfig parseStroke(const json::Object& config) {
  const auto width = json::as_s64(config, "width");
  const auto opacity = json::as_s64(config, "opacity");
  if (width < 1 || width > 24 || opacity < 10 || opacity > 100) {
    throw std::runtime_error("Invalid desktop board stroke configuration.");
  }
  const auto color = native::colorUtil::rgb(json::as_str(config, "color"), "color");
  return {color, static_cast<dd::u32>(width), static_cast<dd::u32>(opacity)};
}

std::optional<BoardConfig> BoardConfig::parseConfig(const std::string& text) {
  const auto parsed = dd::ddjson::parse("[" + text + "]");
  if (!parsed.successful) {
    throw std::runtime_error("Invalid JSON at byte " + std::to_string(parsed.pos) + ": " + parsed.error_message);
  }
  const auto& values = parsed.jv.as_array();
  if (values.size() != 1) throw std::runtime_error("Expected one desktop board configuration.");
  if (values.front().is_null()) return std::nullopt;
  const auto& fields = json::as_obj(values.front());
  const auto toolbarHandle = json::as_s64(fields, "toolbarHandle");
  const auto toolbarProcessId = json::as_s64(fields, "toolbarProcessId");
  if (toolbarHandle <= 0 || toolbarHandle > UINT32_MAX ||
      toolbarProcessId <= 0 || toolbarProcessId > UINT32_MAX) {
    throw std::runtime_error("Invalid board toolbar window identity.");
  }
  const auto wakeKey = json::as_str(fields, "wakeKey");
  if (wakeKey.empty() || wakeKey.size() > 64) {
    throw std::runtime_error("Invalid desktop board wake key.");
  }
  physicalKey(wakeKey);
  const auto& rectangle = json::as_obj(fields.at("rectangle"));
  BoardConfig config{wakeKey, parseTool(json::as_str(fields, "left")), parseTool(json::as_str(fields, "right")),
    parseStroke(json::as_obj(fields.at("pencil"))),
    RectangleConfig{parseStroke(rectangle), rectangle.contains("filled") && json::as_boolean(rectangle, "filled"),
      parseShape(rectangle)},
    static_cast<dd::u32>(toolbarHandle),
    static_cast<dd::u32>(toolbarProcessId)};
  if (fields.contains("text") || config.left == BoardOperationType::TEXT || config.right == BoardOperationType::TEXT) {
    config.text = parseText(json::as_obj(fields.at("text")));
  }
  if (fields.contains("arrow") || config.left == BoardOperationType::ARROW || config.right == BoardOperationType::ARROW) {
    const auto& arrow = json::as_obj(fields.at("arrow"));
    config.arrow = {parseStroke(arrow), parseArrowStyle(json::as_str(arrow, "style"))};
  }
  if (fields.contains("number") || config.left == BoardOperationType::NUMBER || config.right == BoardOperationType::NUMBER) {
    const auto& marker = json::as_obj(fields.at("number"));
    const auto diameter = json::as_s64(marker, "diameter");
    const auto size = json::as_s64(marker, "fontSize");
    const auto opacity = json::as_s64(marker, "opacity");
    if (diameter < 12 || diameter > 160 || size < 8 || size > 100 || opacity < 10 || opacity > 100) {
      throw std::runtime_error("Invalid desktop board number style.");
    }
    config.number = {static_cast<int>(diameter), static_cast<int>(size),
      native::colorUtil::rgb(json::as_str(marker, "color"), "color"),
      native::colorUtil::rgb(json::as_str(marker, "textColor"), "textColor"), static_cast<int>(opacity)};
  }
  return config;
}

}