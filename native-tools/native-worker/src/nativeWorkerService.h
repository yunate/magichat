#pragma once

#include "workerProtocol.h"
#include "desktopOverlay/desktopOverlayService.h"
#include <string>

namespace magichat::nativeWorker {

class WorkerConnection;

class NativeWorkerService {
public:
  explicit NativeWorkerService(std::string token);
  DesktopOverlayService& getDesktopOverlayService();
  Bytes onMessage(MessageId id, const Bytes& message, const WorkerConnection& connection);
  bool shouldExit() const;

private:
  Bytes handleInit(const Bytes& message, const WorkerConnection& connection);
  Bytes handleShutdown(const Bytes& message);
  void sendHello(const WorkerConnection& connection) const;

  std::string _token;
  DesktopOverlayService _desktopOverlayService;
  bool _isInitialized = false;
  bool _shouldExit = false;
};

}