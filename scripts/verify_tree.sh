#!/usr/bin/env bash
set -euo pipefail
test -f include/snapperdab/vault.hpp
test -f src/asm/frame_crc32.S
test -f src/capture/x11_grab.cpp
test -f tools/wingrab/WinGrab.cs
echo "tree OK"
