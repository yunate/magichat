#include "textEditor.h"
#include "../graphics/gdiPlus.h"
#include <gdiplus.h>
#include <algorithm>

namespace magichat::nativeWorker::desktopOverlay {
using native::requireWindows;

TextEditor::TextEditor(POINT position, SIZE size, const TextConfig& style)
  : _module(LoadLibraryExW(L"msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), FreeLibrary),
    _host(nullptr, DestroyWindow), _edit(nullptr, DestroyWindow), _size(size) {
  requireWindows(_module != nullptr, "Load RichEdit");
  _host.reset(CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW, L"STATIC", L"MagicHat Text",
    WS_POPUP, position.x, position.y, size.cx, size.cy, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr));
  requireWindows(_host != nullptr, "Create text input host");
  requireWindows(SetLayeredWindowAttributes(_host.get(), 0, 0, LWA_ALPHA), "Make text host transparent");
  _edit.reset(CreateWindowExW(WS_EX_TRANSPARENT, MSFTEDIT_CLASS, L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL,
    0, 0, size.cx, size.cy, _host.get(), nullptr, GetModuleHandleW(nullptr), nullptr));
  requireWindows(_edit != nullptr, "Create RichEdit");
  for (const auto window : {_host.get(), _edit.get()}) {
    requireWindows(SetWindowSubclass(window, handleMessage, 1, reinterpret_cast<DWORD_PTR>(this)), "Observe text input");
  }
  requireWindows(SendMessageW(_edit.get(), EM_SETTEXTMODE, TM_PLAINTEXT | TM_MULTILEVELUNDO, 0) == 0, "Set plain text");
  SendMessageW(_edit.get(), EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_REQUESTRESIZE | ENM_SCROLL);
  apply(style);
  ShowWindow(_host.get(), SW_SHOW);
  SetForegroundWindow(_host.get());
  SetFocus(_edit.get());
}

LRESULT CALLBACK TextEditor::handleMessage(HWND window, UINT message, WPARAM word, LPARAM data, UINT_PTR id, DWORD_PTR context) {
  auto& editor = *reinterpret_cast<TextEditor*>(context);
  if (message == WM_COMMAND && (HIWORD(word) == EN_CHANGE || HIWORD(word) == EN_VSCROLL)) {
    editor._changed = true;
  } else if (message == WM_NOTIFY && reinterpret_cast<NMHDR*>(data)->code == EN_REQUESTRESIZE) {
    const auto& bounds = reinterpret_cast<REQRESIZE*>(data)->rc;
    editor._requestedHeight = bounds.bottom - bounds.top;
  } else if (message == WM_IME_STARTCOMPOSITION || message == WM_IME_ENDCOMPOSITION || message == WM_IME_COMPOSITION) {
    editor._composing = message != WM_IME_ENDCOMPOSITION;
    editor._changed = true;
  } else if (message == WM_NCDESTROY) {
    RemoveWindowSubclass(window, handleMessage, id);
  } else if (message == WM_CLOSE) {
    return 0;
  }
  return DefSubclassProc(window, message, word, data);
}

void TextEditor::apply(const TextConfig& style) {
  CHARFORMAT2W format{};
  format.cbSize = sizeof(format);
  format.dwMask = CFM_FACE | CFM_SIZE | CFM_BOLD | CFM_ITALIC | CFM_UNDERLINE | CFM_COLOR;
  format.dwEffects = (style.bold ? CFE_BOLD : 0) | (style.italic ? CFE_ITALIC : 0) | (style.underline ? CFE_UNDERLINE : 0);
  format.yHeight = style.fontSize * 20;
  wcscpy_s(format.szFaceName, style.fontFamily.c_str());
  requireWindows(SendMessageW(_edit.get(), EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&format)) != 0, "Apply text style");
  _lineHeight = MulDiv(style.fontSize, static_cast<int>(GetDpiForWindow(_edit.get())), 72);
  _changed = true;
}

void TextEditor::place(POINT position, SIZE size) {
  requireWindows(SetWindowPos(_host.get(), nullptr, position.x, position.y, size.cx, size.cy, SWP_NOACTIVATE | SWP_NOZORDER), "Position input host");
  if (_size.cx != size.cx || _size.cy != size.cy) {
    _size = size;
    requireWindows(MoveWindow(_edit.get(), 0, 0, size.cx, size.cy, FALSE), "Resize text editor");
    _changed = true;
  }
}

void TextEditor::mouse(UINT message, POINT position) {
  if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) {
    SetForegroundWindow(_host.get());
    SetFocus(_edit.get());
  }
  SendMessageW(_edit.get(), message, message == WM_LBUTTONUP ? 0 : MK_LBUTTON, MAKELPARAM(position.x, position.y));
}

bool TextEditor::hasFocus() const {
  return GetForegroundWindow() == _host.get() && GetFocus() == _edit.get();
}

CHARRANGE TextEditor::selection() const {
  CHARRANGE range{};
  SendMessageW(_edit.get(), EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&range));
  return range;
}

POINT TextEditor::positionOf(LONG index) const {
  POINTL point{};
  SendMessageW(_edit.get(), EM_POSFROMCHAR, reinterpret_cast<WPARAM>(&point), index);
  return {point.x, point.y};
}

bool TextEditor::caretVisible() const {
  const auto period = GetCaretBlinkTime();
  return hasFocus() && (!period || period == INFINITE || GetTickCount64() / period % 2 == 0);
}

bool TextEditor::isDirty() const {
  const auto range = selection();
  return _changed || range.cpMin != _selection.cpMin || range.cpMax != _selection.cpMax || _caret != caretVisible();
}

LONG TextEditor::contentHeight() {
  SendMessageW(_edit.get(), EM_REQUESTRESIZE, 0, 0);
  return std::max<LONG>(_lineHeight + 6, _requestedHeight);
}

LONG TextEditor::contentWidth() const {
  LONG width = 0;
  const auto lines = SendMessageW(_edit.get(), EM_GETLINECOUNT, 0, 0);
  for (LONG line = 0; line < lines; ++line) {
    const auto start = static_cast<LONG>(SendMessageW(_edit.get(), EM_LINEINDEX, line, 0));
    const auto length = static_cast<LONG>(SendMessageW(_edit.get(), EM_LINELENGTH, start, 0));
    const auto end = positionOf(start + length);
    if (length && end.y != positionOf(start).y) {
      width = _size.cx;
      break;
    }
    width = std::max(width, end.x);
  }
  return width;
}

std::unique_ptr<Surface> TextEditor::render(const TextConfig& style) {
  if (GetWindowTextLengthW(_edit.get()) == 0) {
    _changed = false;
    return nullptr;
  }
  auto image = std::make_unique<Surface>(_size.cx, _size.cy);
  Surface white(_size.cx, _size.cy);
  SendMessageW(_edit.get(), EM_HIDESELECTION, TRUE, 0);
  image->printClient(_edit.get(), 0);
  white.printClient(_edit.get(), 255);
  SendMessageW(_edit.get(), EM_HIDESELECTION, FALSE, 0);
  const auto count = static_cast<size_t>(_size.cx) * _size.cy * 4;
  for (size_t offset = 0; offset < count; offset += 4) {
    auto* pixel = image->pixels() + offset;
    const auto* light = white.pixels() + offset;
    int coverage = 0;
    for (int channel = 0; channel < 3; ++channel) {
      coverage += 255 - light[channel] + pixel[channel];
    }
    const auto alpha = std::clamp((coverage * style.opacity + 150) / 300, 0, 255);
    for (int channel = 0; channel < 3; ++channel) {
      pixel[channel] = static_cast<BYTE>((((style.color >> (8 * channel)) & 255) * alpha + 127) / 255);
    }
    pixel[3] = static_cast<BYTE>(alpha);
  }
  _changed = false;
  return image;
}

void TextEditor::drawSelection(Surface& surface, POINT origin) {
  _selection = selection();
  _caret = caretVisible();
  const bool collapsed = _selection.cpMin == _selection.cpMax;
  if (collapsed && !_caret) {
    return;
  }
  surface.withGraphics([&](Gdiplus::Graphics& graphics) {
    graphics.SetClip(Gdiplus::Rect(origin.x, origin.y, _size.cx, _size.cy));
    Gdiplus::SolidBrush brush(Gdiplus::Color(collapsed ? 0xff1684ff : 0x661684ff));
    const auto last = positionOf(_selection.cpMax);
    LONG index = _selection.cpMin;
    do {
      const auto start = positionOf(index);
      const auto line = SendMessageW(_edit.get(), EM_EXLINEFROMCHAR, 0, index);
      const auto next = static_cast<LONG>(SendMessageW(_edit.get(), EM_LINEINDEX, line + 1, 0));
      const auto right = next > index && next <= _selection.cpMax ? _size.cx : last.x;
      graphics.FillRectangle(&brush, static_cast<int>(origin.x + start.x), static_cast<int>(origin.y + start.y),
        static_cast<int>(std::max(2L, right - start.x)), _lineHeight);
      if (next <= index) {
        break;
      }
      index = next;
    } while (index < _selection.cpMax);
    graphics.ResetClip();
  });
}
}