#pragma once

#include "../iDrawer.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace magichat::nativeWorker::desktopOverlay {

enum class BoardOperationType { PENCIL, RECTANGLE };

class BoardOperationDrawer : public IDrawer {
public:
  BoardOperationDrawer(const BoardConfig& config, std::function<void(HCURSOR)> onCursorChange)
    : _config(config), _onCursorChange(std::move(onCursorChange)) {}
  virtual BoardOperationType getType() const = 0;
  virtual bool isFinished() const { return _isFinished; }
  bool isDirty() const override { return _isDirty; }
  void apply(const Config&) override {}
  bool onKeyboardEvent(const KeyboardEvent&) override { return false; }
  void onDisplayBoundsChange(const RECT&) override {}

protected:
  virtual void onBegin() {
    _isFinished = false;
    setCursor(nullptr);
  }

  virtual void onFinish() {
    _isFinished = true;
    setCursor(LoadCursorW(nullptr, IDC_CROSS));
  }

  void setCursor(HCURSOR cursor) { _onCursorChange(cursor); }

  RECT getBounds(POINT minimum, POINT maximum, const Surface& surface) const {
    const float margin = static_cast<float>(_config.width) * 0.5f + 2.0f;
    return {
      static_cast<LONG>(std::floor(std::clamp(static_cast<float>(minimum.x) - margin, 0.0f, static_cast<float>(surface.width())))),
      static_cast<LONG>(std::floor(std::clamp(static_cast<float>(minimum.y) - margin, 0.0f, static_cast<float>(surface.height())))),
      static_cast<LONG>(std::ceil(std::clamp(static_cast<float>(maximum.x) + margin, 0.0f, static_cast<float>(surface.width())))),
      static_cast<LONG>(std::ceil(std::clamp(static_cast<float>(maximum.y) + margin, 0.0f, static_cast<float>(surface.height())))),
    };
  }

  const BoardConfig _config;
  bool _isDirty = false;
  bool _isFinished = false;

private:
  std::function<void(HCURSOR)> _onCursorChange;
};

}