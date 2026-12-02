# StillVault

**Still-image gameplay vault for ISO / emulator sessions.**

Born from late-night CouchLink ISO co-op (Marvel Ultimate Alliance on PCSX2):
video is heavy and ephemeral — **stills are the durable memory** of a session.

StillVault grabs a game window (or BGRA dump), CRC-dedupes frames in asm,
and stores PNGs in a dated vault keyed by game title.

```
stillvault init --game "Marvel - Ultimate Alliance" --out ~/vaults/mua1
stillvault grab --window Marvel --interval-ms 500
stillvault status
```

Stack: **C++17** core · **C** PNG/CRC glue · **x86_64 asm** frame CRC · **C#** Win32 grabber.

## MUA1

Live-tested against PCSX2 Marvel Ultimate Alliance without stopping the emulator.
See `docs/MUA1_SMOKE_RESULT.md`.
