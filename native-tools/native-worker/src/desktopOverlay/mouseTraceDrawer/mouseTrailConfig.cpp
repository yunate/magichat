#include "mouseTrailConfig.h"
#include "../graphics/llHookInputCapture.h"
#include "colorUtil.h"
#include "jsonUtil.h"
#include <algorithm>
#include <stdexcept>

namespace magichat::nativeWorker::desktopOverlay {
namespace json = native::jsonUtil;

struct MouseTrailConfig::Data {
  bool isEnabled;
  std::string triggerMode;
  std::string triggerKey;
  std::string color;
  dd::s64 width;
  dd::s64 duration;
  dd::s64 opacity;
  bool hasParticles;
};

MouseTrailConfig MouseTrailConfig::parseConfig(const std::string& text) {
  const auto parsed = dd::ddjson::parse(text);
  if (!parsed.successful) {
    throw std::runtime_error("Invalid JSON at byte " + std::to_string(parsed.pos) + ": " + parsed.error_message);
  }
  const auto& fields = json::as_obj(parsed.jv);
  return _toConfig({
    json::as_boolean(fields, "isEnabled"),
    json::as_str(fields, "triggerMode"),
    json::as_str(fields, "triggerKey"),
    json::as_str(fields, "color"),
    json::as_s64(fields, "width"),
    json::as_s64(fields, "duration"),
    json::as_s64(fields, "opacity"),
    json::as_boolean(fields, "hasParticles")
  });
}

MouseTrailConfig MouseTrailConfig::_toConfig(const Data& data) {
  const auto color = native::colorUtil::rgb(data.color, "color");
  if (data.width < 1 || data.width > 24 || data.opacity < 10 || data.opacity > 100) {
    throw std::runtime_error("Invalid desktop overlay appearance configuration.");
  }
  if (data.duration < 100 || data.duration > 2000) throw std::runtime_error("Invalid mouse trail duration.");
  if (data.triggerMode != "hold" && data.triggerMode != "always") {
    throw std::runtime_error("Invalid mouse trail trigger mode.");
  }
  const auto isLetter = [](char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
  };
  if (data.triggerKey.empty() || data.triggerKey.size() > 64 || !isLetter(data.triggerKey.front()) ||
      data.triggerKey == "Unidentified" ||
      !std::all_of(data.triggerKey.begin(), data.triggerKey.end(), [&](char character) {
        return isLetter(character) || (character >= '0' && character <= '9');
      })) throw std::runtime_error("Invalid desktop overlay physical key code.");
  const auto mode = data.triggerMode == "hold" ? TriggerMode::HOLD : TriggerMode::ALWAYS;
  if (mode == TriggerMode::HOLD) physicalKey(data.triggerKey);
  return {data.isEnabled, mode, data.triggerKey, color, static_cast<dd::u32>(data.width),
    static_cast<dd::u32>(data.duration), static_cast<dd::u32>(data.opacity), data.hasParticles};
}

}