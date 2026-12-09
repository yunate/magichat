#include "input.h"

#include <array>
#include <charconv>

namespace magichat::nativeWorker::desktopOverlay {

PhysicalKey physicalKey(std::string_view code) {
  UINT scan = 0;
  UINT specialVirtualKey = 0;
  if (code.size() == 4 && code.starts_with("Key") && code[3] >= 'A' && code[3] <= 'Z') {
    constexpr std::array<UINT, 26> SCANS{
      0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
      0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c,
    };
    scan = SCANS[static_cast<std::size_t>(code[3] - 'A')];
  } else if (code.size() == 6 && code.starts_with("Digit") && code[5] >= '0' && code[5] <= '9') {
    scan = code[5] == '0' ? 0x0bu : static_cast<UINT>(code[5] - '1') + 2;
  } else if (code.starts_with("F") && code.size() >= 2 && code.size() <= 3) {
    unsigned int number = 0;
    const auto parsed = std::from_chars(code.data() + 1, code.data() + code.size(), number);
    if (parsed.ec == std::errc{} && parsed.ptr == code.data() + code.size() && number >= 1 && number <= 24) {
      specialVirtualKey = VK_F1 + number - 1;
    }
  } else {
    struct Mapping { std::string_view code; UINT scan; };
    constexpr Mapping MAPPINGS[]{
      {"Escape", 0x01}, {"Minus", 0x0c}, {"Equal", 0x0d}, {"Backspace", 0x0e}, {"Tab", 0x0f},
      {"BracketLeft", 0x1a}, {"BracketRight", 0x1b}, {"Enter", 0x1c}, {"ControlLeft", 0x1d},
      {"Semicolon", 0x27}, {"Quote", 0x28}, {"Backquote", 0x29}, {"ShiftLeft", 0x2a},
      {"Backslash", 0x2b}, {"Comma", 0x33}, {"Period", 0x34}, {"Slash", 0x35}, {"ShiftRight", 0x36},
      {"NumpadMultiply", 0x37}, {"AltLeft", 0x38}, {"Space", 0x39}, {"CapsLock", 0x3a},
      {"ScrollLock", 0x46}, {"Numpad7", 0x47}, {"Numpad8", 0x48}, {"Numpad9", 0x49},
      {"NumpadSubtract", 0x4a}, {"Numpad4", 0x4b}, {"Numpad5", 0x4c}, {"Numpad6", 0x4d},
      {"NumpadAdd", 0x4e}, {"Numpad1", 0x4f}, {"Numpad2", 0x50}, {"Numpad3", 0x51},
      {"Numpad0", 0x52}, {"NumpadDecimal", 0x53}, {"IntlBackslash", 0x56},
      {"IntlRo", 0x73}, {"IntlYen", 0x7d}, {"Convert", 0x79}, {"NonConvert", 0x7b},
      {"KanaMode", 0x70}, {"NumpadEnter", 0xe01c}, {"ControlRight", 0xe01d},
      {"NumpadDivide", 0xe035}, {"PrintScreen", 0xe037}, {"AltRight", 0xe038},
      {"Home", 0xe047}, {"ArrowUp", 0xe048}, {"PageUp", 0xe049}, {"ArrowLeft", 0xe04b},
      {"ArrowRight", 0xe04d}, {"End", 0xe04f}, {"ArrowDown", 0xe050}, {"PageDown", 0xe051},
      {"Insert", 0xe052}, {"Delete", 0xe053}, {"MetaLeft", 0xe05b}, {"MetaRight", 0xe05c},
      {"ContextMenu", 0xe05d}, {"AudioVolumeMute", 0xe020}, {"AudioVolumeDown", 0xe02e},
      {"AudioVolumeUp", 0xe030}, {"MediaTrackNext", 0xe019}, {"MediaTrackPrevious", 0xe010},
      {"MediaStop", 0xe024}, {"MediaPlayPause", 0xe022}, {"BrowserBack", 0xe06a},
      {"BrowserForward", 0xe069}, {"BrowserRefresh", 0xe067}, {"BrowserStop", 0xe068},
      {"BrowserSearch", 0xe065}, {"BrowserFavorites", 0xe066}, {"BrowserHome", 0xe032},
    };
    for (const auto& mapping : MAPPINGS) {
      if (mapping.code == code) { scan = mapping.scan; break; }
    }
    if (code == "Pause") specialVirtualKey = VK_PAUSE;
    if (code == "NumLock") specialVirtualKey = VK_NUMLOCK;
  }
  if (specialVirtualKey != 0) return {0, false, specialVirtualKey};
  if (scan == 0) throw std::runtime_error("Unsupported mouse trail physical trigger key.");
  const auto virtualKey = MapVirtualKeyExW(scan, MAPVK_VSC_TO_VK_EX, GetKeyboardLayout(0));
  return {scan & 0xffu, (scan & 0xff00u) != 0, virtualKey};
}

}