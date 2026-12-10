#include "windowsHandle.h"

#include <sddl.h>
#include <userenv.h>

#include <array>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using magichat::native::UniqueHandle;

class WindowsError final : public std::runtime_error {
public:
  WindowsError(const char* operation, DWORD code)
    : std::runtime_error(std::string(operation) + ": " + std::to_string(code)), _code(code) {}
  DWORD code() const { return _code; }
private:
  DWORD _code;
};

void require(BOOL succeeded, const char* operation) {
  if (!succeeded) throw WindowsError(operation, GetLastError());
}

struct LocalDeleter {
  void operator()(void* value) const { if (value != nullptr) LocalFree(value); }
};

struct EnvironmentDeleter {
  void operator()(void* value) const { if (value != nullptr) DestroyEnvironmentBlock(value); }
};

class Service {
public:
  explicit Service(std::wstring name)
    : _name(std::move(name)), _stopped(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {
    require(_stopped.get() != nullptr, "Create service stop event");
  }

  int run() {
    _instance = this;
    std::array<SERVICE_TABLE_ENTRYW, 2> table{{{_name.data(), serviceMain}, {nullptr, nullptr}}};
    require(StartServiceCtrlDispatcherW(table.data()), "StartServiceCtrlDispatcher");
    return 0;
  }

private:
  static void WINAPI serviceMain(DWORD, wchar_t**) {
    _instance->serve();
  }

  static DWORD WINAPI handleControl(DWORD control, DWORD, void*, void*) {
    if (control == SERVICE_CONTROL_STOP || control == SERVICE_CONTROL_SHUTDOWN) {
      SetEvent(_instance->_stopped.get());
      return NO_ERROR;
    }
    return control == SERVICE_CONTROL_INTERROGATE ? NO_ERROR : ERROR_CALL_NOT_IMPLEMENTED;
  }

  void report(DWORD state, DWORD error = ERROR_SUCCESS) const {
    SERVICE_STATUS status{};
    status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    status.dwCurrentState = state;
    status.dwControlsAccepted = state == SERVICE_RUNNING ? SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN : 0;
    status.dwWin32ExitCode = error;
    if (state == SERVICE_START_PENDING || state == SERVICE_STOP_PENDING) {
      status.dwCheckPoint = 1;
      status.dwWaitHint = 5000;
    }
    require(SetServiceStatus(_statusHandle, &status), "SetServiceStatus");
  }

  static void enablePrivilege(HANDLE token, const wchar_t* name) {
    TOKEN_PRIVILEGES privileges{};
    privileges.PrivilegeCount = 1;
    require(LookupPrivilegeValueW(nullptr, name, &privileges.Privileges[0].Luid), "LookupPrivilegeValue");
    privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    SetLastError(ERROR_SUCCESS);
    require(AdjustTokenPrivileges(token, FALSE, &privileges, 0, nullptr, nullptr), "AdjustTokenPrivileges");
    const DWORD error = GetLastError();
    if (error != ERROR_SUCCESS) throw WindowsError("Enable service privilege", error);
  }

  DWORD awaitIo(HANDLE pipe, OVERLAPPED& operation, DWORD timeout = 15000) const {
    const std::array<HANDLE, 2> events{_stopped.get(), operation.hEvent};
    const DWORD wait = WaitForMultipleObjects(static_cast<DWORD>(events.size()), events.data(), FALSE, timeout);
    if (wait != WAIT_OBJECT_0 + 1) {
      const DWORD error = wait == WAIT_OBJECT_0 ? ERROR_OPERATION_ABORTED
        : wait == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
      CancelIoEx(pipe, &operation);
      DWORD transferred = 0;
      GetOverlappedResult(pipe, &operation, &transferred, TRUE);
      throw WindowsError("Wait for pipe I/O", error);
    }
    DWORD transferred = 0;
    require(GetOverlappedResult(pipe, &operation, &transferred, FALSE), "Complete pipe I/O");
    return transferred;
  }

  void transfer(HANDLE pipe, void* buffer, DWORD length, bool isWrite) const {
    auto* bytes = static_cast<unsigned char*>(buffer);
    DWORD offset = 0;
    while (offset < length) {
      const UniqueHandle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
      require(event.get() != nullptr, "Create pipe event");
      OVERLAPPED operation{};
      operation.hEvent = event.get();
      DWORD transferred = 0;
      const BOOL succeeded = isWrite
        ? WriteFile(pipe, bytes + offset, length - offset, &transferred, &operation)
        : ReadFile(pipe, bytes + offset, length - offset, &transferred, &operation);
      if (!succeeded) {
        const DWORD error = GetLastError();
        if (error != ERROR_IO_PENDING) throw WindowsError("Pipe I/O", error);
        transferred = awaitIo(pipe, operation);
      }
      if (transferred == 0) throw WindowsError("Pipe closed", ERROR_BROKEN_PIPE);
      offset += transferred;
    }
  }

  static void launch(HANDLE pipe, std::vector<wchar_t>& command, bool shouldRunAs) {
    ULONG clientId = 0;
    require(GetNamedPipeClientProcessId(pipe, &clientId), "Get pipe client");
    const UniqueHandle client(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, clientId));
    require(client.get() != nullptr, "Open pipe client");
    HANDLE rawToken = nullptr;
    require(OpenProcessToken(client.get(), TOKEN_QUERY | TOKEN_DUPLICATE, &rawToken), "Open client token");
    const UniqueHandle clientToken(rawToken);
    DWORD sessionId = 0;
    DWORD returned = 0;
    require(GetTokenInformation(clientToken.get(), TokenSessionId, &sessionId, sizeof(sessionId), &returned), "Get client session");
    if (sessionId == 0) throw WindowsError("Interactive session required", ERROR_ACCESS_DENIED);
    TOKEN_ELEVATION_TYPE elevationType{};
    require(GetTokenInformation(clientToken.get(), TokenElevationType, &elevationType, sizeof(elevationType), &returned), "Get token elevation type");
    TOKEN_LINKED_TOKEN linked{};
    if ((shouldRunAs && elevationType == TokenElevationTypeLimited)
      || (!shouldRunAs && elevationType == TokenElevationTypeFull)) {
      require(GetTokenInformation(clientToken.get(), TokenLinkedToken, &linked, sizeof(linked), &returned), "Get linked token");
    }
    const UniqueHandle linkedToken(linked.LinkedToken);
    const HANDLE selectedToken = linkedToken.get() != nullptr ? linkedToken.get() : clientToken.get();
    TOKEN_ELEVATION elevation{};
    require(GetTokenInformation(selectedToken, TokenElevation, &elevation, sizeof(elevation), &returned), "Get token elevation");
    if ((elevation.TokenIsElevated != 0) != shouldRunAs) {
      throw WindowsError("Requested elevation unavailable", ERROR_ELEVATION_REQUIRED);
    }
    HANDLE rawPrimary = nullptr;
    require(DuplicateTokenEx(selectedToken, TOKEN_ALL_ACCESS, nullptr, SecurityImpersonation, TokenPrimary, &rawPrimary), "Duplicate user token");
    const UniqueHandle primary(rawPrimary);
    require(SetTokenInformation(primary.get(), TokenSessionId, &sessionId, sizeof(sessionId)), "Set interactive session");
    void* rawEnvironment = nullptr;
    require(CreateEnvironmentBlock(&rawEnvironment, primary.get(), FALSE), "Create user environment");
    const std::unique_ptr<void, EnvironmentDeleter> environment(rawEnvironment);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    wchar_t desktop[] = L"winsta0\\default";
    startup.lpDesktop = desktop;
    PROCESS_INFORMATION process{};
    require(CreateProcessAsUserW(primary.get(), nullptr, command.data(), nullptr, nullptr, FALSE,
      CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW, environment.get(), nullptr, &startup, &process), "Create user process");
    const UniqueHandle child(process.hProcess);
    const UniqueHandle thread(process.hThread);
  }

  void handleRequest(HANDLE pipe) const {
    constexpr DWORD magic = 0x4c53484d;
    std::array<DWORD, 2> response{magic, ERROR_SUCCESS};
    try {
      std::array<DWORD, 3> header{};
      transfer(pipe, header.data(), static_cast<DWORD>(sizeof(header)), false);
      if (header[0] != magic || header[1] > 1 || header[2] < 4 || header[2] > 65534 || header[2] % 2 != 0) {
        throw WindowsError("Invalid launch header", ERROR_INVALID_DATA);
      }
      std::vector<wchar_t> command(header[2] / sizeof(wchar_t));
      transfer(pipe, command.data(), header[2], false);
      if (command.back() != L'\0' || std::wstring(command.data()).size() != command.size() - 1) {
        throw WindowsError("Invalid command line", ERROR_INVALID_DATA);
      }
      if (WaitForSingleObject(_stopped.get(), 0) == WAIT_OBJECT_0) {
        throw WindowsError("Service stopping", ERROR_OPERATION_ABORTED);
      }
      launch(pipe, command, header[1] != 0);
    } catch (const WindowsError& error) {
      response[1] = error.code();
    }
    transfer(pipe, response.data(), static_cast<DWORD>(sizeof(response)), true);
    unsigned char acknowledged = 0;
    transfer(pipe, &acknowledged, 1, false);
    if (acknowledged != 1) throw WindowsError("Invalid acknowledgement", ERROR_INVALID_DATA);
  }

  void listen() const {
    PSECURITY_DESCRIPTOR rawDescriptor = nullptr;
    require(ConvertStringSecurityDescriptorToSecurityDescriptorW(
      L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGW;;;IU)", SDDL_REVISION_1, &rawDescriptor, nullptr), "Create pipe security");
    const std::unique_ptr<void, LocalDeleter> descriptor(rawDescriptor);
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), descriptor.get(), FALSE};
    const std::wstring pipeName = L"\\\\.\\pipe\\" + _name;
    bool hasReportedReady = false;
    while (WaitForSingleObject(_stopped.get(), 0) == WAIT_TIMEOUT) {
      const UniqueHandle pipe(CreateNamedPipeW(pipeName.c_str(),
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
        1, 65536, 65536, 0, &security));
      require(pipe.get() != INVALID_HANDLE_VALUE, "Create named pipe");
      if (!hasReportedReady) {
        report(SERVICE_RUNNING);
        hasReportedReady = true;
      }
      const UniqueHandle event(CreateEventW(nullptr, TRUE, FALSE, nullptr));
      require(event.get() != nullptr, "Create connection event");
      OVERLAPPED operation{};
      operation.hEvent = event.get();
      if (!ConnectNamedPipe(pipe.get(), &operation)) {
        const DWORD error = GetLastError();
        if (error == ERROR_IO_PENDING) awaitIo(pipe.get(), operation, INFINITE);
        else if (error != ERROR_PIPE_CONNECTED) throw WindowsError("Connect named pipe", error);
      }
      try {
        handleRequest(pipe.get());
      } catch (const WindowsError& error) {
        OutputDebugStringA(error.what());
      }
      DisconnectNamedPipe(pipe.get());
    }
  }

  void serve() noexcept {
    _statusHandle = RegisterServiceCtrlHandlerExW(_name.c_str(), handleControl, nullptr);
    if (_statusHandle == nullptr) return;
    DWORD result = ERROR_SUCCESS;
    try {
      report(SERVICE_START_PENDING);
      HANDLE rawToken = nullptr;
      require(OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &rawToken), "Open service token");
      const UniqueHandle token(rawToken);
      enablePrivilege(token.get(), SE_TCB_NAME);
      enablePrivilege(token.get(), SE_ASSIGNPRIMARYTOKEN_NAME);
      enablePrivilege(token.get(), SE_INCREASE_QUOTA_NAME);
      listen();
      report(SERVICE_STOP_PENDING);
    } catch (const WindowsError& error) {
      if (error.code() != ERROR_OPERATION_ABORTED) result = error.code();
      OutputDebugStringA(error.what());
    } catch (const std::exception& error) {
      result = ERROR_SERVICE_SPECIFIC_ERROR;
      OutputDebugStringA(error.what());
    }
    try { report(SERVICE_STOPPED, result); }
    catch (const std::exception& error) { OutputDebugStringA(error.what()); }
  }

  inline static Service* _instance = nullptr;
  std::wstring _name;
  SERVICE_STATUS_HANDLE _statusHandle = nullptr;
  UniqueHandle _stopped;
};

}

int wmain(int argumentCount, wchar_t* arguments[]) {
  try {
    if (argumentCount != 2) throw std::runtime_error("Expected SCM service name.");
    const std::wstring name(arguments[1]);
    if (name != L"magichat" && name != L"magichat-debug") {
      throw std::runtime_error("Invalid SCM service name.");
    }
    return Service(name).run();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}