#include "snapperdab/capture.hpp"
#include "snapperdab/bgra_file.hpp"
#include <cstdlib>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;
namespace snapperdab {

bool grab_wayland_window(const std::string &needle, FrameBgra &out, std::string &title, std::string &err) {
  const char *wd = std::getenv("WAYLAND_DISPLAY");
  if (!wd || !*wd) {
    err = "WAYLAND_DISPLAY unset";
    return false;
  }
  // grim captures the focused output; window-specific capture needs compositor support.
  // Prefer X11 when both are available. This path is a native fallback on pure Wayland.
  auto tmp = fs::temp_directory_path() / "snapperdab-grim.png";
  std::string cmd = "grim \"" + tmp.string() + "\" 2>/dev/null";
  int rc = std::system(cmd.c_str());
  if (rc != 0) {
    err = "grim failed; install grim for Wayland capture";
    return false;
  }
  if (!load_frame_file(tmp.string(), out)) {
    err = "failed to decode grim PNG";
    return false;
  }
  title = needle.empty() ? "wayland" : needle;
  std::error_code ec;
  fs::remove(tmp, ec);
  return true;
}

} // namespace snapperdab
