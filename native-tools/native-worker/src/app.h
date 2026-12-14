#pragma once

#include <exception>
#include <string>
#include <vector>

namespace magichat::native {
class PipeSocket;
}

namespace magichat::nativeWorker {

class App final {
public:
  int run(const std::vector<std::wstring>& arguments);

private:
  void _pipeThreadMain(const native::PipeSocket& socket);

  std::exception_ptr _pipeError;
};

}