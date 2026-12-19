#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
make -s all
mkdir -p logs
if [[ -f logs/output.log ]]; then
    cp -- logs/output.log logs/previous.log
fi
for option in "$@"; do
    if [[ $option == --live && -t 2 ]]; then
        # The terminal uses stderr. stdout is the same plain transcript as a normal run.
        exec ./build/sentinelev "$@" >logs/output.log
    fi
done
./build/sentinelev "$@" | tee logs/output.log
