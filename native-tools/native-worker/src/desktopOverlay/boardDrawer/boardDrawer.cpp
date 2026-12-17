#include "boardDrawer.h"
#include "penDrawer.h"
#include "rectangleDrawer.h"
#include "../desktopOverlayService.h"
#include "../render.h"

#include <gdiplus.h>
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace magichat::nativeWorker::desktopOverlay {
namespace {

void requireGraphics(Gdiplus::Status status) {
  if (status != Gdiplus::Ok) throw std::runtime_error("Desktop board graphics operation failed.");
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
}

void BoardDrawer::setActive(bool isActive) {
  _isActive = isActive;
  clear();
  _renderer.setExclusiveDrawer(isActive ? this : nullptr);
  _wakeKey.resetSequence();
}

void BoardDrawer::updateWindowConfig() {
  const auto cursor = _isActive ? _cursor : LoadCursorW(nullptr, IDC_ARROW);
  _overlay.setWindowConfig({_isActive ? hasApplicationButtonsDown() : true, cursor});
}

bool BoardDrawer::onKeyboardEvent(const KeyboardEvent& event) {
  const bool isHistoryKey = event.virtualKey == 'Z' || event.virtualKey == 'Y';
  const bool wasHistoryKeyDown = (event.virtualKey == 'Z' && _keyboard.is_key_down('Z')) ||
    (event.virtualKey == 'Y' && _keyboard.is_key_down('Y'));
  bool& isHistoryKeyDown = event.virtualKey == 'Z' ? _isUndoKeyDown : _isRedoKeyDown;
  _keyboard.on_msg(nullptr, event.isDown ? WM_KEYDOWN : WM_KEYUP, event.virtualKey,
    MAKELPARAM(1, (event.scanCode & 0xffu) | (event.isExtended ? KF_EXTENDED : 0u)));
  if (isHistoryKey && isHistoryKeyDown) {
    if (!event.isDown) isHistoryKeyDown = false;
    return true;
  }
  if (_isConfigured && _wakeKey.onKeyboardEvent(event, GetTickCount64())) {
    setActive(!_isActive);
    return false;
  }
  if (_isActive && event.isDown && isHistoryKey && !wasHistoryKeyDown &&
    _keyboard.is_ctrl_down() && !_keyboard.is_shift_down() && !_keyboard.is_alt_down()) {
    isHistoryKeyDown = true;
    if (event.virtualKey == 'Z') undo();
    else redo();
    return true;
  }
  if (_isActive && _currentOperation) {
    const bool isConsumed = _currentOperation->onKeyboardEvent(event);
    finishOperation();
    return isConsumed;
  }
  return false;
}

void BoardDrawer::clear() {
  _previewOperation = nullptr;
  if (_currentOperation) _currentOperation->clear();
  _cursor = LoadCursorW(nullptr, IDC_CROSS);
  updateWindowConfig();
  _currentOperation.reset();
  _history.clear();
  _redoHistory.clear();
  _cachedHistoryCount = 0;
  _historyBounds = {};
  _currentBounds = {};
  _shouldClearSurfaces = true;
  _shouldRebuildHistory = false;
  _needsPresent = true;
}

void BoardDrawer::onDisplayBoundsChange(const RECT&) { setActive(false); }

bool BoardDrawer::isDirty() const {
  return _needsPresent || _shouldClearSurfaces || _shouldRebuildHistory || _cachedHistoryCount != _history.size() ||
    (_currentOperation && _currentOperation->isDirty());
}

void BoardDrawer::selectOperation(MouseButton button, BoardOperationType type) {
  if (type != BoardOperationType::PENCIL && type != BoardOperationType::RECTANGLE) {
    throw std::invalid_argument("Unsupported desktop board operation type.");
  }
  if (button == MouseButton::LEFT) _leftOperationType = type;
  else if (button == MouseButton::RIGHT) _rightOperationType = type;
  else throw std::invalid_argument("Desktop board operation selection requires a left or right button.");
}

std::unique_ptr<BoardOperationDrawer> BoardDrawer::createOperation(MouseButton button) {
  const auto type = button == MouseButton::LEFT ? _leftOperationType : _rightOperationType;
  const auto onCursorChange = [this](HCURSOR cursor) {
    _cursor = cursor;
    updateWindowConfig();
  };
  switch (type) {
    case BoardOperationType::PENCIL: return std::make_unique<PenDrawer>(_config, onCursorChange);
    case BoardOperationType::RECTANGLE: return std::make_unique<RectangleDrawer>(_config, onCursorChange);
  }
  throw std::invalid_argument("Unsupported desktop board operation type.");
}

void BoardDrawer::finishOperation() {
  if (!_currentOperation->isFinished()) return;
  _history.push_back(std::move(_currentOperation));
  _redoHistory.clear();
  _needsPresent = true;
}

void BoardDrawer::undo() {
  if (_currentOperation || _history.empty()) return;
  _previewOperation = nullptr;
  _cursor = LoadCursorW(nullptr, IDC_CROSS);
  updateWindowConfig();
  _redoHistory.push_back(std::move(_history.back()));
  _history.pop_back();
  _shouldRebuildHistory = true;
  _needsPresent = true;
}

void BoardDrawer::redo() {
  if (_currentOperation || _redoHistory.empty()) return;
  _history.push_back(std::move(_redoHistory.back()));
  _redoHistory.pop_back();
  _needsPresent = true;
}

bool BoardDrawer::onMouseEvent(const MouseEvent& event) {
  const bool isConsumed = shouldConsumeMouseEvent(event);
  const bool isButtonEvent = event.type == MouseEventType::BUTTON_DOWN || event.type == MouseEventType::BUTTON_UP;
  if (_isActive && isButtonEvent) updateWindowConfig();
  if (!_isActive || (isButtonEvent && !isConsumed)) return isConsumed;
  if (!_currentOperation) {
    if (event.type != MouseEventType::BUTTON_DOWN ||
      (event.button != MouseButton::LEFT && event.button != MouseButton::RIGHT)) return isConsumed;
    const bool isAllowed = _config.drawButton == DrawButton::BOTH ||
      (_config.drawButton == DrawButton::LEFT && event.button == MouseButton::LEFT) ||
      (_config.drawButton == DrawButton::RIGHT && event.button == MouseButton::RIGHT);
    if (!isAllowed) return isConsumed;
    _currentOperation = createOperation(event.button);
    _needsPresent = true;
    updateWindowConfig();
  }
  _currentOperation->onMouseEvent(event);
  finishOperation();
  return isConsumed;
}

void BoardDrawer::drawOperation(BoardOperationDrawer& operation) {
  if (_previewOperation == &operation && !operation.isDirty()) return;
  _currentSurface->clear();
  _currentBounds = operation.draw(*_currentSurface);
  _previewOperation = &operation;
}

void BoardDrawer::updateSurfaces(const Surface& surface) {
  if (!_historySurface && (!_history.empty() || _currentOperation)) {
    _historySurface = std::make_unique<Surface>(surface.width(), surface.height());
    _currentSurface = std::make_unique<Surface>(surface.width(), surface.height());
  }
  if (_shouldRebuildHistory) {
    if (_historySurface) _historySurface->clear();
    if (_currentSurface) _currentSurface->clear();
    _historyBounds = {};
    _currentBounds = {};
    _previewOperation = nullptr;
    _cachedHistoryCount = 0;
    _shouldRebuildHistory = false;
  }
  while (_cachedHistoryCount < _history.size()) {
    drawOperation(*_history[_cachedHistoryCount]);
    _historySurface->composite(*_currentSurface, _currentBounds);
    RECT combined{};
    UnionRect(&combined, &_historyBounds, &_currentBounds);
    _historyBounds = combined;
    _currentSurface->clear();
    _currentBounds = {};
    _previewOperation = nullptr;
    ++_cachedHistoryCount;
  }
  if (_currentOperation) drawOperation(*_currentOperation);
}

RECT BoardDrawer::draw(Surface& surface) {
  if (_shouldClearSurfaces) {
    _historySurface.reset();
    _currentSurface.reset();
    _shouldClearSurfaces = false;
  }
  if (!_isActive) {
    _needsPresent = false;
    return {};
  }
  surface.withGraphics([](Gdiplus::Graphics& graphics) {
    requireGraphics(graphics.Clear(Gdiplus::Color(1, 0, 0, 0)));
  });
  updateSurfaces(surface);
  if (_historySurface) surface.composite(*_historySurface, _historyBounds);
  if (_currentOperation) surface.composite(*_currentSurface, _currentBounds);
  _needsPresent = false;
  return {0, 0, surface.width(), surface.height()};
}

}