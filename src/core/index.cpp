#include "snapperdab/index.hpp"
#include <fstream>
#include <sstream>

namespace snapperdab {

static std::vector<std::string> split_csv(const std::string &line) {
  std::vector<std::string> cols;
  std::string cur;
  for (char c : line) {
    if (c == ',') {
      cols.push_back(cur);
      cur.clear();
    } else if (c != '\r') {
      cur.push_back(c);
    }
  }
  cols.push_back(cur);
  return cols;
}

bool parse_index_line(const std::string &line, IndexRow &out) {
  if (line.empty() || line.rfind("seq,", 0) == 0) return false;
  auto cols = split_csv(line);
  if (cols.size() < 5) return false;
  try {
    out.seq = std::stoull(cols[0]);
    auto crc_s = cols[1];
    if (crc_s.rfind("0x", 0) == 0) crc_s = crc_s.substr(2);
    out.crc = (uint32_t)std::stoul(crc_s, nullptr, 16);
    out.path = cols[2];
    out.ts_ms = std::stoull(cols[3]);
    out.kept = cols[4] == "1" || cols[4] == "true";
    out.phash = 0;
    out.reason.clear();
    if (cols.size() >= 6 && !cols[5].empty()) {
      auto p = cols[5];
      if (p.rfind("0x", 0) == 0) p = p.substr(2);
      out.phash = std::stoull(p, nullptr, 16);
    }
    if (cols.size() >= 7) out.reason = cols[6];
  } catch (...) {
    return false;
  }
  return true;
}

std::vector<IndexRow> read_index(const std::string &session_dir) {
  std::vector<IndexRow> rows;
  std::ifstream in(session_dir + "/index.csv");
  if (!in) return rows;
  std::string line;
  while (std::getline(in, line)) {
    IndexRow r;
    if (parse_index_line(line, r)) rows.push_back(r);
  }
  return rows;
}

uint32_t read_last_kept_crc(const std::string &session_dir) {
  auto rows = read_index(session_dir);
  for (auto it = rows.rbegin(); it != rows.rend(); ++it)
    if (it->kept) return it->crc;
  return 0;
}

uint64_t read_last_kept_phash(const std::string &session_dir) {
  auto rows = read_index(session_dir);
  for (auto it = rows.rbegin(); it != rows.rend(); ++it)
    if (it->kept) return it->phash;
  return 0;
}

} // namespace snapperdab
