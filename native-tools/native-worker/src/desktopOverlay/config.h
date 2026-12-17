#pragma once

#include "../workerProtocol.h"
#include "windowsResources.h"
#include <ddbase/dddef.h>
#include <string>
#include <optional>

namespace magichat::nativeWorker::desktopOverlay {

enum class TriggerMode : dd::u8 { HOLD, ALWAYS };

struct MouseTrailConfig {
  static MouseTrailConfig parseConfig(const std::string& text);

  bool isEnabled;
  TriggerMode triggerMode;
  std::string triggerKey;
  dd::u32 color;
  dd::u32 width;
  dd::u32 duration;
  dd::u32 opacity;
  bool hasParticles;

private:
  struct Data;
  static MouseTrailConfig _toConfig(const Data& data);
};

enum class DrawButton : dd::u8 { LEFT, RIGHT, BOTH };

struct BoardConfig {
  static BoardConfig parseConfig(const std::string& text);

  std::string wakeKey;
  DrawButton drawButton;
  dd::u32 color;
  dd::u32 width;
  dd::u32 opacity;

private:
  struct Data;
  static BoardConfig _toConfig(const Data& data);
};

struct Config {
  MouseTrailConfig mouseTrailConfig{};
  std::optional<BoardConfig> boardConfig;
};

struct WindowConfig {
  bool isTransparent = true;
  // Borrowed from the system or a board operation; keep valid until this configuration is replaced.
  HCURSOR cursor = LoadCursorW(nullptr, IDC_ARROW);
};

Config decodeConfig(MessageId id, const std::string& text, const Config& current);

}