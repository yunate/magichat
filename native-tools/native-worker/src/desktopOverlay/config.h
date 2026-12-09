#pragma once

#include "../workerProtocol.h"
#include <string>

namespace magichat::nativeWorker::desktopOverlay {

enum class TriggerMode : std::uint8_t { HOLD = 0, ALWAYS = 1 };

struct MouseTrailConfig {
  bool isEnabled;
  TriggerMode triggerMode;
  std::string triggerKey;
  std::uint32_t color;
  std::uint32_t width;
  std::uint32_t duration;
  std::uint32_t opacity;
  bool hasParticles;
};

struct Config {
  MouseTrailConfig mouseTrailConfig;
};

}