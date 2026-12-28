# Snapperdab

**Still-image gameplay vault for ISO / emulator sessions.**

Born from late-night ISO co-op (Marvel Ultimate Alliance on PCSX2):
video is heavy and ephemeral — **stills are the durable memory** of a session.

Snapperdab grabs a game window, skips identical and near-identical frames,
and stores PNGs in a dated vault keyed by game title / ISO identity.

```
snapperdab identify --window Marvel
snapperdab init --from-pcsx2 --window Marvel --out ~/vaults/mua1
snapperdab grab --vault ~/vaults/mua1 --window Marvel --interval-ms 500
# F8, DualSense Share/Create, or k/Enter force-keeps a still
# Ctrl-C ends the session and writes gallery.html
snapperdab sheet --vault ~/vaults/mua1
snapperdab status --vault ~/vaults/mua1
```

Stack: **C++17** core · **C** PNG glue · **x86_64 asm** frame CRC · **native X11** grab · **C#** Win32/WGC grabber.

## Capture

- Linux: in-process X11 (`XShmGetImage` / `XGetImage`). Wayland falls back to `grim`.
- Windows / WSL: `WinGrab.exe` streams BGRA (`SVFR`) with no BMP hop.
- `--backend auto|linux|windows`. Auto prefers native Linux, then WinGrab.
- Windows `--win-backend auto|gdi|wgc`: WGC is tried after the HWND stays stable; GDI PrintWindow/BitBlt is the fallback.

## Dedupe

- Exact CRC32 (asm) skips identical frames.
- dHash near-dup (`--hamming`, default 4) skips emulator dither / HUD ticks.
- `--exact` restores CRC-only. `--force`, F8, Share, or `k` keep a still anyway.

## Identity

`identify` / `init --from-pcsx2` read, in order: live PCSX2 process ISO, window title,
wx `PCSX2_ui.ini` `[RecentIso]`, Qt `PCSX2.ini` game-list folders, and `playtime.dat`.

## MUA1

Live-tested against PCSX2 Marvel Ultimate Alliance without stopping the emulator.
See `docs/MUA1_SMOKE_RESULT.md`. Native Linux smoke: `make linux-smoke`.
