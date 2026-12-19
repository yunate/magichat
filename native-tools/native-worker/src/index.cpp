#include "app.h"

int wmain(int argumentCount, wchar_t* arguments[]) {
  return magichat::nativeWorker::App::get_instance().run(std::vector<std::wstring>(arguments, arguments + argumentCount));
}