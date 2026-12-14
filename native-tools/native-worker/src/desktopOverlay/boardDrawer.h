#pragma once

#include "iDrawer.h"
#include "boardWakeKey.h"
#include <vector>
#include <array>

namespace magichat::nativeWorker {
class DesktopOverlayService;
}

namespace magichat::nativeWorker::desktopOverlay {

class Render;

class BoardDrawer final : public IDrawer {
public:
  BoardDrawer(const Config& config, Render& renderer, DesktopOverlayService& overlay);
  void apply(const Config& config) override;
  bool onMouseEvent(const MouseEvent& event) override;
  void onKeyboardEvent(const KeyboardEvent& event) override;
  void onDisplayBoundsChange(const RECT& bounds) override;
  bool isDirty() const override;
  RECT draw(Surface& surface) override;
  void clear() override;

private:
  struct Segment {
    POINT start;
    POINT end;
    std::uint32_t color;
    std::uint32_t width;
    std::uint32_t opacity;
  };

  enum class ButtonOwner { NONE, APPLICATION, BOARD };

  void setActive(bool isActive);
  bool shouldConsumeMouseEvent(const MouseEvent& event);
  bool hasApplicationButtonsDown() const;
  void updateWindowConfig();
  void appendSegment(POINT start, POINT end);
  void drawSegment(const Segment& segment);

  Render& _renderer;
  DesktopOverlayService& _overlay;
  BoardWakeKey _wakeKey;
  BoardConfig _config{};
  std::unique_ptr<Surface> _ink;
  std::vector<Segment> _pending;
  POINT _previous{};
  RECT _contentRect{};
  unsigned int _pressedButtons = 0;
  bool _needsPresent = false;
  bool _shouldClearInk = false;
  bool _isActive = false;
  bool _isConfigured = false;
  std::array<ButtonOwner, 6> _buttonOwners{};
};

}