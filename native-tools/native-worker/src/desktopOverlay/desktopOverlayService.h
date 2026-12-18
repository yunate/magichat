#pragma once

#include "boardDrawer/boardWindow.h"
#include "mouseTraceDrawer/mouseTraceWindow.h"
#include "../workerProtocol.h"
#include <memory>
#include <optional>

namespace magichat::nativeWorker {

namespace desktopOverlay {
class LLHookInputCapture;
}

class DesktopOverlayService final {
public:
  DesktopOverlayService();
  ~DesktopOverlayService();
  std::optional<std::string> onPipeMessage(MessageId id, const std::string& message);

private:
  using MouseTrailConfig = desktopOverlay::MouseTrailConfig;
  using BoardConfig = desktopOverlay::BoardConfig;

  void _onBoardActive(bool isActive);
  bool _onMouseEvent(const desktopOverlay::MouseEvent& event);
  bool _onKeyboardEvent(const desktopOverlay::KeyboardEvent& event);

  desktopOverlay::BoardWindow _board;
  desktopOverlay::MouseTraceWindow _trace;
  std::unique_ptr<desktopOverlay::LLHookInputCapture> _input;
};

}