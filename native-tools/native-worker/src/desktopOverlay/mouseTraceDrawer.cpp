#include "mouseTraceDrawer.h"

#include <gdiplus.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <stdexcept>
#include <utility>

namespace magichat::nativeWorker::desktopOverlay {
namespace {

void requireGraphics(Gdiplus::Status status) {
  if (status != Gdiplus::Ok) throw std::runtime_error("Mouse trail graphics operation failed.");
}

Gdiplus::Color color(const MouseTrailConfig& config, double strength) {
  const auto alpha = static_cast<BYTE>(std::clamp(strength, 0.0, 1.0) * 255.0 * config.opacity / 100.0);
  return {alpha, static_cast<BYTE>((config.color >> 16) & 0xffu),
    static_cast<BYTE>((config.color >> 8) & 0xffu), static_cast<BYTE>(config.color & 0xffu)};
}

template<typename Item>
void eraseExpired(std::deque<Item>& items, double now, double duration) {
  if (items.empty() || now - items.front().time < duration) return;
  const auto firstLive = std::partition_point(items.begin(), items.end(), [&](const auto& item) {
    return now - item.time >= duration;
  });
  items.erase(items.begin(), firstLive);
}

bool includeBounds(RECT& contentRect, Surface& surface, float left, float top, float right, float bottom) {
  if (right <= 0 || bottom <= 0 || left >= surface.width() || top >= surface.height()) return false;

  contentRect.left = std::min(contentRect.left, static_cast<LONG>(std::floor(std::max(left, 0.0f))));
  contentRect.top = std::min(contentRect.top, static_cast<LONG>(std::floor(std::max(top, 0.0f))));
  contentRect.right = std::max(contentRect.right,
    static_cast<LONG>(std::ceil(std::min(right, static_cast<float>(surface.width())))));
  contentRect.bottom = std::max(contentRect.bottom,
    static_cast<LONG>(std::ceil(std::min(bottom, static_cast<float>(surface.height())))));
  return true;
}
}

MouseTraceDrawer::MouseTraceDrawer(const Config& config) { apply(config); }

void MouseTraceDrawer::apply(const Config& config) {
  const auto& mouseTrailConfig = config.mouseTrailConfig;
  const auto key = mouseTrailConfig.triggerMode == TriggerMode::HOLD
    ? physicalKey(mouseTrailConfig.triggerKey) : PhysicalKey{};
  auto snapshot = mouseTrailConfig;
  const bool isHeld = key.virtualKey != 0 && (GetAsyncKeyState(static_cast<int>(key.virtualKey)) & 0x8000) != 0;
  _config = std::move(snapshot);
  _key = key;
  _isHeld = isHeld;
  _hasActiveStroke = false;
}

void MouseTraceDrawer::onMouseEvent(const MouseEvent& event) {
  if (event.type != MouseEventType::MOVE) return;
  if (_config.triggerMode != TriggerMode::ALWAYS && !_isHeld) return;
  const auto now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const auto positionX = static_cast<float>(event.positionX);
  const auto positionY = static_cast<float>(event.positionY);
  if (_hasActiveStroke && !_points.empty()) {
    const auto& previous = _points.back();
    const auto distance = std::hypot(positionX - previous.positionX, positionY - previous.positionY);
    if (distance < 1.0f || now - previous.time < 0.004) return;
    if (_config.hasParticles && distance >= 4.0f) {
      const auto angle = randomUnit() * 6.2831853f;
      const auto speed = 16.0f + randomUnit() * 36.0f;
      _particles.push_back({positionX, positionY, std::cos(angle) * speed, std::sin(angle) * speed, now});
      if (_particles.size() > 256) _particles.pop_front();
    }
  }
  const bool startsStroke = !_hasActiveStroke || _points.empty();
  _points.push_back({positionX, positionY, now, startsStroke});
  if (_points.size() > 512) _points.pop_front();
  _hasActiveStroke = true;
}

void MouseTraceDrawer::onKeyboardEvent(const KeyboardEvent& input) {
  if (_config.triggerMode != TriggerMode::HOLD) return;
  const bool matches = _key.scanCode == 0 ? input.virtualKey == _key.virtualKey
    : input.scanCode == _key.scanCode && input.isExtended == _key.isExtended;
  if (!matches) return;
  _isHeld = input.isDown;
  if (!_isHeld) _hasActiveStroke = false;
}

void MouseTraceDrawer::onDisplayBoundsChange(const RECT&) {
  _points.clear();
  _particles.clear();
  _hasActiveStroke = false;
}

bool MouseTraceDrawer::isEmpty() const {
  return _points.empty() && _particles.empty();
}

RECT MouseTraceDrawer::draw(Surface& surface) {
  RECT contentRect{surface.width(), surface.height(), 0, 0};
  surface.withGraphics([&](Gdiplus::Graphics& graphics) {
    const auto now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const auto duration = static_cast<double>(_config.duration) / 1000.0;
    drawPoints(graphics, surface, now, duration, contentRect);
    drawParticles(graphics, surface, now, duration, contentRect);
  });
  return IsRectEmpty(&contentRect) ? RECT{} : contentRect;
}

void MouseTraceDrawer::drawPoints(Gdiplus::Graphics& graphics, Surface& surface,
    double now, double duration, RECT& contentRect) {
  eraseExpired(_points, now, duration);

  const Point* previous = nullptr;
  for (const auto& point : _points) {
    const auto life = std::clamp(1.0 - (now - point.time) / duration, 0.0, 1.0);
    const auto radius = static_cast<float>(_config.width) * static_cast<float>(0.25 + 0.75 * life) * 0.5f;
    const auto margin = radius + 1.0f;
    const auto positionX = point.positionX;
    const auto positionY = point.positionY;
    const bool isConnected = previous != nullptr && !point.startsStroke;
    const auto startX = isConnected ? previous->positionX : positionX;
    const auto startY = isConnected ? previous->positionY : positionY;
    if (includeBounds(contentRect, surface, std::min(startX, positionX) - margin, std::min(startY, positionY) - margin,
        std::max(startX, positionX) + margin, std::max(startY, positionY) + margin)) {
      if (isConnected) {
        Gdiplus::Pen pen(color(_config, life * life), radius * 2.0f);
        requireGraphics(pen.SetStartCap(Gdiplus::LineCapRound));
        requireGraphics(pen.SetEndCap(Gdiplus::LineCapRound));
        requireGraphics(graphics.DrawLine(&pen, startX, startY, positionX, positionY));
      } else {
        Gdiplus::SolidBrush brush(color(_config, life * life));
        requireGraphics(graphics.FillEllipse(&brush, positionX - radius, positionY - radius, radius * 2, radius * 2));
      }
    }
    previous = &point;
  }
}

void MouseTraceDrawer::drawParticles(Gdiplus::Graphics& graphics, Surface& surface,
    double now, double duration, RECT& contentRect) {
  if (!_config.hasParticles) {
    _particles.clear();
  } else {
    eraseExpired(_particles, now, duration);
  }

  for (const auto& particle : _particles) {
    const auto age = static_cast<float>(now - particle.time);
    const auto life = std::clamp(1.0 - age / duration, 0.0, 1.0);
    const auto radius = static_cast<float>(std::max(1.0, _config.width * 0.2 * life));
    const auto positionX = particle.positionX + particle.velocityX * age;
    const auto positionY = particle.positionY + particle.velocityY * age + 24.0f * age * age;
    const auto margin = radius + 1.0f;
    if (includeBounds(contentRect, surface, positionX - margin, positionY - margin, positionX + margin, positionY + margin)) {
      Gdiplus::SolidBrush brush(color(_config, life * life));
      requireGraphics(graphics.FillEllipse(&brush, positionX - radius, positionY - radius, radius * 2, radius * 2));
    }
  }
}

float MouseTraceDrawer::randomUnit() {
  _randomState ^= _randomState << 13;
  _randomState ^= _randomState >> 17;
  _randomState ^= _randomState << 5;
  return static_cast<float>(_randomState & 0xffffu) / 65535.0f;
}

}