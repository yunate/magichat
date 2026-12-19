#include "boardRender.h"
#include "penDrawer.h"
#include "rectangleDrawer.h"
#include "../graphics/gdiPlus.h"

#include <stdexcept>
#include <utility>

namespace magichat::nativeWorker::desktopOverlay {

BoardRender::BoardRender(const BoardConfig& config, std::function<void(HCURSOR)> onCursorChange)
  : Render("Desktop board graphics operation failed."), _onCursorChange(std::move(onCursorChange)) {
  apply(config);
  updateDisplayBounds();
}

void BoardRender::apply(const BoardConfig& config) {
  _config = config;
}

void BoardRender::onDisplayBoundsChange() {
  clear();
}

void BoardRender::onKeyboardEvent(const KeyboardEvent& event) {
  if (_currentDrawer) {
    if (event.isDown && event.virtualKey == VK_ESCAPE) {
      _currentDrawer->clear();
      _currentDrawer.reset();
      markDirty(true);
      return;
    }
    _currentDrawer->onKeyboardEvent(event);
    finishOperation();
  }
}

void BoardRender::clear() {
  if (_currentDrawer) {
    _currentDrawer->clear();
  }
  _onCursorChange(LoadCursorW(nullptr, IDC_CROSS));
  _currentDrawer.reset();
  _historyDrawers.clear();
  _redoHistoryDrawers.clear();
  _isHistoryDirty = true;
  markDirty(true);
}

bool BoardRender::isDirty() const {
  return Render::isDirty() || (_currentDrawer && _currentDrawer->isDirty());
}

std::unique_ptr<BoardOperationDrawer> BoardRender::createOperation(MouseButton button) {
  if (button != MouseButton::LEFT && button != MouseButton::RIGHT) {
    throw std::invalid_argument("Desktop board operation creation requires a left or right button.");
  }
  const auto operation = button == MouseButton::LEFT ? _config.left : _config.right;
  switch (operation) {
    case BoardOperationType::PENCIL: return std::make_unique<PenDrawer>(_config.pencil, _onCursorChange);
    case BoardOperationType::RECTANGLE: return std::make_unique<RectangleDrawer>(_config.rectangle, _onCursorChange);
  }
  throw std::invalid_argument("Invalid desktop board tool.");
}

void BoardRender::finishCurrentOperation() {
  if (_currentDrawer) {
    _currentDrawer->onFinish();
    finishOperation();
  }
}

void BoardRender::finishOperation() {
  if (!_currentDrawer->isFinished()) {
    return;
  }
  _historyDrawers.push_back(std::move(_currentDrawer));
  _redoHistoryDrawers.clear();
  markDirty(true);
}

void BoardRender::undo() {
  finishCurrentOperation();
  if (_currentDrawer || _historyDrawers.empty()) {
    return;
  }
  _onCursorChange(LoadCursorW(nullptr, IDC_CROSS));
  _redoHistoryDrawers.push_back(std::move(_historyDrawers.back()));
  _historyDrawers.pop_back();
  _isHistoryDirty = true;
  markDirty(true);
}

void BoardRender::redo() {
  if (_currentDrawer || _redoHistoryDrawers.empty()) {
    return;
  }
  _historyDrawers.push_back(std::move(_redoHistoryDrawers.back()));
  _redoHistoryDrawers.pop_back();
  markDirty(true);
}

void BoardRender::onMouseEvent(const MouseEvent& event) {
  if (!_currentDrawer) {
    if (event.type != MouseEventType::BUTTON_DOWN ||
      (event.button != MouseButton::LEFT && event.button != MouseButton::RIGHT)) {
      return;
    }
    _currentDrawer = createOperation(event.button);
  }
  _currentDrawer->onMouseEvent(event);
  finishOperation();
}

RECT BoardRender::drawHistory() {
  if (_historyDrawers.empty()) {
    _historySurface.reset();
    _cachedHistoryCount = 0;
    _historyRect = {};
    _isHistoryDirty = false;
    return {};
  }
  const int width = surface().width();
  const int height = surface().height();
  if (!_historySurface || _historySurface->width() != width || _historySurface->height() != height) {
    _historySurface = std::make_unique<Surface>(width, height);
    _cachedHistoryCount = 0;
    _historyRect = {};
  }
  if (_isHistoryDirty) {
    _historySurface->clear();
    _cachedHistoryCount = 0;
    _historyRect = {};
    _isHistoryDirty = false;
  }
  if (_cachedHistoryCount < _historyDrawers.size()) {
    Surface operationSurface(width, height);
    while (_cachedHistoryCount < _historyDrawers.size()) {
      operationSurface.clear();
      const auto bounds = _historyDrawers[_cachedHistoryCount]->draw(operationSurface);
      _historySurface->composite(operationSurface, bounds);
      UnionRect(&_historyRect, &_historyRect, &bounds);
      ++_cachedHistoryCount;
    }
  }
  surface().composite(*_historySurface, _historyRect);
  return _historyRect;
}

bool BoardRender::draw(HWND window) {
  if (!isDirty()) {
    return false;
  }
  ensureSurface();
  surface().withGraphics([](Gdiplus::Graphics& graphics) {
    requireGraphics(graphics.Clear(Gdiplus::Color(1, 0, 0, 0)), "Desktop board graphics operation failed.");
  });
  auto contentRect = drawHistory();
  if (_currentDrawer) {
    const auto bounds = _currentDrawer->draw(surface());
    UnionRect(&contentRect, &contentRect, &bounds);
  }
  present(window, contentRect);
  markDirty(false);
  return true;
}

}