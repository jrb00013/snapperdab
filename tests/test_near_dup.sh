#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/build/snapperdab"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

python3 - <<'PY' "$TMP"
import struct, sys, os
out = sys.argv[1]
w = h = 32

def write_bgra(path, fn):
    px = bytearray()
    for y in range(h):
        for x in range(w):
            b,g,r,a = fn(x,y)
            px += bytes([b,g,r,a])
    with open(path, 'wb') as f:
        f.write(b'SVBGRA')
        f.write(struct.pack('<II', w, h))
        f.write(px)

write_bgra(os.path.join(out, 'base.bgra'), lambda x,y: (x*7%256, y*5%256, (x+y)*3%256, 255))
# one-pixel dither: CRC changes, dHash should stay close
write_bgra(os.path.join(out, 'dither.bgra'), lambda x,y: ((x*7+ (1 if x==0 and y==0 else 0))%256, y*5%256, (x+y)*3%256, 255))
# totally different frame
write_bgra(os.path.join(out, 'other.bgra'), lambda x,y: (255-x*7%256, 255-y*5%256, 40, 255))
PY

"$BIN" init --game NearDup --out "$TMP/vault"
sess=$("$BIN" session --vault "$TMP/vault" --window near)
"$BIN" ingest --session "$sess" --bgra "$TMP/base.bgra"
out=$("$BIN" ingest --session "$sess" --bgra "$TMP/dither.bgra")
echo "$out" | grep -q SKIP || { echo "expected near-dup SKIP, got: $out"; exit 1; }
out=$("$BIN" ingest --session "$sess" --bgra "$TMP/dither.bgra" --force)
echo "$out" | grep -q KEPT || { echo "expected force KEEP, got: $out"; exit 1; }
out=$("$BIN" ingest --session "$sess" --bgra "$TMP/other.bgra")
echo "$out" | grep -q KEPT || { echo "expected distinct KEEP, got: $out"; exit 1; }
echo "near-dup PASS"
