#pragma once
#include <string>

namespace snapperdab {

struct ForceKeepConfig {
  std::string hotkey = "F8"; // empty or "none" disables
  bool pad_share = true;
  bool stdin_key = true;
};

class ForceKeep {
public:
  bool open(const ForceKeepConfig &cfg, std::string &err);
  /* Returns reason string if a keep was requested since last poll, else empty. */
  std::string poll();
  void close();
  ~ForceKeep() { close(); }

private:
  ForceKeepConfig cfg_;
  bool hotkey_down_ = false;
  bool share_down_ = false;
  int hid_fd_ = -1;
#ifdef SNAPPERDAB_X11
  void *dpy_ = nullptr;
  int keycode_ = 0;
#endif
};

} // namespace snapperdab
