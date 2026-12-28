# ADR 0005: Near-dup dHash after CRC
## Status
Accepted
## Decision
Keep asm CRC32 as the exact identity of a frame. Add a 64-bit dHash so one-pixel
dither and HUD ticks do not fill the vault. Force-keep (hotkey/Share/stdin/`--force`)
always writes a PNG.
