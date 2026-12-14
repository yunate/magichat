#pragma once

#include <ddbase/str/ddjson.h>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace magichat::native::jsonUtil {
using Object = std::map<std::string, dd::ddjson_value>;

inline const Object& as_obj(const dd::ddjson_value& value, const std::string& errorMessage = "Expected object") {
  if (!value.is_obj()) throw std::runtime_error(errorMessage);
  return value.as_obj();
}

inline bool as_boolean(const Object& fields, const std::string& key) {
  const auto it = fields.find(key);
  if (it == fields.end() || !it->second.is_boolean()) throw std::runtime_error("Expected boolean: " + key);
  return it->second.as_boolean();
}

inline std::optional<dd::s64> optional_s64(const Object& fields, const std::string& key, const std::string& errorMessage = {}) {
  const auto it = fields.find(key);
  if (it == fields.end()) return std::nullopt;
  if (!it->second.is_s64()) throw std::runtime_error(errorMessage.empty() ? "Expected integer: " + key : errorMessage);
  return it->second.as_s64();
}

inline dd::s64 as_s64(const Object& fields, const std::string& key, const std::string& errorMessage = {}) {
  const auto value = optional_s64(fields, key, errorMessage);
  if (!value) throw std::runtime_error(errorMessage.empty() ? "Expected integer: " + key : errorMessage);
  return *value;
}

inline std::optional<std::string> optional_str(const Object& fields, const std::string& key, const std::string& errorMessage = {}) {
  const auto it = fields.find(key);
  if (it == fields.end()) return std::nullopt;
  if (!it->second.is_str()) throw std::runtime_error(errorMessage.empty() ? "Expected string: " + key : errorMessage);
  return it->second.as_str();
}

inline std::string as_str(const Object& fields, const std::string& key, const std::string& errorMessage = {}) {
  auto value = optional_str(fields, key, errorMessage);
  if (!value) throw std::runtime_error(errorMessage.empty() ? "Expected string: " + key : errorMessage);
  return std::move(*value);
}

}