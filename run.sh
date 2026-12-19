#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
make all
mkdir -p logs
if [[ -f logs/output.log ]]; then
    cp -- logs/output.log logs/previous.log
fi
./build/sentinelev "$@" 2>&1 | tee logs/output.log
