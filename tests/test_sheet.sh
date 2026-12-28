#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/build/snapperdab"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

python3 - <<'PY' "$TMP/a.bgra"
import struct, sys
w=h=16
px=bytearray()
for y in range(h):
  for x in range(w):
    px += bytes([x*8, y*8, 90, 255])
open(sys.argv[1],'wb').write(b'SVBGRA'+struct.pack('<II',w,h)+px)
PY

"$BIN" init --game Sheet --out "$TMP/vault"
sess=$("$BIN" session --vault "$TMP/vault" --window sheet)
"$BIN" ingest --session "$sess" --bgra "$TMP/a.bgra"
"$BIN" sheet --session "$sess"
test -f "$sess/sheet.png"
test -f "$sess/gallery.html"
"$BIN" sheet --vault "$TMP/vault"
test -f "$TMP/vault/gallery.html"
echo "sheet PASS"
