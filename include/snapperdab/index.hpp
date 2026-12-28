#pragma once
#include "snapperdab/types.hpp"
#include <string>
#include <vector>

namespace snapperdab {

bool parse_index_line(const std::string &line, IndexRow &out);
std::vector<IndexRow> read_index(const std::string &session_dir);
uint32_t read_last_kept_crc(const std::string &session_dir);
uint64_t read_last_kept_phash(const std::string &session_dir);

} // namespace snapperdab
