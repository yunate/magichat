#include "app.h"

int wmain(int argumentCount, wchar_t* arguments[]) {
  magichat::nativeWorker::App app;
  return app.run(std::vector<std::wstring>(arguments, arguments + argumentCount));
}