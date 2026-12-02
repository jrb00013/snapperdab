#pragma once
#include <cstddef>
#include <cstdint>

#ifdef __cplusplus
extern "C" {
#endif

/* Asm-accelerated CRC32 over raw bytes (BGRA frames). */
uint32_t stillvault_crc32(const void *data, size_t len);

#ifdef __cplusplus
}
#endif
