#pragma once

#include "pipeSocket.h"
#include <ddbase/ddsingleton.hpp>
#include <exception>
#include <optional>
#include <string>
#include <vector>

namespace magichat::nativeWorker {

class App {
public:
  static App& get_instance() { return dd::ddsingleton<App>::get_instance(); }
  App(const App&) = delete;
  App& operator=(const App&) = delete;

  int run(const std::vector<std::wstring>& arguments);
  bool hasSocket() const { return _socket.has_value(); }
  const native::PipeSocket& getSocket() const { return _socket.value(); }

private:
  friend class dd::ddsingleton_wrapper<App>;
  App() = default;
  void _pipeThreadMain();

  std::optional<native::PipeSocket> _socket;
  std::exception_ptr _pipeError;
};

}