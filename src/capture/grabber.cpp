#include "snapperdab/capture.hpp"
#include "snapperdab/bgra_file.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <string>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>

namespace fs = std::filesystem;
namespace snapperdab {

static bool command_exists(const char *name) {
  std::string cmd = std::string("command -v ") + name + " >/dev/null 2>&1";
  return std::system(cmd.c_str()) == 0;
}

static std::string find_wingrab() {
  if (const char *env = std::getenv("SNAPPERDAB_WINGRAB")) {
    if (fs::exists(env)) return env;
  }
  const char *cands[] = {"tools/wingrab/WinGrab.exe", "./WinGrab.exe"};
  for (auto *c : cands)
    if (fs::exists(c)) return c;
  return {};
}

static bool read_exact(int fd, void *buf, size_t n) {
  auto *p = static_cast<uint8_t *>(buf);
  size_t got = 0;
  while (got < n) {
    ssize_t r = ::read(fd, p + got, n - got);
    if (r <= 0) return false;
    got += (size_t)r;
  }
  return true;
}

static bool start_wingrab_stream(const std::string &window, const std::string &backend,
                                 int &in_fd, int &out_fd, int &pid, std::string &err) {
  auto exe = find_wingrab();
  std::ostringstream cmd;
  if (!exe.empty()) {
    cmd << "powershell.exe -NoProfile -Command \"& '" << exe << "' -Window '" << window
        << "' -Stream -Backend " << backend << "\"";
  } else if (fs::exists("scripts/wingrab.ps1") && !find_wingrab().empty()) {
    cmd << "powershell.exe -NoProfile -File scripts/wingrab.ps1 -Window \"" << window << "\" -Stream";
  } else {
    err = "WinGrab.exe missing; build tools/wingrab";
    return false;
  }
  int outp[2], inp[2];
  if (pipe(outp) != 0 || pipe(inp) != 0) {
    err = "pipe failed";
    return false;
  }
  pid_t child = fork();
  if (child < 0) {
    err = "fork failed";
    return false;
  }
  if (child == 0) {
    ::close(outp[0]);
    ::close(inp[1]);
    dup2(inp[0], STDIN_FILENO);
    dup2(outp[1], STDOUT_FILENO);
    ::close(inp[0]);
    ::close(outp[1]);
    execl("/bin/sh", "sh", "-c", cmd.str().c_str(), (char *)nullptr);
    _exit(127);
  }
  ::close(outp[1]);
  ::close(inp[0]);
  out_fd = outp[0];
  in_fd = inp[1];
  pid = child;
  return true;
}

bool Grabber::open(const CaptureRequest &req, std::string &err) {
  close();
  window_ = req.window;
  windows_backend_ = req.windows_backend.empty() ? "auto" : req.windows_backend;
  kind_auto_ = (req.kind == CaptureKind::Auto);

  auto open_linux = [&]() -> bool {
    if (linux_x11_available()) {
      backend_ = "linux-x11";
      return true;
    }
    if (std::getenv("WAYLAND_DISPLAY")) {
      backend_ = "linux-wayland";
      return true;
    }
    return false;
  };
  auto open_windows = [&]() -> bool {
    if (!command_exists("powershell.exe")) return false;
    int in_fd = -1, out_fd = -1, pid = -1;
    if (start_wingrab_stream(window_, windows_backend_, in_fd, out_fd, pid, err)) {
      child_in_ = in_fd;
      child_out_ = out_fd;
      child_pid_ = pid;
      backend_ = "windows-wingrab";
      return true;
    }
    // One-shot BMP fallback through the PowerShell helper.
    if (fs::exists("scripts/wingrab.ps1")) {
      backend_ = "windows-ps1";
      return true;
    }
    return false;
  };

  if (req.kind == CaptureKind::Linux) {
    if (open_linux()) return true;
    err = "linux capture unavailable";
    return false;
  }
  if (req.kind == CaptureKind::Windows) {
    if (open_windows()) return true;
    if (err.empty()) err = "windows capture unavailable (WinGrab/powershell)";
    return false;
  }
  if (open_linux()) return true;
  if (open_windows()) return true;
  err = "no capture backend (need X11/Wayland or WinGrab)";
  return false;
}

static bool grab_ps1_once(const std::string &window, FrameBgra &out, std::string &err) {
  auto tmp = fs::temp_directory_path() / "snapperdab-ps1.bmp";
  std::string cmd = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/wingrab.ps1 -Window \"" +
                    window + "\" -OutFile \"" + tmp.string() + "\"";
  int rc = std::system(cmd.c_str());
  if (rc != 0) {
    err = "wingrab.ps1 failed";
    return false;
  }
  bool ok = load_bmp_bgra(tmp.string(), out);
  std::error_code ec;
  fs::remove(tmp, ec);
  if (!ok) err = "bad bmp from wingrab.ps1";
  return ok;
}

bool Grabber::grab(FrameBgra &out, std::string &err) {
  force_pending_ = false;
  if (backend_ == "linux-x11" || backend_ == "linux-wayland") {
    bool ok = (backend_ == "linux-x11") ? grab_linux_window(window_, out, title_, err)
                                        : grab_wayland_window(window_, out, title_, err);
    if (ok) return true;
    if (kind_auto_ && command_exists("powershell.exe")) {
      std::string werr;
      close();
      CaptureRequest wr;
      wr.window = window_;
      wr.kind = CaptureKind::Windows;
      wr.windows_backend = windows_backend_;
      if (open(wr, werr) && grab(out, werr)) return true;
      err = err + "; windows fallback: " + werr;
    }
    return false;
  }
  if (backend_ == "windows-ps1") {
    title_ = window_;
    return grab_ps1_once(window_, out, err);
  }
  if (backend_ == "windows-wingrab") {
    if (child_out_ < 0 || child_in_ < 0) {
      err = "wingrab stream closed";
      return false;
    }
    char reqb = 'G';
    if (::write(child_in_, &reqb, 1) != 1) {
      err = "wingrab request failed";
      return false;
    }
    char mag[4];
    if (!read_exact(child_out_, mag, 4) || std::memcmp(mag, "SVFR", 4) != 0) {
      err = "wingrab stream ended";
      return false;
    }
    uint32_t flags = 0, w = 0, h = 0;
    if (!read_exact(child_out_, &flags, 4) || !read_exact(child_out_, &w, 4) || !read_exact(child_out_, &h, 4)) {
      err = "short wingrab header";
      return false;
    }
    if (w == 0 || h == 0 || w > 8192 || h > 8192) {
      err = "bad wingrab size";
      return false;
    }
    out.width = (int)w;
    out.height = (int)h;
    out.pixels.resize((size_t)w * h * 4u);
    if (!read_exact(child_out_, out.pixels.data(), out.pixels.size())) {
      err = "short wingrab pixels";
      return false;
    }
    force_pending_ = (flags & 1u) != 0;
    title_ = window_;
    return true;
  }
  err = "grabber not open";
  return false;
}

bool Grabber::poll_force_keep() {
  bool v = force_pending_;
  force_pending_ = false;
  return v;
}

void Grabber::close() {
  if (child_in_ >= 0) {
    ::close(child_in_);
    child_in_ = -1;
  }
  if (child_out_ >= 0) {
    ::close(child_out_);
    child_out_ = -1;
  }
  if (child_pid_ > 0) {
    kill(child_pid_, SIGTERM);
    int st = 0;
    waitpid(child_pid_, &st, 0);
    child_pid_ = -1;
  }
  backend_.clear();
}

} // namespace snapperdab
