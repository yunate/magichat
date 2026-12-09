#include "nativeWorkerService.h"
#include "workerConnection.h"
#include "windowsResources.h"

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

namespace {

using magichat::nativeWorker::Bytes;
using magichat::nativeWorker::MessageId;
using magichat::nativeWorker::NativeWorkerService;
using magichat::nativeWorker::WorkerConnection;
using magichat::nativeWorker::readUInt32;
using magichat::native::OwnedWindow;
using magichat::native::OwnedWindowClass;

class NativeWorker {
public:
  explicit NativeWorker(std::string token) : _service(std::move(token)) {}

  void start(const WorkerConnection& connection) {
    setDpiAwareness();
    createMessageWindow();
    std::thread pipeThread([this, &connection] { pipeThreadMain(connection); });
    messageLoop();
    pipeThread.join();
    if (_pipeError) std::rethrow_exception(_pipeError);
  }

private:
  static constexpr wchar_t MEGICHAT_WINDOW_CLASS[] = L"MagicHat.NativeWorker.Messages";
  static constexpr UINT WM_TRANS_PM_MESSAGE = WM_APP + 1;
  static constexpr UINT PM_FINISHED = WM_APP + 2;

  struct Request {
    MessageId id;
    const Bytes& message;
    const WorkerConnection& connection;
    Bytes result;
    std::exception_ptr error;
    bool shouldExit = false;
  };

  static void setDpiAwareness() {
    if (SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) == nullptr) {
      throw std::system_error(GetLastError(), std::system_category(), "Set native worker DPI awareness");
    }
  }

  void createMessageWindow() {
    WNDCLASSEXW description{};
    description.cbSize = sizeof(description);
    description.lpfnWndProc = windowProc;
    description.hInstance = GetModuleHandleW(nullptr);
    description.lpszClassName = MEGICHAT_WINDOW_CLASS;
    _megichatWindowClass.reset(RegisterClassExW(&description), description.hInstance);
    if (_megichatWindowClass.get() == 0) {
      throw std::system_error(GetLastError(), std::system_category(), "Register native worker message window class");
    }
    _messageWindow.reset(CreateWindowExW(0, MEGICHAT_WINDOW_CLASS, L"", 0, 0, 0, 0, 0,
      HWND_MESSAGE, nullptr, GetModuleHandleW(nullptr), this));
    if (_messageWindow == nullptr) {
      throw std::system_error(GetLastError(), std::system_category(), "Create native worker message window");
    }
  }

  void messageLoop() {
    MSG message{};
    BOOL result;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
    }
    if (result == -1 || !_hasFinished || message.wParam != 0) {
      std::cerr << "Native worker message loop failed.\n";
      std::_Exit(EXIT_FAILURE);
    }
  }

  void pipeThreadMain(const WorkerConnection& connection) {
    try {
      while (true) {
        const auto packet = connection.receive();
        const auto id = readUInt32(packet, 0);
        const Bytes message(packet.begin() + 4, packet.end());
        Bytes result;
        bool successful = true;
        Request request{static_cast<MessageId>(id), message, connection, {}, nullptr};
        try {
          if (SendMessageW(_messageWindow.get(), WM_TRANS_PM_MESSAGE, 0, reinterpret_cast<LPARAM>(&request)) != 1) {
            throw std::runtime_error("Native worker message window did not handle request.");
          }
          if (request.error) std::rethrow_exception(request.error);
          result = std::move(request.result);
        } catch (const std::exception& error) {
          successful = false;
          const std::string text(error.what());
          result.assign(text.begin(), text.end());
        }
        connection.respond(id, successful, result);
        if (request.shouldExit) {
          connection.flush();
          break;
        }
      }
    } catch (...) {
      _pipeError = std::current_exception();
    }
    if (SendMessageW(_messageWindow.get(), PM_FINISHED, 0, 0) != 1) {
      std::cerr << "Could not report native worker pipe completion.\n";
      std::_Exit(EXIT_FAILURE);
    }
  }

  static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM word, LPARAM data) {
    if (message == WM_NCCREATE) {
      const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(data);
      SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }

    auto* worker = reinterpret_cast<NativeWorker*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_TRANS_PM_MESSAGE && worker != nullptr) {
      auto& request = *reinterpret_cast<Request*>(data);
      try {
        request.result = worker->_service.onMessage(request.id, request.message, request.connection);
        request.shouldExit = worker->_service.shouldExit();
      } catch (...) {
        request.error = std::current_exception();
      }
      return 1;
    }
    if (message == PM_FINISHED && worker != nullptr) {
      worker->_hasFinished = true;
      PostQuitMessage(0);
      return 1;
    }
    return DefWindowProcW(window, message, word, data);
  }

  NativeWorkerService _service;
  OwnedWindowClass _megichatWindowClass;
  OwnedWindow _messageWindow;
  std::exception_ptr _pipeError;
  bool _hasFinished = false;
};

}

int wmain(int argumentCount, wchar_t* arguments[]) {
  try {
    if (argumentCount != 3) throw std::runtime_error("Expected worker pipe path and token.");
    const std::wstring token(arguments[2]);
    if (token.size() != 32 || token.find_first_not_of(L"0123456789abcdef") != std::wstring::npos) {
      throw std::runtime_error("Invalid worker token.");
    }
    std::string asciiToken;
    asciiToken.reserve(token.size());
    for (const auto character : token) asciiToken.push_back(static_cast<char>(character));
    const WorkerConnection connection(arguments[1]);
    NativeWorker(std::move(asciiToken)).start(connection);
    return 0;
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}