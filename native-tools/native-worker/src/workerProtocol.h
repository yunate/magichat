#pragma once

#include <ddbase/dddef.h>
#include <cstring>
#include <stdexcept>
#include <string>

namespace magichat::nativeWorker {

enum class MessageId : dd::u32 {
  INIT = 1,
  SHUTDOWN = 2,
  MOUSE_TRAIL_UPDATE_CONFIG = 3,
  DESKTOP_BOARD_UPDATE_CONFIG = 4,
  DESKTOP_BOARD_FINISH_CURRENT_OPERATION = 5,
  DESKTOP_BOARD_LIST_FONTS = 6,
  DESKTOP_BOARD_UNDO = 7,
  DESKTOP_BOARD_REDO = 8,
  DESKTOP_BOARD_GET_NEXT_NUMBER = 9,
  DESKTOP_BOARD_SET_NEXT_NUMBER = 10,
};

enum class HostMessageId : dd::u32 {
  HELLO = 0x80000001,
  DESKTOP_BOARD_NEXT_NUMBER = 0x80000002,
};

inline dd::u32 readMessageId(const std::string& packet) {
  dd::u32 id = 0;
  if (packet.size() < sizeof(id)) throw std::runtime_error("Invalid worker packet length.");
  std::memcpy(&id, packet.data(), sizeof(id));
  return id;
}

inline std::string encodeUInt32(dd::u32 value) {
  return std::string(reinterpret_cast<const char*>(&value), sizeof(value));
}

}