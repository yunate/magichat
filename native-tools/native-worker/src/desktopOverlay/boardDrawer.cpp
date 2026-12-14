#include "boardDrawer.h"
#include "desktopOverlayService.h"
#include "render.h"

#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace magichat::nativeWorker::desktopOverlay {
namespace {

void requireGraphics(Gdiplus::Status status) {
  if (status != Gdiplus::Ok) throw std::runtime_error("Desktop board graphics operation failed.");
}

unsigned int buttonMask(MouseButton button) {
  if (button == MouseButton::LEFT) return 1;
  if (button == MouseButton::RIGHT) return 2;
  return 0;
}

}

BoardDrawer::BoardDrawer(const Config& config, Render& renderer, DesktopOverlayService& overlay)
  : _renderer(renderer), _overlay(overlay) {
  constexpr std::array<int, 6> VIRTUAL_BUTTONS{0, VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
  for (std::size_t index = 1; index < VIRTUAL_BUTTONS.size(); ++index) {
    if ((GetAsyncKeyState(VIRTUAL_BUTTONS[index]) & 0x8000) != 0) _buttonOwners[index] = ButtonOwner::APPLICATION;
  }
  apply(config);
}

bool BoardDrawer::shouldConsumeMouseEvent(const MouseEvent& event) {
  auto& owner = _buttonOwners[static_cast<std::size_t>(event.button)];
  if (event.type == MouseEventType::BUTTON_DOWN) {
    if (owner == ButtonOwner::NONE) owner = _isActive ? ButtonOwner::BOARD : ButtonOwner::APPLICATION;
    return owner == ButtonOwner::BOARD;
  }
  if (event.type == MouseEventType::BUTTON_UP) {
    const bool isConsumed = owner == ButtonOwner::BOARD;
    owner = ButtonOwner::NONE;
    return isConsumed;
  }
  if (!_isActive) return false;
  if (event.type != MouseEventType::MOVE || !_overlay.hasInputSurface()) return true;
  return hasApplicationButtonsDown();
}

bool BoardDrawer::hasApplicationButtonsDown() const {
  return std::any_of(_buttonOwners.begin(), _buttonOwners.end(), [](ButtonOwner current) {
    return current == ButtonOwner::APPLICATION;
  });
}

void BoardDrawer::apply(const Config& config) {
  if (config.boardConfig) {
    if (!_isConfigured || _config.wakeKey != config.boardConfig->wakeKey) {
      _wakeKey.setKey(physicalKey(config.boardConfig->wakeKey));
    }
    _config = *config.boardConfig;
  }
  _isConfigured = config.boardConfig.has_value();
  _pressedButtons = 0;
}

void BoardDrawer::setActive(bool isActive) {
  _isActive = isActive;
  clear();
  _renderer.setExclusiveDrawer(isActive ? this : nullptr);
  _wakeKey.resetSequence();
  updateWindowConfig();
}

void BoardDrawer::updateWindowConfig() {
  _overlay.setWindowConfig({_isActive ? hasApplicationButtonsDown() : true});
}

void BoardDrawer::onKeyboardEvent(const KeyboardEvent& event) {
  if (_isConfigured && _wakeKey.onKeyboardEvent(event, _isActive, GetTickCount64())) setActive(!_isActive);
}

void BoardDrawer::clear() {
  _shouldClearInk = true;
  _pending.clear();
  _contentRect = {};
  _pressedButtons = 0;
  _needsPresent = true;
}

void BoardDrawer::onDisplayBoundsChange(const RECT&) { setActive(false); }

bool BoardDrawer::isDirty() const { return _needsPresent; }

bool BoardDrawer::onMouseEvent(const MouseEvent& event) {
  const bool isConsumed = shouldConsumeMouseEvent(event);
  const bool isButtonEvent = event.type == MouseEventType::BUTTON_DOWN || event.type == MouseEventType::BUTTON_UP;
  if (_isActive && isButtonEvent) updateWindowConfig();
  if (!_isActive || (isButtonEvent && !isConsumed)) return isConsumed;
  const POINT position{event.positionX, event.positionY};
  const auto mask = buttonMask(event.button);
  const auto allowed = _config.drawButton == DrawButton::BOTH ? 3u
    : _config.drawButton == DrawButton::LEFT ? 1u : 2u;
  if (event.type == MouseEventType::BUTTON_DOWN && (mask & allowed) != 0) {
    _pressedButtons |= mask;
    _previous = position;
    appendSegment(position, position);
  } else if (event.type == MouseEventType::MOVE && _pressedButtons != 0) {
    if (_previous.x != position.x || _previous.y != position.y) appendSegment(_previous, position);
    _previous = position;
  } else if (event.type == MouseEventType::BUTTON_UP && (_pressedButtons & mask) != 0) {
    if (_previous.x != position.x || _previous.y != position.y) appendSegment(_previous, position);
    _previous = position;
    _pressedButtons &= ~mask;
  }
  return isConsumed;
}

void BoardDrawer::appendSegment(POINT start, POINT end) {
  _pending.push_back({start, end, _config.color, _config.width, _config.opacity});
  _needsPresent = true;
}

void BoardDrawer::drawSegment(const Segment& segment) {
  const auto startX = static_cast<float>(segment.start.x);
  const auto startY = static_cast<float>(segment.start.y);
  const auto endX = static_cast<float>(segment.end.x);
  const auto endY = static_cast<float>(segment.end.y);
  const auto width = static_cast<float>(segment.width);
  const auto margin = width * 0.5f + 2.0f;
  const RECT bounds{
    static_cast<LONG>(std::floor(std::clamp(std::min(startX, endX) - margin, 0.0f, static_cast<float>(_ink->width())))),
    static_cast<LONG>(std::floor(std::clamp(std::min(startY, endY) - margin, 0.0f, static_cast<float>(_ink->height())))),
    static_cast<LONG>(std::ceil(std::clamp(std::max(startX, endX) + margin, 0.0f, static_cast<float>(_ink->width())))),
    static_cast<LONG>(std::ceil(std::clamp(std::max(startY, endY) + margin, 0.0f, static_cast<float>(_ink->height())))),
  };
  if (IsRectEmpty(&bounds)) return;
  const Gdiplus::Color color((static_cast<Gdiplus::ARGB>(segment.opacity * 255 / 100) << 24) | segment.color);
  _ink->withGraphics([&](Gdiplus::Graphics& graphics) {
    if (segment.start.x == segment.end.x && segment.start.y == segment.end.y) {
      Gdiplus::SolidBrush brush(color);
      requireGraphics(brush.GetLastStatus());
      requireGraphics(graphics.FillEllipse(&brush, startX - width * 0.5f, startY - width * 0.5f, width, width));
    } else {
      Gdiplus::Pen pen(color, width);
      requireGraphics(pen.GetLastStatus());
      requireGraphics(pen.SetStartCap(Gdiplus::LineCapRound));
      requireGraphics(pen.SetEndCap(Gdiplus::LineCapRound));
      requireGraphics(graphics.DrawLine(&pen, startX, startY, endX, endY));
    }
  });
  RECT combined{};
  UnionRect(&combined, &_contentRect, &bounds);
  _contentRect = combined;
}

RECT BoardDrawer::draw(Surface& surface) {
  if (_shouldClearInk) {
    _ink.reset();
    _shouldClearInk = false;
  }
  if (!_isActive) {
    _needsPresent = false;
    return {};
  }
  surface.withGraphics([](Gdiplus::Graphics& graphics) {
    requireGraphics(graphics.Clear(Gdiplus::Color(1, 0, 0, 0)));
  });
  if (!_pending.empty()) {
    if (!_ink) _ink = std::make_unique<Surface>(surface.width(), surface.height());
    for (const auto& segment : _pending) drawSegment(segment);
    _pending.clear();
  }
  if (_ink) surface.composite(*_ink, _contentRect);
  _needsPresent = false;
  return {0, 0, surface.width(), surface.height()};
}

}