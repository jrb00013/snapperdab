# Capture path

Snapperdab does **not** hook the GPU. It asks the window system for pixels.

## Linux (native)

1. Find a viewable X11 window whose title contains the needle
2. Prefer MIT-SHM `XShmGetImage`, else `XGetImage`
3. Convert the visual masks to BGRA and ingest in-process

Wayland-only sessions call `grim` and decode the PNG.

## Windows

1. Prefer `PrintWindow(..., PW_RENDERFULLCONTENT)` for D3D/Vulkan presenters
2. Fall back to `BitBlt` from the window DC
3. Stream BGRA records (`SVFR`) to the core — no BMP hop
4. If `--win-backend auto|wgc` and the HWND has been stable for 3 grabs, try Windows Graphics Capture; on failure use GDI

This stands beside any overlay or streamer instead of fighting HWND swaps.

Exclusive fullscreen can still blank GDI grabs; prefer windowed/borderless.
