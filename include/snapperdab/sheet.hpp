#pragma once
#include <string>

namespace snapperdab {

struct SheetResult {
  bool ok = false;
  std::string sheet_png;
  std::string gallery_html;
  int frames = 0;
  std::string error;
};

SheetResult write_session_sheet(const std::string &session_dir, int tile_w = 240);
SheetResult write_vault_gallery(const std::string &vault_dir);

} // namespace snapperdab
