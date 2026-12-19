#!/usr/bin/env bash
# Rebuild both configurations. Keep instrumentation out of the normal binaries.
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
mkdir -p build
make -B test
flags='-std=c11 -Wall -Wextra -Wpedantic -Werror -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie'
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 make -B test \
    CFLAGS="$flags" BIN=build/sentinelev_san CONTROL_TEST=build/test_control_san \
    CAN_TEST=build/test_can_san PLATFORM_TEST=build/test_platform_san \
    REPLAY_TEST=build/test_replay_san NAV_TEST=build/test_navigation_san \
    DASH_TEST=build/test_dashboard_san
if ! command -v valgrind >/dev/null; then
    echo 'Valgrind unavailable, Memcheck skipped' >&2
    exit 0
fi
check_memory() {
    local name=$1
    shift
    valgrind --track-fds=yes --leak-check=full --errors-for-leak-kinds=all \
        --error-exitcode=99 "$@" >"build/$name.stdout" 2>"build/$name.memcheck"
    grep -q 'ERROR SUMMARY: 0 errors' "build/$name.memcheck"
    if grep -E 'Open file descriptor|ERROR SUMMARY: [1-9]|in use at exit: [1-9]' "build/$name.memcheck"; then
        echo "Check build/$name.memcheck" >&2
        return 1
    fi
    echo "PASS Memcheck $name"
}
for suite in control can platform replay navigation dashboard; do
    check_memory "$suite" "./build/test_$suite"
done
# Keep the presentation logs intact during Memcheck.
mkdir -p build/memcheck-drive
(
    cd build/memcheck-drive
    ln -sfn ../../scenarios scenarios
    mkdir -p build
    check_memory baseline ../sentinelev
    check_memory low ../sentinelev --soc 21
    check_memory faults ../sentinelev --scenario scenarios/combined-faults.csv --soc 19
)
