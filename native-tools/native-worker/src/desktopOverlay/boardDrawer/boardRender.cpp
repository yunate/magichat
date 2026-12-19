#include "boardRender.h"
#include "arrowDrawer.h"
#include "numberDrawer.h"
#include "penDrawer.h"
#include "rectangleDrawer.h"
#include "textEditDrawer.h"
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
  if (_textEditDrawer) {
    _textEditDrawer->applyConfig(config.text);
  } else if (!_currentDrawer) {
    setIdleCursor();
  }
}

void BoardRender::setIdleCursor() {
  _onCursorChange(LoadCursorW(nullptr, _config.left == BoardOperationType::TEXT ? IDC_IBEAM : IDC_CROSS));
}

void BoardRender::onToolbarPress() {
  if (!_textEditDrawer || _textEditDrawer->shouldFinishOnToolbarPress()) {
    finishCurrentOperation();
  }
}

bool BoardRender::acceptsKeyboardInput() const {
  return _textEditDrawer && _textEditDrawer->hasFocus();
}

bool BoardRender::isComposing() const {
  return _textEditDrawer && _textEditDrawer->isComposing();
}

void BoardRender::onDisplayBoundsChange() {
  clear();
}

void BoardRender::onKeyboardEvent(const KeyboardEvent& event) {
  if (_currentDrawer) {
    if (event.isDown && event.virtualKey == VK_ESCAPE) {
      restoreNumber(*_currentDrawer, false);
      _currentDrawer->clear();
      resetCurrentDrawer();
      setIdleCursor();
      markDirty(true);
      return;
    }
    if (_textEditDrawer) {
      _textEditDrawer->onKeyboardEvent(event);
    }
  }
}

void BoardRender::clear() {
  if (_currentDrawer) {
    _currentDrawer->clear();
  }
  resetCurrentDrawer();
  setIdleCursor();
  _historyDrawers.clear();
  _redoHistoryDrawers.clear();
  _nextNumber = 1;
  _isHistoryDirty = true;
  markDirty(true);
}

bool BoardRender::isDirty() const {
  return Render::isDirty() || (_currentDrawer && _currentDrawer->isDirty());
}

void BoardRender::createOperation(MouseButton button) {
  if (button != MouseButton::LEFT && button != MouseButton::RIGHT) {
    throw std::invalid_argument("Desktop board operation creation requires a left or right button.");
  }
  const auto operation = button == MouseButton::LEFT ? _config.left : _config.right;
  switch (operation) {
    case BoardOperationType::PENCIL:
      _currentDrawer = std::make_unique<PenDrawer>(_config.pencil, _onCursorChange);
      return;
    case BoardOperationType::RECTANGLE:
      _currentDrawer = std::make_unique<RectangleDrawer>(_config.rectangle, _onCursorChange);
      return;
    case BoardOperationType::ARROW:
      _currentDrawer = std::make_unique<ArrowDrawer>(_config.arrow, _onCursorChange);
      return;
    case BoardOperationType::NUMBER:
      _currentDrawer = std::make_unique<NumberDrawer>(_config.number, _nextNumber, _numberGeneration, _onCursorChange);
      _nextNumber = _nextNumber % 99 + 1;
      return;
    case BoardOperationType::TEXT: {
      auto drawer = std::make_unique<TextEditDrawer>(_config.text, displayBounds(), _onCursorChange);
      _textEditDrawer = drawer.get();
      _currentDrawer = std::move(drawer);
      return;
    }
  }
  throw std::invalid_argument("Invalid desktop board tool.");
}

void BoardRender::resetCurrentDrawer() {
  _textEditDrawer = nullptr;
  _currentDrawer.reset();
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
  std::unique_ptr<IDrawer> result;
  if (_currentDrawer->isCancelled()) {
    resetCurrentDrawer();
  } else if (_textEditDrawer) {
    result = _textEditDrawer->takeResult();
    resetCurrentDrawer();
  } else {
    result = std::move(_currentDrawer);
  }
  if (result) {
    _historyDrawers.push_back(std::move(result));
    _redoHistoryDrawers.clear();
  }
  setIdleCursor();
  markDirty(true);
}

void BoardRender::setNextNumber(unsigned value) {
  if (value < 1 || value > 99) {
    throw std::invalid_argument("Desktop board number must be between 1 and 99.");
  }
  ++_numberGeneration;
  _nextNumber = value;
}

void BoardRender::restoreNumber(const IDrawer& drawer, bool redo) {
  const auto* marker = dynamic_cast<const NumberDrawer*>(&drawer);
  if (marker && marker->generation() == _numberGeneration) {
    _nextNumber = redo ? marker->number() % 99 + 1 : marker->number();
  }
}

void BoardRender::undo() {
  finishCurrentOperation();
  if (_currentDrawer || _historyDrawers.empty()) {
    return;
  }
  setIdleCursor();
  restoreNumber(*_historyDrawers.back(), false);
  _redoHistoryDrawers.push_back(std::move(_historyDrawers.back()));
  _historyDrawers.pop_back();
  _isHistoryDirty = true;
  markDirty(true);
}

void BoardRender::redo() {
  if (_currentDrawer || _redoHistoryDrawers.empty()) {
    return;
  }
  restoreNumber(*_redoHistoryDrawers.back(), true);
  _historyDrawers.push_back(std::move(_redoHistoryDrawers.back()));
  _redoHistoryDrawers.pop_back();
  markDirty(true);
}

void BoardRender::onMouseEvent(const MouseEvent& event) {
  if (_currentDrawer) {
    const bool consumed = _currentDrawer->onMouseEvent(event);
    finishOperation();
    if (consumed || _currentDrawer) {
      return;
    }
  }
  if (event.type != MouseEventType::BUTTON_DOWN ||
      (event.button != MouseButton::LEFT && event.button != MouseButton::RIGHT)) {
    return;
  }
  createOperation(event.button);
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