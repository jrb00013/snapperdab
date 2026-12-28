# ADR 0003: Windows grabber as companion
## Status
Accepted (updated 0.2.0)
## Decision
Ship C# WinGrab separately so the C++ core builds cleanly on Linux/WSL.
WinGrab streams BGRA (`SVFR`) and may try WGC after the HWND stays stable.
Native Linux capture lives in-process (`src/capture/x11_grab.cpp`).
