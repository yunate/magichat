#include "workerConnection.h"
#include "windowsError.h"

namespace magichat::nativeWorker {

WorkerConnection::WorkerConnection(const wchar_t* pipePath)
  : _handle(CreateFileW(pipePath, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr)) {
  if (_handle.get() == INVALID_HANDLE_VALUE) {
    magichat::native::throwWindowsError("Could not connect native worker pipe", GetLastError());
  }
}

Bytes WorkerConnection::receive() const {
  Bytes header(4);
  readExact(header.data(), header.size());
  const auto length = readUInt32(header, 0);
  if (length < 4 || length > MAX_PACKET_LENGTH) throw std::runtime_error("Invalid worker packet length.");
  Bytes packet(length);
  readExact(packet.data(), packet.size());
  return packet;
}

void WorkerConnection::send(std::uint32_t id, const Bytes& message) const {
  if (message.size() > MAX_PACKET_LENGTH - 4) throw std::runtime_error("Worker packet is too large.");
  Bytes packet;
  appendUInt32(packet, static_cast<std::uint32_t>(4 + message.size()));
  appendUInt32(packet, id);
  packet.insert(packet.end(), message.begin(), message.end());
  std::size_t offset = 0;
  while (offset < packet.size()) {
    DWORD written = 0;
    if (!WriteFile(_handle.get(), packet.data() + offset,
      static_cast<DWORD>(packet.size() - offset), &written, nullptr)) {
      magichat::native::throwWindowsError("Could not write worker packet", GetLastError());
    }
    if (written == 0) throw std::runtime_error("Worker pipe closed during write.");
    offset += written;
  }
}

void WorkerConnection::respond(std::uint32_t id, bool successful, const Bytes& message) const {
  if (message.size() > MAX_PACKET_LENGTH - 5) throw std::runtime_error("Worker response is too large.");
  Bytes response;
  response.push_back(successful ? 1 : 0);
  response.insert(response.end(), message.begin(), message.end());
  send(id, response);
}

void WorkerConnection::flush() const {
  if (!FlushFileBuffers(_handle.get())) {
    magichat::native::throwWindowsError("Could not flush worker response", GetLastError());
  }
}

void WorkerConnection::readExact(std::uint8_t* target, std::size_t size) const {
  std::size_t offset = 0;
  while (offset < size) {
    DWORD received = 0;
    if (!ReadFile(_handle.get(), target + offset, static_cast<DWORD>(size - offset), &received, nullptr)) {
      magichat::native::throwWindowsError("Could not read worker packet", GetLastError());
    }
    if (received == 0) throw std::runtime_error("Worker pipe closed during read.");
    offset += received;
  }
}

}