#pragma once

#include "ddbase/file/ddpath.h"

#define NOMINMAX
#include <windows.h>
#include <shlobj.h>

#include <memory>
#include <stdexcept>
#include <string>

namespace magichat::launcher::utils {

inline std::wstring getApplicationRoot() {
  PWSTR localAppData = nullptr;
  const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData);
  if (FAILED(result) || localAppData == nullptr) {
    throw std::runtime_error("Failed to resolve Local AppData");
  }
  const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> owner(localAppData, &CoTaskMemFree);
  return dd::ddpath::join(localAppData, L"MagicHat");
}

} // namespace magichat::launcher::utils