#pragma once
#include "snapperdab/types.hpp"
#include <string>

namespace snapperdab {

enum class CaptureKind { Auto, Linux, Windows };

struct CaptureRequest {
  std::string window;
  CaptureKind kind = CaptureKind::Auto;
  std::string windows_backend; // auto | gdi | wgc
};

class Grabber {
public:
  bool open(const CaptureRequest &req, std::string &err);
  bool grab(FrameBgra &out, std::string &err);
  bool poll_force_keep(); // Windows helper may set this; Linux uses ForceKeep
  std::string backend_name() const { return backend_; }
  std::string last_title() const { return title_; }
  void close();
  ~Grabber() { close(); }

private:
  std::string backend_;
  std::string window_;
  std::string title_;
  std::string windows_backend_;
  bool force_pending_ = false;
  bool kind_auto_ = true;
  int child_in_ = -1;
  int child_out_ = -1;
  int child_pid_ = -1;
};

bool write_svbgra_file(const std::string &path, const FrameBgra &frame);
bool linux_x11_available();
bool grab_linux_window(const std::string &needle, FrameBgra &out, std::string &title, std::string &err);
bool grab_wayland_window(const std::string &needle, FrameBgra &out, std::string &title, std::string &err);

} // namespace snapperdab
