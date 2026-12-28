# Frame CRC32 and dHash

`snapperdab_crc32` hashes the entire BGRA buffer. Identical frames (paused
menus, static title screens) share a CRC and are skipped unless force-kept.

Near-duplicates (dither, tiny HUD ticks) are skipped when the dHash Hamming
distance is `<= --hamming` (default 4). `--exact` disables the near-dup check.

Asm path: `src/asm/frame_crc32.S` (System V x86_64).
Fallback: `src/core/crc32_c.c` when `SNAPPERDAB_USE_ASM_CRC` is unset and asm
object is not linked.
