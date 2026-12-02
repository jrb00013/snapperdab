#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
"$ROOT/build/stillvault" init --game Demo --out /tmp/stillvault-demo
sess=$("$ROOT/build/stillvault" session --vault /tmp/stillvault-demo)
echo "session $sess"
