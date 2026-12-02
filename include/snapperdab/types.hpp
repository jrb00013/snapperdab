#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace snapperdab {

struct FrameBgra {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> pixels; // row-major BGRA8
};

struct VaultPaths {
  std::string root;
  std::string manifest;
  std::string sessions;
};

struct SessionMeta {
  std::string id;
  std::string window;
  int interval_ms = 500;
  uint64_t frames_seen = 0;
  uint64_t frames_kept = 0;
  uint64_t started_unix_ms = 0;
};

} // namespace snapperdab
