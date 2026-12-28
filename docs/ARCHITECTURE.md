# Architecture

```
Linux X11 / Wayland grim ─┐
                          ├─ BGRA → CRC + dHash → PNG vault
WinGrab GDI/WGC stream  ─┘
                 ↑
            asm crc32
            F8 / Share / k  → force keep
```

`identify` fills vault `manifest.json` from PCSX2 process args, recent ISOs, and the window title.
