# StillVault Design

## 1. Reframe (Locksmith)

Recording full video of an ISO session is the wrong question. The underutilized
resource is already on screen: the emulator's render window, updating at 60 Hz
with huge stretches of identical frames. Capture **stills**, keep only what
**changed**.

## 2. Outsider Loop

Don't fight the capture stack (WGC/F11/CouchLink). Stand beside it: BitBlt /
PrintWindow the HWND, hash each frame with a tiny asm CRC32, skip duplicates.
ISO nights become a browseable contact sheet, not a multi-GB mkv.

## 3. System Fix

A vault layout that outlives any one stream:

```
vault/
  manifest.json          # game, iso hint, created_at
  sessions/<id>/
    meta.json            # interval, window title, counts
    frames/000001.png
    frames/000002.png
    index.csv            # seq,crc,path,ts_ms,kept
```

## Modules

| Module | Lang | Role |
|--------|------|------|
| `core/vault` | C++ | layout, manifest, session |
| `core/png_write` | C | stb_image_write wrapper |
| `asm/frame_crc32` | asm | fast BGRA CRC for dedupe |
| `capture/ingest` | C++ | BGRA → vault |
| `WinGrab` | C# | HWND BitBlt → BGRA/BMP |
| `cli` | C++ | `init` / `grab` / `ingest` / `status` |
