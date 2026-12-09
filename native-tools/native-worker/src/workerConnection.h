#pragma once

#include "windowsHandle.h"
#include "workerProtocol.h"

namespace magichat::nativeWorker {

class WorkerConnection {
public:
  explicit WorkerConnection(const wchar_t* pipePath);
  Bytes receive() const;
  void send(std::uint32_t id, const Bytes& message) const;
  void respond(std::uint32_t id, bool successful, const Bytes& message) const;
  void flush() const;

private:
  void readExact(std::uint8_t* target, std::size_t size) const;

  magichat::native::UniqueHandle _handle;
};

}