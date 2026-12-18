#pragma once

#include <ddbase/dddef.h>
#include <string>

namespace magichat::nativeWorker::desktopOverlay {

enum class TriggerMode : dd::u8 { HOLD, ALWAYS };

struct MouseTrailConfig {
  static MouseTrailConfig parseConfig(const std::string& text);

  bool isEnabled = false;
  TriggerMode triggerMode = TriggerMode::ALWAYS;
  std::string triggerKey = "ControlLeft";
  dd::u32 color = 0xff6b8e;
  dd::u32 width = 6;
  dd::u32 duration = 700;
  dd::u32 opacity = 90;
  bool hasParticles = true;

private:
  struct Data;
  static MouseTrailConfig _toConfig(const Data& data);
};

}