# Contributing

1. Keep the C++ core portable (C++17).
2. Frame hashing stays in `src/asm` with a C fallback.
3. Linux capture is native X11. Windows capture stays in `tools/wingrab` / `scripts/wingrab.ps1`.
4. Never kill PCSX2/MUA1 from smoke scripts — only observe.
5. Prefer many small commits over megacommits.
