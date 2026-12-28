#include "snapperdab/force_keep.hpp"
#include <cstdint>
#include <cctype>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <string>
#include <unistd.h>
#include <sys/select.h>

#ifdef SNAPPERDAB_X11
#include <X11/Xlib.h>
#include <X11/keysym.h>
#endif

namespace snapperdab {

static std::string lower(std::string s) {
  for (char &c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

static bool hid_is_sony_pad(const std::string &hidraw) {
  std::string uevent = "/sys/class/hidraw/" + hidraw + "/device/uevent";
  std::ifstream in(uevent);
  std::string line, id;
  while (std::getline(in, line)) {
    if (line.rfind("HID_ID=", 0) == 0) id = line.substr(7);
  }
  // HID_ID=0003:0000054C:00000CE6
  auto l = lower(id);
  return l.find("054c") != std::string::npos &&
         (l.find("0ce6") != std::string::npos || l.find("0df2") != std::string::npos ||
          l.find("05c4") != std::string::npos || l.find("09cc") != std::string::npos);
}

static int open_dualsense() {
  DIR *d = opendir("/dev");
  if (!d) return -1;
  int fd = -1;
  while (auto *ent = readdir(d)) {
    std::string n = ent->d_name;
    if (n.rfind("hidraw", 0) != 0) continue;
    if (!hid_is_sony_pad(n)) continue;
    fd = ::open(("/dev/" + n).c_str(), O_RDONLY | O_NONBLOCK);
    if (fd >= 0) break;
  }
  closedir(d);
  return fd;
}

static bool parse_share(const uint8_t *buf, ssize_t n) {
  if (n < 10) return false;
  // USB report 0x01: Create/Share is byte 9 bit 4
  if (buf[0] == 0x01 && n >= 10) return (buf[9] & 0x10) != 0;
  // BT report 0x31: payload starts at byte 2 (report id + seq?), hid-playstation uses offset
  if (buf[0] == 0x31 && n >= 11) return (buf[10] & 0x10) != 0;
  // DS4 USB 0x01 similar layout for Share at byte 6? DS4 USB: buttons in bytes 5-7, Share is often byte 6 bit 4.
  return false;
}

bool ForceKeep::open(const ForceKeepConfig &cfg, std::string &err) {
  close();
  cfg_ = cfg;
  err.clear();
  if (cfg_.pad_share) hid_fd_ = open_dualsense();

#ifdef SNAPPERDAB_X11
  auto hk = lower(cfg_.hotkey);
  if (!hk.empty() && hk != "none") {
    Display *dpy = XOpenDisplay(nullptr);
    if (dpy) {
      KeySym ks = XK_F8;
      if (hk == "f9") ks = XK_F9;
      else if (hk == "f10") ks = XK_F10;
      else if (hk == "f7") ks = XK_F7;
      else if (hk == "f6") ks = XK_F6;
      else if (hk.size() == 1) ks = XStringToKeysym(cfg_.hotkey.c_str());
      else if (hk.rfind("f", 0) == 0) {
        ks = XStringToKeysym(cfg_.hotkey.c_str());
        if (ks == NoSymbol) ks = XK_F8;
      }
      int kc = XKeysymToKeycode(dpy, ks);
      if (kc) {
        Window root = DefaultRootWindow(dpy);
        unsigned mods[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
        for (unsigned m : mods)
          XGrabKey(dpy, kc, m, root, True, GrabModeAsync, GrabModeAsync);
        XSelectInput(dpy, root, KeyPressMask | KeyReleaseMask);
        XSync(dpy, False);
        dpy_ = dpy;
        keycode_ = kc;
      } else {
        XCloseDisplay(dpy);
      }
    }
  }
#else
  (void)err;
#endif
  return true;
}

std::string ForceKeep::poll() {
  std::string reason;

  if (cfg_.stdin_key) {
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    timeval tv{0, 0};
    if (select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv) > 0 && FD_ISSET(STDIN_FILENO, &fds)) {
      char c = 0;
      if (read(STDIN_FILENO, &c, 1) == 1) {
        if (c == 'k' || c == 'K' || c == '\n' || c == ' ') reason = "stdin";
      }
    }
  }

  if (hid_fd_ >= 0) {
    uint8_t buf[128];
    bool share = share_down_;
    for (;;) {
      ssize_t n = read(hid_fd_, buf, sizeof(buf));
      if (n <= 0) break;
      share = parse_share(buf, n);
    }
    if (share && !share_down_) reason = "share";
    share_down_ = share;
  }

#ifdef SNAPPERDAB_X11
  if (dpy_) {
    Display *dpy = static_cast<Display *>(dpy_);
    while (XPending(dpy)) {
      XEvent ev;
      XNextEvent(dpy, &ev);
      if (ev.type == KeyPress && ev.xkey.keycode == (unsigned)keycode_) {
        if (!hotkey_down_) reason = "hotkey";
        hotkey_down_ = true;
      } else if (ev.type == KeyRelease && ev.xkey.keycode == (unsigned)keycode_) {
        hotkey_down_ = false;
      }
    }
  }
#endif
  return reason;
}

void ForceKeep::close() {
  if (hid_fd_ >= 0) {
    ::close(hid_fd_);
    hid_fd_ = -1;
  }
#ifdef SNAPPERDAB_X11
  if (dpy_) {
    Display *dpy = static_cast<Display *>(dpy_);
    if (keycode_) {
      Window root = DefaultRootWindow(dpy);
      unsigned mods[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
      for (unsigned m : mods) XUngrabKey(dpy, keycode_, m, root);
    }
    XCloseDisplay(dpy);
    dpy_ = nullptr;
    keycode_ = 0;
  }
#endif
}

} // namespace snapperdab
