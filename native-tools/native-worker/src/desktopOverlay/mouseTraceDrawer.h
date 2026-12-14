#pragma once

#include "iDrawer.h"
#include <gdiplus.h>
#include <cstdint>
#include <deque>

namespace magichat::nativeWorker::desktopOverlay {

class MouseTraceDrawer final : public IDrawer {
public:
  explicit MouseTraceDrawer(const Config& config);
  void apply(const Config& config) override;
  bool onMouseEvent(const MouseEvent& event) override;
  void onKeyboardEvent(const KeyboardEvent& input) override;
  void onDisplayBoundsChange(const RECT& bounds) override;
  bool isDirty() const override;
  RECT draw(Surface& surface) override;
  void clear() override;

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
  Gdiplus::Color color(double strength) const;
  float randomUnit();

  Gdiplus::Pen _pen{Gdiplus::Color(0, 0, 0, 0)};
  Gdiplus::SolidBrush _brush{Gdiplus::Color(0, 0, 0, 0)};
  std::deque<Point> _points;
  std::deque<Particle> _particles;
  std::uint32_t _randomState = 0x6d2b79f5u;
  bool _hasActiveStroke = false;
  MouseTrailConfig _config{};
  double _duration = 0.0;
  double _inverseDuration = 0.0;
  Gdiplus::ARGB _rgb = 0;
  PhysicalKey _key{};
  bool _isHeld = false;
};

}