#!/usr/bin/env bash
set -euo pipefail
make -C "$(dirname "$0")/.."
mkdir -p "$HOME/.local/bin"
cp "$(dirname "$0")/../build/stillvault" "$HOME/.local/bin/"
echo "installed ~/.local/bin/stillvault"
