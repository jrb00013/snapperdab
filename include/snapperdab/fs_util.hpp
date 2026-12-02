#pragma once
#include <filesystem>
#include <string>
namespace snapperdab {
inline bool ensure_dir(const std::string &p) {
  std::error_code ec;
  std::filesystem::create_directories(p, ec);
  return std::filesystem::is_directory(p);
}
}
