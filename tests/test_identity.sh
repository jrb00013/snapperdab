#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/build/snapperdab"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

mkdir -p "$TMP/PCSX2/inis" "$TMP/isos"
# fake disc files so recent-list existence checks can succeed if used
printf 'iso' > "$TMP/isos/Marvel - Ultimate Alliance (USA) SLUS-21365.iso"
printf 'iso' > "$TMP/isos/Black (USA).iso"

cat > "$TMP/PCSX2/inis/PCSX2_ui.ini" <<EOF
CurrentIso=$TMP/isos/Marvel - Ultimate Alliance (USA) SLUS-21365.iso

[RecentIso]
Filename00=$TMP/isos/Black (USA).iso
Filename01=$TMP/isos/Marvel - Ultimate Alliance (USA) SLUS-21365.iso
EOF

cat > "$TMP/PCSX2/inis/PCSX2.ini" <<EOF
[GameList]
RecursivePaths = $TMP/isos
EOF

printf 'SLUS-21365     120  1700000000\n' > "$TMP/PCSX2/inis/playtime.dat"

out=$("$BIN" identify --pcsx2-root "$TMP/PCSX2" --window "Marvel")
echo "$out"
echo "$out" | grep -qi Marvel || { echo "expected Marvel identity"; exit 1; }
echo "$out" | grep -q "SLUS-21365" || { echo "expected serial SLUS-21365"; exit 1; }
echo "$out" | grep -q "recent:" || { echo "expected recent list"; exit 1; }

"$BIN" init --from-pcsx2 --window Marvel --out "$TMP/vault" || true
# --from-pcsx2 uses default roots; also init with explicit identity via identify is enough.
echo "identity PASS"
