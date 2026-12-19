#include "pipeSocket.h"
#include "windowsError.h"
#include <cstring>
#include <stdexcept>

namespace magichat::native {
namespace {
constexpr dd::u32 MAX_PACKET_LENGTH = 4096;

HANDLE createPipeEvent() {
  const auto handle = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!handle) {
    throwWindowsError("Could not create pipe event", GetLastError());
  }
  return handle;
}
}

PipeSocket::PipeSocket(const std::wstring& path)
  : _readEvent(createPipeEvent()), _writeEvent(createPipeEvent()),
    _handle(CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr)) {
  if (_handle.get() == INVALID_HANDLE_VALUE) throwWindowsError("Could not connect pipe", GetLastError());
}

std::string PipeSocket::receive() const {
  dd::u32 length = 0;
  _readExact(reinterpret_cast<char*>(&length), sizeof(length));
  if (length > MAX_PACKET_LENGTH) throw std::runtime_error("Invalid pipe packet length.");
  std::string message(length, '\0');
  _readExact(message.data(), length);
  return message;
}

void PipeSocket::send(const std::string& message) const {
  if (message.size() > MAX_PACKET_LENGTH) throw std::runtime_error("Pipe packet is too large.");
  const auto length = static_cast<dd::u32>(message.size());
  std::string packet(sizeof(length), '\0');
  std::memcpy(packet.data(), &length, sizeof(length));
  packet.append(message);
  const std::lock_guard lock(_sendMutex);
  std::size_t offset = 0;
  while (offset < packet.size()) {
    DWORD written = 0;
    OVERLAPPED operation{};
    operation.hEvent = _writeEvent.get();
    if (!WriteFile(_handle.get(), packet.data() + offset, static_cast<DWORD>(packet.size() - offset), &written, &operation)
      && (GetLastError() != ERROR_IO_PENDING || !GetOverlappedResult(_handle.get(), &operation, &written, TRUE))) {
      throwWindowsError("Could not write pipe packet", GetLastError());
    }
    if (written == 0) throw std::runtime_error("Pipe closed during write.");
    offset += written;
  }
}

void PipeSocket::flush() const {
  if (!FlushFileBuffers(_handle.get())) throwWindowsError("Could not flush pipe response", GetLastError());
}

void PipeSocket::_readExact(char* target, dd::u32 size) const {
  while (size != 0) {
    DWORD received = 0;
    OVERLAPPED operation{};
    operation.hEvent = _readEvent.get();
    if (!ReadFile(_handle.get(), target, size, &received, &operation)
      && (GetLastError() != ERROR_IO_PENDING || !GetOverlappedResult(_handle.get(), &operation, &received, TRUE))) {
      throwWindowsError("Could not read pipe packet", GetLastError());
    }
    if (received == 0) throw std::runtime_error("Pipe closed during read.");
    target += received;
    size -= received;
  }
}

}