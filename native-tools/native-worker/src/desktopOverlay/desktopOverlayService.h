#pragma once

#include "config.h"
#include "windowsResources.h"
#include "ddwin/ddnative_window.h"
#include <memory>
#include <optional>

namespace magichat::nativeWorker {

namespace desktopOverlay {
class LLHookInputCapture;
class Render;
}

class DesktopOverlayService final : public dd::ddnative_window {
public:
  DesktopOverlayService();
  ~DesktopOverlayService();
  DDWIN_PROC_CHAIN_DEFINE(DesktopOverlayService, ddnative_window);
  bool win_proc(HWND window, UINT message, WPARAM word, LPARAM data, LRESULT& result);
  std::optional<std::string> onMessage(MessageId id, const std::string& message);
  void setWindowConfig(const desktopOverlay::WindowConfig& config);
  bool hasInputSurface() const;

private:
  bool init_window() override;
  void _createResources(const desktopOverlay::Config& config);
  void _releaseResources();
  void _fail();
  void _draw();
  void _applyWindowConfig();
  void _applyCursor();

  std::unique_ptr<desktopOverlay::Render> _renderer;
  std::unique_ptr<desktopOverlay::LLHookInputCapture> _input;
  desktopOverlay::Config _config{{false, desktopOverlay::TriggerMode::ALWAYS, "ControlLeft", 0xff6b8e, 6, 700, 90, true}, std::nullopt};
  desktopOverlay::WindowConfig _windowConfig{};
  bool _hasInputSurface = false;
};

}