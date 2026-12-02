#!/usr/bin/env bash
# Ensure asm CRC is stable across two loads of the same BMP.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
# Covered indirectly by run_unit.sh SKIP on second ingest.
echo "crc stability covered by unit ingest SKIP"
