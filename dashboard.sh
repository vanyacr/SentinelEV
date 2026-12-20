#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
if ! make -s gui; then
    echo "Dashboard build failed. Check GCC, Make and the diagnostics above." >&2
    exit 1
fi
exec ./build/dashboard-server "${PORT:-8787}"
