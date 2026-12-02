#pragma once
#include <cstdint>
#include <fstream>
#include <string>

namespace stillvault {
inline uint32_t read_last_kept_crc(const std::string &session_dir) {
  std::ifstream in(session_dir + "/index.csv");
  if (!in) return 0;
  std::string line, last;
  std::getline(in, line); // header
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    // seq,crc,path,ts,kept
    if (line.size() > 2 && line.back() == '1') last = line;
  }
  if (last.empty()) return 0;
  auto c0 = last.find(',');
  auto c1 = last.find(',', c0 + 1);
  if (c0 == std::string::npos || c1 == std::string::npos) return 0;
  auto crc_s = last.substr(c0 + 1, c1 - c0 - 1);
  if (crc_s.rfind("0x", 0) == 0) crc_s = crc_s.substr(2);
  try { return (uint32_t)std::stoul(crc_s, nullptr, 16); } catch (...) { return 0; }
}
}
