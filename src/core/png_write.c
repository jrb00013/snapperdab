#include "stillvault/png_write.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

/* Minimal BGRA→PNG via zlib. Not a full PNG stack — good enough for vault stills. */

static void be32(uint8_t *d, uint32_t v) {
  d[0] = (uint8_t)(v >> 24);
  d[1] = (uint8_t)(v >> 16);
  d[2] = (uint8_t)(v >> 8);
  d[3] = (uint8_t)v;
}

static uint32_t crc_table[256];
static int crc_ready = 0;
static void crc_init(void) {
  for (uint32_t n = 0; n < 256; n++) {
    uint32_t c = n;
    for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    crc_table[n] = c;
  }
  crc_ready = 1;
}
static uint32_t crc32_png(const uint8_t *buf, size_t len) {
  if (!crc_ready) crc_init();
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; i++) c = crc_table[(c ^ buf[i]) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

static int write_chunk(FILE *f, const char *type, const uint8_t *data, uint32_t len) {
  uint8_t lenb[4];
  be32(lenb, len);
  if (fwrite(lenb, 1, 4, f) != 4) return -1;
  if (fwrite(type, 1, 4, f) != 4) return -1;
  if (len && fwrite(data, 1, len, f) != len) return -1;
  uint8_t tmp[4 + 65536];
  if (len + 4 > sizeof(tmp)) return -1;
  memcpy(tmp, type, 4);
  if (len) memcpy(tmp + 4, data, len);
  uint8_t crcb[4];
  be32(crcb, crc32_png(tmp, 4 + len));
  if (fwrite(crcb, 1, 4, f) != 4) return -1;
  return 0;
}

int stillvault_write_png_bgra(const char *path, int width, int height,
                              const uint8_t *bgra, size_t bgra_bytes) {
  if (!path || width <= 0 || height <= 0 || !bgra) return -1;
  size_t need = (size_t)width * (size_t)height * 4u;
  if (bgra_bytes < need) return -2;

  size_t raw_stride = (size_t)width * 3u + 1u; /* filter byte + RGB */
  size_t raw_size = raw_stride * (size_t)height;
  uint8_t *raw = (uint8_t *)malloc(raw_size);
  if (!raw) return -3;

  for (int y = 0; y < height; ++y) {
    uint8_t *row = raw + (size_t)y * raw_stride;
    row[0] = 0; /* none filter */
    const uint8_t *src = bgra + (size_t)y * (size_t)width * 4u;
    for (int x = 0; x < width; ++x) {
      /* BGRA → RGB */
      row[1 + x * 3 + 0] = src[x * 4 + 2];
      row[1 + x * 3 + 1] = src[x * 4 + 1];
      row[1 + x * 3 + 2] = src[x * 4 + 0];
    }
  }

  uLongf zlen = compressBound(raw_size);
  uint8_t *zbuf = (uint8_t *)malloc(zlen);
  if (!zbuf) { free(raw); return -4; }
  if (compress2(zbuf, &zlen, raw, raw_size, 6) != Z_OK) {
    free(zbuf); free(raw); return -5;
  }
  free(raw);

  FILE *f = fopen(path, "wb");
  if (!f) { free(zbuf); return -6; }
  static const uint8_t sig[8] = {137,80,78,71,13,10,26,10};
  fwrite(sig, 1, 8, f);

  uint8_t ihdr[13];
  be32(ihdr + 0, (uint32_t)width);
  be32(ihdr + 4, (uint32_t)height);
  ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  if (write_chunk(f, "IHDR", ihdr, 13) != 0) { fclose(f); free(zbuf); return -7; }
  /* IDAT may exceed our small write_chunk buffer — write manually for large frames */
  {
    uint8_t lenb[4]; be32(lenb, (uint32_t)zlen);
    fwrite(lenb, 1, 4, f);
    fwrite("IDAT", 1, 4, f);
    fwrite(zbuf, 1, zlen, f);
    uint8_t *crcbuf = (uint8_t *)malloc(4 + zlen);
    memcpy(crcbuf, "IDAT", 4);
    memcpy(crcbuf + 4, zbuf, zlen);
    uint8_t crcb[4]; be32(crcb, crc32_png(crcbuf, 4 + zlen));
    free(crcbuf);
    fwrite(crcb, 1, 4, f);
  }
  if (write_chunk(f, "IEND", NULL, 0) != 0) { fclose(f); free(zbuf); return -8; }
  fclose(f);
  free(zbuf);
  return 0;
}
