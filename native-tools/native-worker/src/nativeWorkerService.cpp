#include "nativeWorkerService.h"
#include "pipeSocket.h"

#include <windows.h>
#include <stdexcept>
#include <string>
#include <utility>

namespace magichat::nativeWorker {

NativeWorkerService::NativeWorkerService(std::string token) : _token(std::move(token)) {}

DesktopOverlayService& NativeWorkerService::getDesktopOverlayService() {
  return _desktopOverlayService;
}

std::string NativeWorkerService::onPipeMessage(MessageId id, const std::string& message, const native::PipeSocket& socket) {
  switch (id) {
    case MessageId::INIT:
      return _handleInit(message, socket);
    case MessageId::SHUTDOWN:
      return _handleShutdown(message);
    default:
      break;
  }

  if (!_isInitialized) {
    throw std::runtime_error("Worker is not initialized.");
  }

  auto result = getDesktopOverlayService().onPipeMessage(id, message);
  if (result) {
    return std::move(*result);
  }

  throw std::runtime_error("Unknown native worker message ID.");
}

std::string NativeWorkerService::_handleInit(const std::string& message, const native::PipeSocket& socket) {
  if (_isInitialized || !message.empty()) {
    throw std::runtime_error("Worker initialization rejected.");
  }
  _sendHello(socket);
  auto result = encodeUInt32(GetCurrentProcessId()) + _token;
  _isInitialized = true;
  return result;
}

std::string NativeWorkerService::_handleShutdown(const std::string& message) {
  if (!_isInitialized) throw std::runtime_error("Worker is not initialized.");
  if (!message.empty()) throw std::runtime_error("Shutdown message must be empty.");
  _shouldExit = true;
  return {};
}

bool NativeWorkerService::shouldExit() const {
  return _shouldExit;
}

void NativeWorkerService::_sendHello(const native::PipeSocket& socket) const {
  const auto id = static_cast<dd::u32>(HostMessageId::HELLO);
  socket.send(encodeUInt32(id));
  const auto packet = socket.receive();
  if (packet.size() < 5 || readMessageId(packet) != id || (packet[4] != 0 && packet[4] != 1)) {
    throw std::runtime_error("Invalid host hello response.");
  }
  if (packet[4] == 0) throw std::runtime_error("Host rejected hello request.");
  if (packet.compare(5, std::string::npos, "hello") != 0) throw std::runtime_error("Unexpected host hello result.");
}

}