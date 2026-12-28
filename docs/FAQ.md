# FAQ

**Why not record video?** ISO nights are mostly duplicate frames.
**F11 fullscreen?** Prefer windowed/borderless; exclusive modes can blank GDI/X11 grabs.
**How do I keep a moment on purpose?** F8, DualSense Share/Create, or `k`/Enter in the grab terminal.
**Near-dup skipped a frame I wanted?** Re-run with `--exact`, or force-keep next time. `--hamming 0` is CRC-only in practice for hash ties.
**Linux native?** Yes. `grab --backend linux` uses X11 on this machine.
