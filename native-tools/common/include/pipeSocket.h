#pragma once

#include "windowsHandle.h"
#include <ddbase/dddef.h>
#include <mutex>
#include <string>

namespace magichat::native {

class PipeSocket final {
public:
  explicit PipeSocket(const std::wstring& path);
  std::string receive() const;
  void send(const std::string& message) const;
  void flush() const;

private:
  void _readExact(char* target, dd::u32 size) const;

  UniqueHandle _readEvent;
  UniqueHandle _writeEvent;
  UniqueHandle _handle;
  mutable std::mutex _sendMutex;
};

}