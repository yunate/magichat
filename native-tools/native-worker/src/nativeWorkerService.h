#pragma once

#include "workerProtocol.h"
#include "desktopOverlay/desktopOverlayService.h"
#include <string>

namespace magichat::native {
class PipeSocket;
}

namespace magichat::nativeWorker {

class NativeWorkerService {
public:
  explicit NativeWorkerService(std::string token);
  DesktopOverlayService& getDesktopOverlayService();
  std::string onPipeMessage(MessageId id, const std::string& message, const native::PipeSocket& socket);
  bool shouldExit() const;

private:
  std::string _handleInit(const std::string& message, const native::PipeSocket& socket);
  std::string _handleShutdown(const std::string& message);
  void _sendHello(const native::PipeSocket& socket) const;

  std::string _token;
  DesktopOverlayService _desktopOverlayService;
  bool _isInitialized = false;
  bool _shouldExit = false;
};

}