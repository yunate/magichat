#include "app.h"
#include "messageWindow.h"
#include "nativeWorkerService.h"
#include "windowsResources.h"
#include <ddbase/ddexec_guard.hpp>
#include <ddwin/ddmsg_loop.h>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

namespace magichat::nativeWorker {
namespace {
constexpr UINT WM_PIPE_REQUEST = WM_APP + 1;
constexpr UINT WM_PIPE_FINISHED = WM_APP + 2;

struct Request {
  MessageId id;
  std::string message;
  std::string result;
  std::exception_ptr error;
  bool shouldExit = false;
};

bool processRequest(const std::string& packet) {
  const auto id = readMessageId(packet);
  Request request{static_cast<MessageId>(id), packet.substr(sizeof(id)), {}, nullptr};
  bool successful = true;
  try {
    auto& window = MessageWindow::get_instance();
    if (window.sendMessage(WM_PIPE_REQUEST, 0, reinterpret_cast<LPARAM>(&request)) != 1) {
      throw std::runtime_error("Native worker message window did not handle request.");
    }
    if (request.error) std::rethrow_exception(request.error);
  } catch (const std::exception& error) {
    successful = false;
    request.result = error.what();
  }
  auto response = encodeUInt32(id);
  response.push_back(successful ? 1 : 0);
  response.append(request.result);
  App::get_instance().getSocket().send(response);
  return !request.shouldExit;
}

}

int App::run(const std::vector<std::wstring>& arguments) {
  try {
    if (arguments.size() != 3) throw std::runtime_error("Expected worker pipe path and token.");
    const auto& token = arguments[2];
    if (token.size() != 32 || token.find_first_not_of(L"0123456789abcdef") != std::wstring::npos) {
      throw std::runtime_error("Invalid worker token.");
    }
    std::string asciiToken;
    asciiToken.reserve(token.size());
    for (const auto character : token) asciiToken.push_back(static_cast<char>(character));
    native::requireWindows(SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) != nullptr,
      "Set native worker DPI awareness");
    _socket.emplace(arguments[1]);
    const dd::ddexec_guard closeSocket([this] { _socket.reset(); });
    NativeWorkerService service(std::move(asciiToken));
    bool hasFinished = false;
    auto& window = MessageWindow::get_instance();
    const dd::ddexec_guard closeWindow([&window] { window.close(); });
    native::requireWindows(window.init_window(), "Create native worker message window");
    window.registerMessageHander(WM_PIPE_REQUEST, [&service](WPARAM, LPARAM data) {
      auto& request = *reinterpret_cast<Request*>(data);
      try {
        request.result = service.onPipeMessage(request.id, request.message);
        request.shouldExit = service.shouldExit();
      } catch (...) {
        request.error = std::current_exception();
      }
      return 1;
    });
    window.registerMessageHander(WM_PIPE_FINISHED, [&hasFinished](WPARAM, LPARAM) {
      hasFinished = true;
      PostQuitMessage(0);
      return 1;
    });

    dd::ddwin_msg_loop loop;
    std::thread pipeThread(&App::_pipeThreadMain, this);
    loop.loop();
    if (!hasFinished) {
      std::cerr << "Native worker message loop stopped before pipe completion.\n";
      std::_Exit(EXIT_FAILURE);
    }
    pipeThread.join();
    if (_pipeError) std::rethrow_exception(_pipeError);
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}

void App::_pipeThreadMain() {
  auto& window = MessageWindow::get_instance();
  try {
    const auto& socket = getSocket();
    while (true) {
      const auto packet = socket.receive();
      if (!processRequest(packet)) {
        break;
      }
    }
    socket.flush();
  } catch (...) {
    _pipeError = std::current_exception();
  }
  if (!window.postMessage(WM_PIPE_FINISHED)) {
    std::cerr << "Could not report native worker pipe completion.\n";
    std::_Exit(EXIT_FAILURE);
  }
}

}