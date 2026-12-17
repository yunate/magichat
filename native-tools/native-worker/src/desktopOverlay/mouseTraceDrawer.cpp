#include "mouseTraceDrawer.h"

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

MouseTraceDrawer::MouseTraceDrawer(const Config& config) {
  requireGraphics(_pen.GetLastStatus());
  requireGraphics(_pen.SetStartCap(Gdiplus::LineCapRound));
  requireGraphics(_pen.SetEndCap(Gdiplus::LineCapRound));
  requireGraphics(_brush.GetLastStatus());
  apply(config);
}

void MouseTraceDrawer::apply(const Config& config) {
  const auto& mouseTrailConfig = config.mouseTrailConfig;
  const auto key = mouseTrailConfig.triggerMode == TriggerMode::HOLD
    ? physicalKey(mouseTrailConfig.triggerKey) : PhysicalKey{};
  auto snapshot = mouseTrailConfig;
  const bool isHeld = key.virtualKey != 0 && (GetAsyncKeyState(static_cast<int>(key.virtualKey)) & 0x8000) != 0;
  _config = std::move(snapshot);
  _duration = static_cast<double>(_config.duration) / 1000.0;
  _inverseDuration = 1.0 / _duration;
  _rgb = _config.color & 0x00ffffffu;
  _key = key;
  _isHeld = isHeld;
  _hasActiveStroke = false;
  if (!_config.isEnabled) clear();
}

bool MouseTraceDrawer::onMouseEvent(const MouseEvent& event) {
  if (!_config.isEnabled || event.type != MouseEventType::MOVE) return false;
  if (_config.triggerMode != TriggerMode::ALWAYS && !_isHeld) return false;
  const auto now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const auto positionX = static_cast<float>(event.positionX);
  const auto positionY = static_cast<float>(event.positionY);
  if (_hasActiveStroke && !_points.empty()) {
    const auto& previous = _points.back();
    const auto distance = std::hypot(positionX - previous.positionX, positionY - previous.positionY);
    if (distance < 1.0f || now - previous.time < 0.004) return false;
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
  return false;
}

bool MouseTraceDrawer::onKeyboardEvent(const KeyboardEvent& input) {
  if (_config.triggerMode != TriggerMode::HOLD) return false;
  const bool matches = _key.scanCode == 0 ? input.virtualKey == _key.virtualKey
    : input.scanCode == _key.scanCode && input.isExtended == _key.isExtended;
  if (!matches) return false;
  _isHeld = input.isDown;
  if (!_isHeld) _hasActiveStroke = false;
  return false;
}

void MouseTraceDrawer::onDisplayBoundsChange(const RECT&) {
  clear();
}

void MouseTraceDrawer::clear() {
  _points.clear();
  _particles.clear();
  _hasActiveStroke = false;
  _isHeld = _key.virtualKey != 0 && (GetAsyncKeyState(static_cast<int>(_key.virtualKey)) & 0x8000) != 0;
}

bool MouseTraceDrawer::isDirty() const {
  return !_points.empty() || !_particles.empty();
}

RECT MouseTraceDrawer::draw(Surface& surface) {
  RECT contentRect{surface.width(), surface.height(), 0, 0};
  surface.withGraphics([&](Gdiplus::Graphics& graphics) {
    const auto now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    drawPoints(graphics, surface, now, _duration, contentRect);
    drawParticles(graphics, surface, now, _duration, contentRect);
  });
  return IsRectEmpty(&contentRect) ? RECT{} : contentRect;
}

void MouseTraceDrawer::drawPoints(Gdiplus::Graphics& graphics, Surface& surface,
    double now, double duration, RECT& contentRect) {
  eraseExpired(_points, now, duration);
  if (_points.empty()) return;

  const Point* previous = nullptr;
  const auto width = static_cast<float>(_config.width);
  for (const auto& point : _points) {
    const auto life = std::clamp(1.0 - (now - point.time) * _inverseDuration, 0.0, 1.0);
    const auto radius = width * static_cast<float>(0.25 + 0.75 * life) * 0.5f;
    const auto margin = radius + 1.0f;
    const auto positionX = point.positionX;
    const auto positionY = point.positionY;
    const bool isConnected = previous != nullptr && !point.startsStroke;
    const auto startX = isConnected ? previous->positionX : positionX;
    const auto startY = isConnected ? previous->positionY : positionY;
    if (includeBounds(contentRect, surface, std::min(startX, positionX) - margin, std::min(startY, positionY) - margin,
        std::max(startX, positionX) + margin, std::max(startY, positionY) + margin)) {
      if (isConnected) {
        requireGraphics(_pen.SetColor(color(life * life)));
        requireGraphics(_pen.SetWidth(radius * 2.0f));
        requireGraphics(graphics.DrawLine(&_pen, startX, startY, positionX, positionY));
      } else {
        requireGraphics(_brush.SetColor(color(life * life)));
        requireGraphics(graphics.FillEllipse(&_brush, positionX - radius, positionY - radius, radius * 2, radius * 2));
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
  if (_particles.empty()) return;

  const auto particleWidth = _config.width * 0.2;
  for (const auto& particle : _particles) {
    const auto age = static_cast<float>(now - particle.time);
    const auto life = std::clamp(1.0 - age * _inverseDuration, 0.0, 1.0);
    const auto radius = static_cast<float>(std::max(1.0, particleWidth * life));
    const auto positionX = particle.positionX + particle.velocityX * age;
    const auto positionY = particle.positionY + particle.velocityY * age + 24.0f * age * age;
    const auto margin = radius + 1.0f;
    if (includeBounds(contentRect, surface, positionX - margin, positionY - margin, positionX + margin, positionY + margin)) {
      requireGraphics(_brush.SetColor(color(life * life)));
      requireGraphics(graphics.FillEllipse(&_brush, positionX - radius, positionY - radius, radius * 2, radius * 2));
    }
  }
}

Gdiplus::Color MouseTraceDrawer::color(double strength) const {
  const auto alpha = static_cast<BYTE>(std::clamp(strength, 0.0, 1.0) * 255.0 * _config.opacity / 100.0);
  return Gdiplus::Color((static_cast<Gdiplus::ARGB>(alpha) << 24) | _rgb);
}

float MouseTraceDrawer::randomUnit() {
  _randomState ^= _randomState << 13;
  _randomState ^= _randomState >> 17;
  _randomState ^= _randomState << 5;
  return static_cast<float>(_randomState & 0xffffu) / 65535.0f;
}

}