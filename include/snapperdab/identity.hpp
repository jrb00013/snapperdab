#pragma once
#include "snapperdab/types.hpp"
#include <string>
#include <vector>

namespace snapperdab {

struct IdentityQuery {
  std::string window_needle;
  std::string window_title;
  std::string pcsx2_root; // optional override for tests
};

GameIdentity identify_game(const IdentityQuery &q);
std::vector<std::string> pcsx2_recent_isos(const std::string &pcsx2_root);
std::string serial_from_text(const std::string &text);
std::string title_from_iso_path(const std::string &path);

} // namespace snapperdab
