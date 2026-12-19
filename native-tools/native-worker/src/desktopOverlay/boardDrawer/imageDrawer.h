#pragma once

#include "../graphics/iDrawer.h"
#include <utility>

namespace magichat::nativeWorker::desktopOverlay {

class ImageDrawer final : public IDrawer {
public:
  ImageDrawer(POINT position, std::unique_ptr<Surface> image)
    : _position(position), _image(std::move(image)) {}

  void onDisplayBoundsChange(const RECT&) override {}
  bool isDirty() const override { return false; }
  RECT draw(Surface& surface) override { return _image ? surface.drawAt(*_image, _position) : RECT{}; }
  void clear() override { _image.reset(); }

private:
  POINT _position;
  std::unique_ptr<Surface> _image;
};

}