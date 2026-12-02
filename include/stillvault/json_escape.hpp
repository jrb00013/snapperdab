#pragma once
#include <string>

namespace stillvault {
inline std::string json_escape(const std::string &s) {
  std::string o; o.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '"': o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '\n': o += "\\n"; break;
      default: o += c; break;
    }
  }
  return o;
}
}
