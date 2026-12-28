#include "snapperdab/phash.hpp"

namespace snapperdab {

static uint8_t luma_at(const FrameBgra &f, int x, int y) {
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x >= f.width) x = f.width - 1;
  if (y >= f.height) y = f.height - 1;
  const uint8_t *p = f.pixels.data() + ((size_t)y * (size_t)f.width + (size_t)x) * 4u;
  // BGRA
  return (uint8_t)((19 * p[0] + 183 * p[1] + 54 * p[2]) >> 8);
}

uint64_t frame_dhash(const FrameBgra &frame) {
  if (frame.width <= 0 || frame.height <= 0 || frame.pixels.size() < (size_t)frame.width * frame.height * 4u)
    return 0;
  // 9x8 samples → 8x8 horizontal comparisons
  uint8_t samp[8][9];
  for (int y = 0; y < 8; ++y) {
    int sy = (frame.height == 1) ? 0 : (y * (frame.height - 1)) / 7;
    for (int x = 0; x < 9; ++x) {
      int sx = (frame.width == 1) ? 0 : (x * (frame.width - 1)) / 8;
      samp[y][x] = luma_at(frame, sx, sy);
    }
  }
  uint64_t h = 0;
  int bit = 0;
  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      if (samp[y][x] > samp[y][x + 1]) h |= (1ull << bit);
      bit++;
    }
  }
  return h;
}

int hamming64(uint64_t a, uint64_t b) {
  uint64_t x = a ^ b;
  int n = 0;
  while (x) {
    n += (int)(x & 1u);
    x >>= 1;
  }
  return n;
}

} // namespace snapperdab
