#pragma once

#include "boardOperationDrawer.h"
#include "../graphics/render.h"
#include <cstddef>
#include <vector>

namespace magichat::nativeWorker::desktopOverlay {

class TextEditDrawer;

class BoardRender final : public Render {
public:
  BoardRender(const BoardConfig& config, std::function<void(HCURSOR)> onCursorChange);
  void apply(const BoardConfig& config);
  void onMouseEvent(const MouseEvent& event);
  void onKeyboardEvent(const KeyboardEvent& event);
  void finishCurrentOperation();
  void onToolbarPress();
  void setIdleCursor();
  bool acceptsKeyboardInput() const;
  bool isComposing() const;
  bool isDirty() const override;
  bool draw(HWND window) override;
  void clear();
  void undo();
  void redo();
  unsigned nextNumber() const { return _nextNumber; }
  void setNextNumber(unsigned value);

private:
  void onDisplayBoundsChange() override;
  void createOperation(MouseButton button);
  void resetCurrentDrawer();
  void finishOperation();
  void restoreNumber(const IDrawer& drawer, bool redo);
  RECT drawHistory();

  std::unique_ptr<Surface> _historySurface;
  std::function<void(HCURSOR)> _onCursorChange;
  BoardConfig _config{};
  unsigned _nextNumber = 1;
  unsigned _numberGeneration = 0;
  std::vector<std::unique_ptr<IDrawer>> _historyDrawers;
  std::vector<std::unique_ptr<IDrawer>> _redoHistoryDrawers;
  std::unique_ptr<BoardOperationDrawer> _currentDrawer;
  // Borrowed from _currentDrawer only while the current operation edits text.
  TextEditDrawer* _textEditDrawer = nullptr;
  RECT _historyRect{};
  std::size_t _cachedHistoryCount = 0;
  bool _isHistoryDirty = false;
};

}