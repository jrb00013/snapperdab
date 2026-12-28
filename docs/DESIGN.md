# Snapperdab Design

## 1. Reframe (Locksmith)

Recording full video of an ISO session is the wrong question. The underutilized
resource is already on screen: the emulator's render window, updating at 60 Hz
with huge stretches of identical frames. Capture **stills**, keep only what
**changed**.

## 2. Outsider Loop

Stand beside the emulator: native X11 on Linux, PrintWindow/WGC on Windows.
Hash each frame with asm CRC32 and a dHash, skip duplicates and near-duplicates.
ISO nights become a browseable contact sheet, not a multi-GB mkv.

## 3. System Fix

A vault layout that outlives any one stream:

```
vault/
  manifest.json          # game, iso hint, serial, created_at
  sessions/<id>/
    meta.json            # interval, window title, counts
    frames/000001.png
    frames/000002.png
    index.csv            # seq,crc,path,ts_ms,kept,phash,reason
    sheet.png
    gallery.html
```

## Modules

| Module | Lang | Role |
|--------|------|------|
| `core/vault` | C++ | layout, manifest, session |
| `core/png_write` | C | BGRA → PNG |
| `core/png_read` | C++ | PNG → BGRA for sheets |
| `asm/frame_crc32` | asm | fast BGRA CRC for exact dedupe |
| `core/phash` | C++ | dHash near-dup |
| `core/identity` | C++ | PCSX2 ISO / serial fingerprint |
| `capture/x11_grab` | C++ | native Linux window grab |
| `capture/ingest` | C++ | BGRA → vault |
| `WinGrab` | C# | HWND GDI / optional WGC → BGRA stream |
| `input/force_keep` | C++ | F8, DualSense Share, stdin |
| `cli` | C++ | `init` / `identify` / `grab` / `sheet` / `status` |
