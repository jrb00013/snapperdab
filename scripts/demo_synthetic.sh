#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
"$ROOT/build/snapperdab" init --game Demo --out /tmp/snapperdab-demo
sess=$("$ROOT/build/snapperdab" session --vault /tmp/snapperdab-demo)
echo "session $sess"
