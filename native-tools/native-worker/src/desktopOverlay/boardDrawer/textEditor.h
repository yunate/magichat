#pragma once

#include "boardConfig.h"
#include "../graphics/surface.h"
#include <commctrl.h>
#include <richedit.h>

namespace magichat::nativeWorker::desktopOverlay {

class TextEditor final {
public:
  TextEditor(POINT position, SIZE size, const TextConfig& style);
  void apply(const TextConfig& style);
  void place(POINT position, SIZE size);
  void mouse(UINT message, POINT position);
  bool hasFocus() const;
  bool isComposing() const { return _composing; }
  bool isDirty() const;
  bool needsRender() const { return _changed; }
  std::unique_ptr<Surface> render(const TextConfig& style);
  void drawSelection(Surface& surface, POINT origin);
  LONG contentWidth() const;
  LONG contentHeight();

private:
  static LRESULT CALLBACK handleMessage(HWND window, UINT message, WPARAM word, LPARAM data, UINT_PTR id, DWORD_PTR context);
  CHARRANGE selection() const;
  POINT positionOf(LONG index) const;
  bool caretVisible() const;

  std::unique_ptr<std::remove_pointer_t<HMODULE>, decltype(&FreeLibrary)> _module;
  std::unique_ptr<std::remove_pointer_t<HWND>, decltype(&DestroyWindow)> _host;
  std::unique_ptr<std::remove_pointer_t<HWND>, decltype(&DestroyWindow)> _edit;
  SIZE _size{};
  LONG _requestedHeight = 0;
  CHARRANGE _selection{};
  int _lineHeight = 0;
  bool _composing = false;
  bool _caret = false;
  bool _changed = true;
};

}