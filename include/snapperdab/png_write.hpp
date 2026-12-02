#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Write BGRA8 buffer as PNG. Returns 0 on success. */
int snapperdab_write_png_bgra(const char *path,
                              int width,
                              int height,
                              const uint8_t *bgra,
                              size_t bgra_bytes);

#ifdef __cplusplus
}
#endif
