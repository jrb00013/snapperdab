#!/usr/bin/env bash
# Smoke-test Snapperdab against a live PCSX2 Marvel Ultimate Alliance window.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="$ROOT/build/snapperdab"
VAULT="${SNAPPERDAB_TEST_VAULT:-/tmp/snapperdab-mua1-$$}"
WINDOW="${SNAPPERDAB_WINDOW:-Marvel}"

[[ -x "$BIN" ]] || { echo "build snapperdab first"; exit 1; }

# Confirm MUA1 is up (do not launch/kill it).
title="$(powershell.exe -NoProfile -Command "(Get-Process pcsx2-qt -EA SilentlyContinue).MainWindowTitle" | tr -d '\r')"
echo "pcsx2 title: $title"
echo "$title" | grep -qi Marvel || { echo "MUA1/PCSX2 window not found — refusing to disturb stack"; exit 2; }

rm -rf "$VAULT"
"$BIN" init --game "Marvel - Ultimate Alliance" --iso "Marvel - Ultimate Alliance (USA).iso" --out "$VAULT"
"$BIN" grab --vault "$VAULT" --window "$WINDOW" --interval-ms 400 --count "${SNAPPERDAB_SMOKE_COUNT:-5}" --no-share --hotkey none
"$BIN" status --vault "$VAULT"

kept=$(find "$VAULT/sessions" -name '*.png' | wc -l)
echo "kept_pngs=$kept"
[[ "$kept" -ge 1 ]] || { echo "expected at least one PNG"; exit 3; }
echo "MUA1 smoke PASS vault=$VAULT"
