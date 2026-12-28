#!/usr/bin/env bash
# Capture a live X11 window without touching the emulator.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/build/snapperdab"
WINDOW="${SNAPPERDAB_WINDOW:-}"
VAULT="${SNAPPERDAB_TEST_VAULT:-/tmp/snapperdab-linux-$$}"

[[ -x "$BIN" ]] || { echo "build snapperdab first"; exit 1; }
[[ -n "${DISPLAY:-}" ]] || { echo "DISPLAY unset — skip linux smoke"; exit 0; }

if [[ -z "$WINDOW" ]]; then
  WINDOW=$(python3 - <<'PY'
import subprocess, re
tree = subprocess.check_output(["xwininfo", "-root", "-tree"], text=True, stderr=subprocess.DEVNULL)
import sys, re
best = None
score_best = 0
skip = ("mutter", "guard window", "desktop", "gnome-shell")
prefer_needles = ("firefox", "pcsx2", "cursor", "marvel")
for line in tree.splitlines():
    m = re.search(r"\"([^\"]+)\".*?(\d+)x(\d+)\+", line)
    if not m:
        continue
    title, w, h = m.group(1), int(m.group(2)), int(m.group(3))
    if w < 200 or h < 200:
        continue
    low = title.lower()
    if any(s in low for s in skip) or title.startswith("@!"):
        continue
    prefer = 1 if any(s in low for s in prefer_needles) else 0
    score = prefer * 10**12 + w * h
    if score > score_best:
        score_best = score
        best = title
print(best or "")
PY
)
fi
[[ -n "$WINDOW" ]] || { echo "no X11 window title found"; exit 2; }

rm -rf "$VAULT"
"$BIN" init --game "linux-smoke" --out "$VAULT"
"$BIN" grab --vault "$VAULT" --window "$WINDOW" --backend linux --interval-ms 80 --count 3 --no-share --hotkey none
"$BIN" status --vault "$VAULT"
kept=$(find "$VAULT/sessions" -path '*/frames/*.png' | wc -l)
echo "kept_pngs=$kept window=$WINDOW"
[[ "$kept" -ge 1 ]] || { echo "expected at least one PNG"; exit 3; }
echo "linux smoke PASS vault=$VAULT"
