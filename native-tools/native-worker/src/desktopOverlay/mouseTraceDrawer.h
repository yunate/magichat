#pragma once

#include "iDrawer.h"
#include <cstdint>
#include <deque>

namespace Gdiplus {
class Graphics;
}

namespace magichat::nativeWorker::desktopOverlay {

class MouseTraceDrawer final : public IDrawer {
public:
  explicit MouseTraceDrawer(const Config& config);
  void apply(const Config& config) override;
  void onMouseEvent(const MouseEvent& event) override;
  void onKeyboardEvent(const KeyboardEvent& input) override;
  void onDisplayBoundsChange(const RECT& bounds) override;
  bool isEmpty() const override;
  RECT draw(Surface& surface) override;

private:
  struct Point {
    float positionX;
    float positionY;
    double time;
    bool startsStroke;
  };

  struct Particle {
    float positionX;
    float positionY;
    float velocityX;
    float velocityY;
    double time;
  };

  void drawPoints(Gdiplus::Graphics& graphics, Surface& surface, double now, double duration, RECT& contentRect);
  void drawParticles(Gdiplus::Graphics& graphics, Surface& surface, double now, double duration, RECT& contentRect);
  float randomUnit();

  std::deque<Point> _points;
  std::deque<Particle> _particles;
  std::uint32_t _randomState = 0x6d2b79f5u;
  bool _hasActiveStroke = false;
  MouseTrailConfig _config{};
  PhysicalKey _key{};
  bool _isHeld = false;
};

}