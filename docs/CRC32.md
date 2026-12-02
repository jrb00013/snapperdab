# Frame CRC32

`snapperdab_crc32` hashes the entire BGRA buffer. Identical frames (paused
menus, static title screens) share a CRC and are skipped unless `--force`.

Asm path: `src/asm/frame_crc32.S` (System V x86_64).
Fallback: `src/core/crc32_c.c` when `SNAPPERDAB_USE_ASM_CRC` is unset and asm
object is not linked.
