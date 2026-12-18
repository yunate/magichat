#include "desktopOverlayService.h"
#include "graphics/llHookInputCapture.h"

namespace magichat::nativeWorker {

DesktopOverlayService::DesktopOverlayService()
  : _board([this](bool isActive) { _onBoardActive(isActive); }) {
  _trace.setActive(true);
}
DesktopOverlayService::~DesktopOverlayService() = default;

std::optional<std::string> DesktopOverlayService::onPipeMessage(MessageId id, const std::string& message) {
  if (id != MessageId::MOUSE_TRAIL_UPDATE_CONFIG && id != MessageId::DESKTOP_BOARD_UPDATE_CONFIG) {
    return std::nullopt;
  }

  if (id == MessageId::MOUSE_TRAIL_UPDATE_CONFIG) {
    _trace.applyConfig(MouseTrailConfig::parseConfig(message));
  } else if (id == MessageId::DESKTOP_BOARD_UPDATE_CONFIG) {
    _board.applyConfig(BoardConfig::parseConfig(message).value_or(BoardConfig{}));
  }

  if (!_input) {
    _input = std::make_unique<desktopOverlay::LLHookInputCapture>(
      [this](const desktopOverlay::MouseEvent& event) { return _onMouseEvent(event); },
      [this](const desktopOverlay::KeyboardEvent& event) { return _onKeyboardEvent(event); });
  }
  return std::string{};
}

void DesktopOverlayService::_onBoardActive(bool isActive) {
  _board.setActive(isActive);
  _trace.setActive(!isActive);
}

bool DesktopOverlayService::_onMouseEvent(const desktopOverlay::MouseEvent& event) {
  _trace.onMouseEvent(event);
  return _board.onMouseEvent(event);
}

bool DesktopOverlayService::_onKeyboardEvent(const desktopOverlay::KeyboardEvent& event) {
  _trace.onKeyboardEvent(event);
  return _board.onKeyboardEvent(event);
}
}