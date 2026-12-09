#include "nativeWorkerService.h"
#include "workerConnection.h"

#include <windows.h>
#include <stdexcept>
#include <string>
#include <utility>

namespace magichat::nativeWorker {

NativeWorkerService::NativeWorkerService(std::string token) : _token(std::move(token)) {}

DesktopOverlayService& NativeWorkerService::getDesktopOverlayService() {
  return _desktopOverlayService;
}

Bytes NativeWorkerService::onMessage(MessageId id, const Bytes& message, const WorkerConnection& connection) {
  switch (id) {
    case MessageId::INIT:
      return handleInit(message, connection);
    case MessageId::SHUTDOWN:
      return handleShutdown(message);
    default:
      break;
  }

  if (!_isInitialized) {
    throw std::runtime_error("Worker is not initialized.");
  }

  auto result = getDesktopOverlayService().onMessage(id, message);
  if (result) {
    return std::move(*result);
  }

  throw std::runtime_error("Unknown native worker message ID.");
}

Bytes NativeWorkerService::handleInit(const Bytes& message, const WorkerConnection& connection) {
  if (_isInitialized || !message.empty()) {
    throw std::runtime_error("Worker initialization rejected.");
  }
  sendHello(connection);
  Bytes result;
  appendUInt32(result, GetCurrentProcessId());
  result.insert(result.end(), _token.begin(), _token.end());
  _isInitialized = true;
  return result;
}

Bytes NativeWorkerService::handleShutdown(const Bytes& message) {
  if (!_isInitialized) throw std::runtime_error("Worker is not initialized.");
  if (!message.empty()) throw std::runtime_error("Shutdown message must be empty.");
  _shouldExit = true;
  return {};
}

bool NativeWorkerService::shouldExit() const {
  return _shouldExit;
}

void NativeWorkerService::sendHello(const WorkerConnection& connection) const {
  const auto id = static_cast<std::uint32_t>(HostMessageId::HELLO);
  connection.send(id, {});
  const auto packet = connection.receive();
  if (packet.size() < 5 || readUInt32(packet, 0) != id || packet[4] > 1) {
    throw std::runtime_error("Invalid host hello response.");
  }
  if (packet[4] == 0) throw std::runtime_error("Host rejected hello request.");
  const std::string result(packet.begin() + 5, packet.end());
  if (result != "hello") throw std::runtime_error("Unexpected host hello result.");
}

}