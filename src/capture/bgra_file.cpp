#include "stillvault/types.hpp"
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace stillvault {

/* Load a raw BGRA dump: header "SVBGRA" + u32 w + u32 h + pixels */
bool load_bgra_file(const std::string &path, FrameBgra &out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  char magic[6];
  in.read(magic, 6);
  if (std::string(magic, 6) != "SVBGRA") return false;
  uint32_t w = 0, h = 0;
  in.read(reinterpret_cast<char *>(&w), 4);
  in.read(reinterpret_cast<char *>(&h), 4);
  if (!in || w == 0 || h == 0 || w > 8192 || h > 8192) return false;
  out.width = (int)w;
  out.height = (int)h;
  out.pixels.resize((size_t)w * h * 4u);
  in.read(reinterpret_cast<char *>(out.pixels.data()), (std::streamsize)out.pixels.size());
  return (bool)in;
}

bool load_bmp_bgra(const std::string &path, FrameBgra &out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  uint8_t hdr[54];
  in.read(reinterpret_cast<char *>(hdr), 54);
  if (!in || hdr[0] != 'B' || hdr[1] != 'M') return false;
  int32_t w = 0, h = 0; int16_t bpp = 0; uint32_t off = 0;
  std::memcpy(&w, hdr + 18, 4);
  std::memcpy(&h, hdr + 22, 4);
  std::memcpy(&bpp, hdr + 28, 2);
  std::memcpy(&off, hdr + 10, 4);
  if (bpp != 32 && bpp != 24) return false;
  const bool bottom_up = h > 0;
  if (h < 0) h = -h;
  out.width = w;
  out.height = h;
  out.pixels.assign((size_t)w * h * 4u, 0);
  in.seekg(off);
  const int row_raw = ((w * bpp + 31) / 32) * 4;
  std::vector<uint8_t> row((size_t)row_raw);
  for (int y = 0; y < h; ++y) {
    in.read(reinterpret_cast<char *>(row.data()), row_raw);
    int dy = bottom_up ? (h - 1 - y) : y;
    uint8_t *dst = out.pixels.data() + (size_t)dy * w * 4u;
    for (int x = 0; x < w; ++x) {
      if (bpp == 32) {
        dst[x * 4 + 0] = row[x * 4 + 0];
        dst[x * 4 + 1] = row[x * 4 + 1];
        dst[x * 4 + 2] = row[x * 4 + 2];
        dst[x * 4 + 3] = row[x * 4 + 3];
      } else {
        dst[x * 4 + 0] = row[x * 3 + 0];
        dst[x * 4 + 1] = row[x * 3 + 1];
        dst[x * 4 + 2] = row[x * 3 + 2];
        dst[x * 4 + 3] = 255;
      }
    }
  }
  return true;
}

} // namespace stillvault
