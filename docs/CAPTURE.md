# Capture path

StillVault does **not** hook the GPU. It asks Windows for a window bitmap:

1. Prefer `PrintWindow(..., PW_RENDERFULLCONTENT)` for D3D/Vulkan presenters
2. Fall back to `BitBlt` from the window DC
3. Save 32-bit BMP → `stillvault ingest`

This stands beside CouchLink capture instead of fighting WGC HWND swaps.
