#include "snapperdab/capture.hpp"

#ifdef SNAPPERDAB_X11
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

namespace snapperdab {

static std::string lower(std::string s) {
  for (char &c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

static int ignore_xerror(Display *, XErrorEvent *) { return 0; }

static std::string window_name(Display *dpy, Window w) {
  Atom net = XInternAtom(dpy, "_NET_WM_NAME", True);
  Atom utf8 = XInternAtom(dpy, "UTF8_STRING", True);
  if (net != None && utf8 != None) {
    Atom type = None;
    int fmt = 0;
    unsigned long n = 0, after = 0;
    unsigned char *prop = nullptr;
    if (XGetWindowProperty(dpy, w, net, 0, 1024, False, utf8, &type, &fmt, &n, &after, &prop) == Success && prop) {
      std::string s(reinterpret_cast<char *>(prop), n);
      XFree(prop);
      if (!s.empty()) return s;
    }
  }
  char *name = nullptr;
  if (XFetchName(dpy, w, &name) && name) {
    std::string s(name);
    XFree(name);
    return s;
  }
  return {};
}

static bool contains_ci(const std::string &hay, const std::string &needle) {
  if (needle.empty()) return true;
  return lower(hay).find(lower(needle)) != std::string::npos;
}

static void consider_window(Display *dpy, Window w, const std::string &needle,
                            Window &best, std::string &title, long &best_area, int depth) {
  if (depth > 8) return;
  XWindowAttributes attr;
  if (XGetWindowAttributes(dpy, w, &attr) && attr.map_state == IsViewable &&
      attr.width >= 32 && attr.height >= 32) {
    auto name = window_name(dpy, w);
    if (!name.empty() && contains_ci(name, needle)) {
      long area = (long)attr.width * (long)attr.height;
      if (area > best_area) {
        best_area = area;
        best = w;
        title = name;
      }
    }
  }
  Window root_ret, parent;
  Window *children = nullptr;
  unsigned int n = 0;
  if (!XQueryTree(dpy, w, &root_ret, &parent, &children, &n)) return;
  for (unsigned int i = 0; i < n; ++i)
    consider_window(dpy, children[i], needle, best, title, best_area, depth + 1);
  if (children) XFree(children);
}

static Window find_window_rec(Display *dpy, Window root, const std::string &needle, std::string &title, int depth) {
  (void)depth;
  Window best = 0;
  long best_area = 0;
  consider_window(dpy, root, needle, best, title, best_area, 0);
  return best;
}

static void convert_ximage(XImage *img, FrameBgra &out) {
  out.width = img->width;
  out.height = img->height;
  out.pixels.assign((size_t)img->width * img->height * 4u, 255);
  const unsigned long rm = img->red_mask, gm = img->green_mask, bm = img->blue_mask;
  auto shift_of = [](unsigned long m) {
    int s = 0;
    if (!m) return 0;
    while (((m >> s) & 1ul) == 0) s++;
    return s;
  };
  auto bits_of = [](unsigned long m) {
    int b = 0;
    while (m) {
      b += (int)(m & 1ul);
      m >>= 1;
    }
    return b;
  };
  int rs = shift_of(rm), gs = shift_of(gm), bs = shift_of(bm);
  int rb = bits_of(rm), gb = bits_of(gm), bb = bits_of(bm);
  for (int y = 0; y < img->height; ++y) {
    for (int x = 0; x < img->width; ++x) {
      unsigned long pix = XGetPixel(img, x, y);
      auto scale = [](unsigned long v, int bits) -> uint8_t {
        if (bits <= 0) return 0;
        if (bits >= 8) return (uint8_t)(v >> (bits - 8));
        return (uint8_t)((v * 255) / ((1 << bits) - 1));
      };
      uint8_t r = scale((pix & rm) >> rs, rb);
      uint8_t g = scale((pix & gm) >> gs, gb);
      uint8_t b = scale((pix & bm) >> bs, bb);
      uint8_t *d = out.pixels.data() + ((size_t)y * img->width + x) * 4u;
      d[0] = b; d[1] = g; d[2] = r; d[3] = 255;
    }
  }
}

bool linux_x11_available() {
  Display *dpy = XOpenDisplay(nullptr);
  if (!dpy) return false;
  XCloseDisplay(dpy);
  return true;
}

bool grab_linux_window(const std::string &needle, FrameBgra &out, std::string &title, std::string &err) {
  XSetErrorHandler(ignore_xerror);
  Display *dpy = XOpenDisplay(nullptr);
  if (!dpy) {
    err = "XOpenDisplay failed (need DISPLAY / X11)";
    return false;
  }
  Window root = DefaultRootWindow(dpy);
  Window w = find_window_rec(dpy, root, needle, title, 0);
  if (!w) {
    XCloseDisplay(dpy);
    err = "window not found: " + needle;
    return false;
  }
  XWindowAttributes attr;
  if (!XGetWindowAttributes(dpy, w, &attr) || attr.width <= 0 || attr.height <= 0) {
    XCloseDisplay(dpy);
    err = "empty window";
    return false;
  }

  XImage *img = nullptr;
  bool used_shm = false;
  XShmSegmentInfo shm;
  std::memset(&shm, 0, sizeof(shm));
  if (XShmQueryExtension(dpy)) {
    img = XShmCreateImage(dpy, attr.visual, attr.depth, ZPixmap, nullptr, &shm, attr.width, attr.height);
    if (img) {
      shm.shmid = shmget(IPC_PRIVATE, (size_t)img->bytes_per_line * img->height, IPC_CREAT | 0600);
      if (shm.shmid >= 0) {
        shm.shmaddr = img->data = (char *)shmat(shm.shmid, nullptr, 0);
        shm.readOnly = False;
        if (shm.shmaddr != (char *)-1 && XShmAttach(dpy, &shm)) {
          XSync(dpy, False);
          if (XShmGetImage(dpy, w, img, 0, 0, AllPlanes)) used_shm = true;
          else {
            XShmDetach(dpy, &shm);
            shmdt(shm.shmaddr);
            shmctl(shm.shmid, IPC_RMID, nullptr);
            XDestroyImage(img);
            img = nullptr;
          }
        } else {
          if (shm.shmaddr && shm.shmaddr != (char *)-1) shmdt(shm.shmaddr);
          if (shm.shmid >= 0) shmctl(shm.shmid, IPC_RMID, nullptr);
          XDestroyImage(img);
          img = nullptr;
        }
      } else {
        XDestroyImage(img);
        img = nullptr;
      }
    }
  }
  if (!img) img = XGetImage(dpy, w, 0, 0, attr.width, attr.height, AllPlanes, ZPixmap);
  if (!img) {
    XCloseDisplay(dpy);
    err = "XGetImage failed (window may be occluded or GPU-only)";
    return false;
  }
  convert_ximage(img, out);
  if (used_shm) {
    XShmDetach(dpy, &shm);
    shmdt(shm.shmaddr);
    shmctl(shm.shmid, IPC_RMID, nullptr);
    XDestroyImage(img);
  } else {
    XDestroyImage(img);
  }
  XCloseDisplay(dpy);
  return out.width > 0 && out.height > 0 && !out.pixels.empty();
}

} // namespace snapperdab

#else

namespace snapperdab {
bool linux_x11_available() { return false; }
bool grab_linux_window(const std::string &, FrameBgra &, std::string &, std::string &err) {
  err = "built without X11";
  return false;
}
}

#endif
