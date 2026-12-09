#pragma once

#include <cstdint>
#include <stdexcept>
#include <vector>

namespace magichat::nativeWorker {

using Bytes = std::vector<std::uint8_t>;
inline constexpr std::uint32_t MAX_PACKET_LENGTH = 4096;

enum class MessageId : std::uint32_t {
  INIT = 1,
  SHUTDOWN = 2,
  MOUSE_TRAIL_UPDATE_CONFIG = 3,
};

enum class HostMessageId : std::uint32_t {
  HELLO = 0x80000001,
};

inline std::uint32_t readUInt32(const Bytes& data, std::size_t offset) {
  if (offset > data.size() || data.size() - offset < 4) {
    throw std::runtime_error("Incomplete worker message.");
  }
  std::uint32_t value = 0;
  for (int shift = 0; shift < 32; shift += 8) {
    value |= static_cast<std::uint32_t>(data[offset++]) << shift;
  }
  return value;
}

inline void appendUInt32(Bytes& data, std::uint32_t value) {
  for (int shift = 0; shift < 32; shift += 8) {
    data.push_back(static_cast<std::uint8_t>(value >> shift));
  }
}

}