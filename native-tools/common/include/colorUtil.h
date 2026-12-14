#pragma once

#include <ddbase/dddef.h>
#include <charconv>
#include <stdexcept>
#include <string>

namespace magichat::native::colorUtil {

inline dd::u32 rgb(const std::string& value, const std::string& name) {
  dd::u32 result = 0;
  if (value.size() != 7 || value.front() != '#' ||
      std::from_chars(value.data() + 1, value.data() + 7, result, 16).ptr != value.data() + 7) {
    throw std::runtime_error("Expected #RRGGBB: " + name);
  }
  return result;
}

}