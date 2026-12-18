#pragma once

#include "boardOperationDrawer.h"
#include "../graphics/render.h"
#include <cstddef>
#include <vector>

namespace magichat::nativeWorker::desktopOverlay {

class BoardRender final : public Render {
public:
  BoardRender(const BoardConfig& config, std::function<void(HCURSOR)> onCursorChange);
  void apply(const BoardConfig& config);
  void onMouseEvent(const MouseEvent& event);
  void onKeyboardEvent(const KeyboardEvent& event);
  void finishCurrentOperation();
  bool isDirty() const override;
  bool draw(HWND window) override;
  void clear();
  void undo();
  void redo();

private:
  void onDisplayBoundsChange() override;
  std::unique_ptr<BoardOperationDrawer> createOperation(MouseButton button);
  void finishOperation();
  RECT drawHistory();

  std::unique_ptr<Surface> _historySurface;
  std::function<void(HCURSOR)> _onCursorChange;
  BoardConfig _config{};
  std::vector<std::unique_ptr<BoardOperationDrawer>> _historyDrawers;
  std::vector<std::unique_ptr<BoardOperationDrawer>> _redoHistoryDrawers;
  std::unique_ptr<BoardOperationDrawer> _currentDrawer;
  RECT _historyRect{};
  std::size_t _cachedHistoryCount = 0;
  bool _isHistoryDirty = false;
};

}