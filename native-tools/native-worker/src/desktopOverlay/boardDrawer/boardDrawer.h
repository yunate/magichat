#pragma once

#include "../iDrawer.h"
#include "boardOperationDrawer.h"
#include "boardWakeKey.h"
#include <ddwin/ddkeyboard.h>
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
  bool onKeyboardEvent(const KeyboardEvent& event) override;
  void onDisplayBoundsChange(const RECT& bounds) override;
  bool isDirty() const override;
  RECT draw(Surface& surface) override;
  void clear() override;
  void selectOperation(MouseButton button, BoardOperationType type);
  void undo();
  void redo();

private:
  enum class ButtonOwner { NONE, APPLICATION, BOARD };

  void setActive(bool isActive);
  bool shouldConsumeMouseEvent(const MouseEvent& event);
  bool hasApplicationButtonsDown() const;
  void updateWindowConfig();
  std::unique_ptr<BoardOperationDrawer> createOperation(MouseButton button);
  void finishOperation();
  void drawOperation(BoardOperationDrawer& operation);
  void updateSurfaces(const Surface& surface);

  Render& _renderer;
  DesktopOverlayService& _overlay;
  BoardWakeKey _wakeKey;
  dd::ddkeyboard _keyboard;
  BoardConfig _config{};
  std::unique_ptr<Surface> _historySurface;
  std::unique_ptr<Surface> _currentSurface;
  std::vector<std::unique_ptr<BoardOperationDrawer>> _history;
  std::vector<std::unique_ptr<BoardOperationDrawer>> _redoHistory;
  std::unique_ptr<BoardOperationDrawer> _currentOperation;
  // Borrowed from _currentOperation or _history; reset before either owner releases it.
  BoardOperationDrawer* _previewOperation = nullptr;
  // Borrowed from the system or an operation in _currentOperation/_history until replaced.
  HCURSOR _cursor = LoadCursorW(nullptr, IDC_CROSS);
  std::size_t _cachedHistoryCount = 0;
  RECT _historyBounds{};
  RECT _currentBounds{};
  BoardOperationType _leftOperationType = BoardOperationType::PENCIL;
  BoardOperationType _rightOperationType = BoardOperationType::RECTANGLE;
  bool _needsPresent = false;
  bool _shouldClearSurfaces = false;
  bool _shouldRebuildHistory = false;
  bool _isActive = false;
  bool _isConfigured = false;
  bool _isUndoKeyDown = false;
  bool _isRedoKeyDown = false;
  std::array<ButtonOwner, 6> _buttonOwners{};
};

}