#include "config.h"
#include "llHookInputCapture.h"
#include "colorUtil.h"
#include "jsonUtil.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace magichat::nativeWorker::desktopOverlay {
using namespace dd;
namespace json = native::jsonUtil;

namespace {

ddjson_value parseObject(const std::string& text) {
  auto parsed = ddjson::parse(text);
  if (!parsed.successful) {
    throw std::runtime_error("Invalid JSON at byte " + std::to_string(parsed.pos) + ": " + parsed.error_message);
  }
  return std::move(parsed.jv);
}

void validateAppearance(s64 width, s64 opacity) {
  if (width < 1 || width > 24 || opacity < 10 || opacity > 100) {
    throw std::runtime_error("Invalid desktop overlay appearance configuration.");
  }
}

}

struct MouseTrailConfig::Data {
  bool isEnabled;
  std::string triggerMode;
  std::string triggerKey;
  std::string color;
  s64 width;
  s64 duration;
  s64 opacity;
  bool hasParticles;
};

MouseTrailConfig MouseTrailConfig::parseConfig(const std::string& text) {
  const auto value = parseObject(text);
  const auto& fields = json::as_obj(value);
  return _toConfig(Data{
    .isEnabled = json::as_boolean(fields, "isEnabled"),
    .triggerMode = json::as_str(fields, "triggerMode"),
    .triggerKey = json::as_str(fields, "triggerKey"),
    .color = json::as_str(fields, "color"),
    .width = json::as_s64(fields, "width"),
    .duration = json::as_s64(fields, "duration"),
    .opacity = json::as_s64(fields, "opacity"),
    .hasParticles = json::as_boolean(fields, "hasParticles"),
  });
}

MouseTrailConfig MouseTrailConfig::_toConfig(const Data& data) {
  validateAppearance(data.width, data.opacity);
  if (data.duration < 100 || data.duration > 2000) throw std::runtime_error("Invalid mouse trail duration.");
  if (data.triggerMode != "hold" && data.triggerMode != "always") throw std::runtime_error("Invalid mouse trail trigger mode.");
  const auto& triggerKey = data.triggerKey;
  const auto isLetter = [](char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
  };
  if (triggerKey.empty() || triggerKey.size() > 64 || !isLetter(triggerKey.front()) || triggerKey == "Unidentified"
      || !std::all_of(triggerKey.begin(), triggerKey.end(), [&](char character) {
        return isLetter(character) || (character >= '0' && character <= '9');
      })) {
    throw std::runtime_error("Invalid desktop overlay physical key code.");
  }
  const auto triggerMode = data.triggerMode == "hold" ? TriggerMode::HOLD : TriggerMode::ALWAYS;
  if (triggerMode == TriggerMode::HOLD) physicalKey(triggerKey);
  return {data.isEnabled, triggerMode, triggerKey, native::colorUtil::rgb(data.color, "color"),
    static_cast<u32>(data.width), static_cast<u32>(data.duration), static_cast<u32>(data.opacity), data.hasParticles};
}

struct BoardConfig::Data {
  std::string wakeKey;
  std::string drawButton;
  std::string color;
  s64 width;
  s64 opacity;
};

BoardConfig BoardConfig::parseConfig(const std::string& text) {
  const auto value = parseObject(text);
  const auto& fields = json::as_obj(value);
  return _toConfig(Data{
    .wakeKey = json::as_str(fields, "wakeKey"),
    .drawButton = json::as_str(fields, "drawButton"),
    .color = json::as_str(fields, "color"),
    .width = json::as_s64(fields, "width"),
    .opacity = json::as_s64(fields, "opacity"),
  });
}

BoardConfig BoardConfig::_toConfig(const Data& data) {
  validateAppearance(data.width, data.opacity);
  if (data.wakeKey.empty() || data.wakeKey.size() > 64) throw std::runtime_error("Invalid desktop board wake key.");
  physicalKey(data.wakeKey);
  DrawButton button;
  if (data.drawButton == "left") button = DrawButton::LEFT;
  else if (data.drawButton == "right") button = DrawButton::RIGHT;
  else if (data.drawButton == "both") button = DrawButton::BOTH;
  else throw std::runtime_error("Invalid desktop board draw button.");
  return {data.wakeKey, button, native::colorUtil::rgb(data.color, "color"),
    static_cast<u32>(data.width), static_cast<u32>(data.opacity)};
}

Config decodeConfig(MessageId id, const std::string& text, const Config& current) {
  auto config = current;
  if (id == MessageId::MOUSE_TRAIL_UPDATE_CONFIG) config.mouseTrailConfig = MouseTrailConfig::parseConfig(text);
  else if (id == MessageId::DESKTOP_BOARD_UPDATE_CONFIG) config.boardConfig = BoardConfig::parseConfig(text);
  else throw std::invalid_argument("Unsupported desktop overlay configuration message.");
  return config;
}

}