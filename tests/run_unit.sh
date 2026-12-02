#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/build/snapperdab"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# Synthetic 2x2 BGRA BMP (bottom-up)
python3 - <<'PY' "$TMP/a.bmp"
import struct, sys
path = sys.argv[1]
w, h = 2, 2
# BGRA pixels top-left red, etc — store bottom-up for BMP
pixels = bytes([
  0,0,255,255,  0,255,0,255,   # bottom row: blue, green
  255,0,0,255,  255,255,255,255 # top row: red, white
])
row = 8
off = 54
size = off + row * h
hdr = bytearray(54)
hdr[0:2] = b'BM'
struct.pack_into('<I', hdr, 2, size)
struct.pack_into('<I', hdr, 10, off)
struct.pack_into('<I', hdr, 14, 40)
struct.pack_into('<i', hdr, 18, w)
struct.pack_into('<i', hdr, 22, h)
struct.pack_into('<H', hdr, 26, 1)
struct.pack_into('<H', hdr, 28, 32)
open(path,'wb').write(hdr + pixels)
PY

"$BIN" init --game "UnitTest" --iso "test.iso" --out "$TMP/vault"
sess=$("$BIN" session --vault "$TMP/vault" --window unit)
"$BIN" ingest --session "$sess" --bmp "$TMP/a.bmp"
"$BIN" ingest --session "$sess" --bmp "$TMP/a.bmp"   # should SKIP
"$BIN" ingest --session "$sess" --bmp "$TMP/a.bmp" --force
kept=$(find "$sess/frames" -name '*.png' | wc -l)
[[ "$kept" == "2" ]] || { echo "expected 2 kept got $kept"; exit 1; }
"$BIN" status --vault "$TMP/vault"
echo "unit PASS"
