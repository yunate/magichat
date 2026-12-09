#pragma once

#include "config.h"
#include "windowsResources.h"
#include <memory>
#include <optional>

namespace magichat::nativeWorker {

namespace desktopOverlay {
class LLHookInputCapture;
class Render;
}

class DesktopOverlayService {
public:
  DesktopOverlayService();
  ~DesktopOverlayService();
  std::optional<Bytes> onMessage(MessageId id, const Bytes& message);

private:
  Bytes handleUpdateConfig(const Bytes& message);
  void createResources(const desktopOverlay::Config& config);
  void registerWindowClass();
  void createOverlayWindow();
  void releaseResources();
  void apply(const desktopOverlay::Config& config);
  void fail();
  void draw();
  static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM word, LPARAM data);
  static desktopOverlay::Config decodeConfig(const Bytes& message);

  std::wstring _windowClassName;
  native::OwnedWindowClass _windowClass;
  native::OwnedWindow _window;
  std::unique_ptr<desktopOverlay::Render> _renderer;
  std::unique_ptr<desktopOverlay::LLHookInputCapture> _input;
};

}