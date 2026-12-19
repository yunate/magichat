#include "desktopOverlayService.h"
#include "graphics/llHookInputCapture.h"
#include <set>

namespace magichat::nativeWorker {
namespace {
int CALLBACK collectFont(const LOGFONTW* font, const TEXTMETRICW*, DWORD, LPARAM context) {
  if (font->lfFaceName[0] != L'@' && font->lfFaceName[0] != L'\0') {
    reinterpret_cast<std::set<std::wstring>*>(context)->emplace(font->lfFaceName);
  }
  return 1;
}

std::string listFonts() {
  native::OwnedDc dc(CreateCompatibleDC(nullptr));
  native::requireWindows(dc != nullptr, "Create font enumeration context");
  LOGFONTW filter{};
  filter.lfCharSet = DEFAULT_CHARSET;
  std::set<std::wstring> fonts;
  EnumFontFamiliesExW(dc.get(), &filter, collectFont, reinterpret_cast<LPARAM>(&fonts), 0);
  if (fonts.empty()) {
    throw std::runtime_error("No desktop board fonts available.");
  }
  std::string result;
  for (const auto& font : fonts) {
    result.append(reinterpret_cast<const char*>(font.c_str()), (font.size() + 1) * sizeof(wchar_t));
  }
  return result;
}
}

DesktopOverlayService::DesktopOverlayService()
  : _board([this](bool isActive) { _onBoardActive(isActive); }) {
  _trace.setActive(true);
}
DesktopOverlayService::~DesktopOverlayService() = default;

std::optional<std::string> DesktopOverlayService::onPipeMessage(MessageId id, const std::string& message) {
  if (id == MessageId::DESKTOP_BOARD_GET_NEXT_NUMBER) {
    if (!message.empty()) {
      throw std::runtime_error("Expected empty desktop board number request.");
    }
    return std::string(1, static_cast<char>(_board.nextNumber()));
  }
  if (id == MessageId::DESKTOP_BOARD_SET_NEXT_NUMBER) {
    if (message.size() != 1) {
      throw std::runtime_error("Expected a single desktop board number.");
    }
    _board.setNextNumber(static_cast<unsigned char>(message.front()));
    return std::string{};
  }
  if (id == MessageId::DESKTOP_BOARD_LIST_FONTS) {
    if (message.size() != sizeof(dd::u32)) {
      throw std::runtime_error("Expected font list offset.");
    }
    dd::u32 offset = 0;
    std::memcpy(&offset, message.data(), sizeof(offset));
    static const auto fonts = listFonts();
    if (offset >= fonts.size() || offset % sizeof(wchar_t) != 0) {
      throw std::runtime_error("Invalid font list offset.");
    }
    constexpr size_t payloadSize = 4096 - sizeof(dd::u32) - 2;
    const auto chunk = fonts.substr(offset, payloadSize);
    return std::string(1, offset + chunk.size() < fonts.size() ? '\1' : '\0') + chunk;
  }
  if (id == MessageId::DESKTOP_BOARD_FINISH_CURRENT_OPERATION) {
    _board.finishCurrentOperation();
    return std::string{};
  }
  if (id == MessageId::DESKTOP_BOARD_UNDO) {
    _board.undo();
    return std::string{};
  }
  if (id == MessageId::DESKTOP_BOARD_REDO) {
    _board.redo();
    return std::string{};
  }
  if (id != MessageId::MOUSE_TRAIL_UPDATE_CONFIG && id != MessageId::DESKTOP_BOARD_UPDATE_CONFIG) {
    return std::nullopt;
  }

  if (id == MessageId::MOUSE_TRAIL_UPDATE_CONFIG) {
    _trace.applyConfig(MouseTrailConfig::parseConfig(message));
  } else if (id == MessageId::DESKTOP_BOARD_UPDATE_CONFIG) {
    _board.applyConfig(BoardConfig::parseConfig(message).value_or(BoardConfig{}));
  }

  if (!_input) {
    _input = std::make_unique<desktopOverlay::LLHookInputCapture>(
      [this](const desktopOverlay::MouseEvent& event) { return _onMouseEvent(event); },
      [this](const desktopOverlay::KeyboardEvent& event) { return _onKeyboardEvent(event); });
  }
  return std::string{};
}

void DesktopOverlayService::_onBoardActive(bool isActive) {
  _board.setActive(isActive);
  _trace.setActive(!isActive);
}

bool DesktopOverlayService::_onMouseEvent(const desktopOverlay::MouseEvent& event) {
  _trace.onMouseEvent(event);
  return _board.onMouseEvent(event);
}

bool DesktopOverlayService::_onKeyboardEvent(const desktopOverlay::KeyboardEvent& event) {
  _trace.onKeyboardEvent(event);
  return _board.onKeyboardEvent(event);
}
}