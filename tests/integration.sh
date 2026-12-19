#!/usr/bin/env bash
# Run in an isolated directory so tests never replace a user's drive logs.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
bin=$root/${1:-build/sentinelev}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
ln -s "$root/scenarios" scenarios
trap 'echo "integration failure at line $LINENO: $BASH_COMMAND" >&2' ERR
run_case() { "$bin" "$@" >out; }
event_matches() { grep -Eq "^$1" logs/events.log; }
output_contains() { grep -Fq "$1" out; }
reject_input() {
    if "$bin" "$@" >out 2>err; then
        echo "unexpected success: $*" >&2
        exit 1
    fi
    test -s err
    test ! -s out
    if grep -Eq "Sanitizer|runtime error" err; then cat err >&2; exit 1; fi
}

run_case
output_contains 'Drive summary | 71 observations | 70 one-second intervals'
test "$(grep -c '^SentinelEV ' out)" = 15
test "$(wc -l <logs/gps.csv)" = 16
awk '$2=="DECISION" {if ($1 != n++) exit 1} END {if(n!=71) exit 1}' logs/events.log
if grep -q $'\033' out logs/events.log logs/gps.csv; then exit 1; fi
event_matches '0 DECISION state=CRUISE request=40.00 target=40.00 actual=0.00 pwm=0.00 .*music=on'
if [[ ${2:-} == smoke ]]; then
    echo 'PASS integrated smoke'
    exit 0
fi

groups=0
passed() { groups=$((groups+1)); echo "PASS $groups $1"; }
passed 'startup, observations and plain logs'
event_matches '1 DECISION .*pwm=85.33 soc=79.4444'
event_matches '10 DECISION .*request=90.00 .*pwm=100.00'
event_matches '19 DECISION .*flags=0x01'
output_contains 'overspeed'
passed 'PID saturation, charge and overspeed'
event_matches '20 FUSION distance=18.20 ttc=1.82'
event_matches '20 DECISION state=BRAKE .*pwm=0.00 .*delta=\+0.5000 .*music=muted'
event_matches '30 DECISION state=CRUISE .*music=on'
output_contains 'Obstacle fused 18.20 m  |  TTC 1.8200 s'
passed 'fusion, braking, regeneration and release'
event_matches '25 CLOSE cell=\(4,7\)'
event_matches '25 PLAN from=\(0,4\) status=found moves=18'
grep -Fxq '25,0,4,12.9340,77.5360' logs/gps.csv
grep -Fxq '70,2,1,12.9350,77.5345' logs/gps.csv
output_contains '11 moves | final (2,1) | travel incomplete'
passed 'closure, replan, hold and real final GPS'
event_matches '35 V2V BRAKE until=40'
for t in {35..39}; do event_matches "$t DECISION state=SLOW .*target=20.00"; done
event_matches '40 DECISION state=CRUISE .*target=90.00'
passed 'V2V interval and expiry'
event_matches '45 FAN on'
event_matches '50 FAN off'
event_matches '55 DTC P0A7E latched'
event_matches '55 DECISION state=STOPPED .*actual=0.00 pwm=0.00'
event_matches '60 CLEAR denied'
event_matches '65 DTC P0A7E cleared'
event_matches '65 CLEAR accepted'
event_matches '65 DECISION state=CRUISE'
output_contains 'DTC      P0A7E'
grep -A4 '^OBD at 60 s' out >obd
diff -u - obd <<'OBD'
OBD at 60 s
0x0D speed: 0.00 km/h
0x05 coolant: 78.0 C
0x5B charge: 59.09%
Faults: P0A7E
OBD
passed 'thermal, OBD order, hot denial and cool clear'
grep ' REJECT ' logs/events.log >rejections
diff -u - rejections <<'CAN'
15 REJECT id=0x666 reason=unknown
15 REJECT id=0x101 reason=length
16 REJECT id=0x101 reason=flood
16 REJECT id=0x101 reason=flood
16 REJECT id=0x101 reason=flood
17 REJECT id=0x101 reason=checksum
CAN
output_contains 'accepted 222 | rejected 6'
passed 'malformed CAN and exact rejection order'
cp out baseline
cp logs/events.log events
cp logs/gps.csv gps
run_case --scenario scenarios/default.csv
cmp out baseline
cmp logs/events.log events
cmp logs/gps.csv gps
passed 'byte-identical replay of all three streams'
run_case --soc 21
event_matches '2 DECISION state=CRUISE .*soc=19.8889 .*flags=0x02'
event_matches '3 DECISION state=SLOW .*target=30.00'
event_matches '35 DECISION .*target=20.00 .*flags=0x0a'
event_matches '40 DECISION .*target=30.00'
run_case --scenario scenarios/low-battery.csv --soc 21
event_matches '3 DECISION state=SLOW .*target=30.00'
passed '21 percent default and sustained demand'
run_case --scenario scenarios/sensor-failure.csv
event_matches '11 DECISION state=CRUISE'
event_matches '12 DECISION state=STOPPED .*pwm=0.00 .*flags=0x20'
event_matches '13 DECISION state=CRUISE'
passed 'watchdog age three and recovery'
run_case --scenario scenarios/combined-faults.csv --soc 19
event_matches '20 DECISION state=STOPPED .*flags=0x1e .*reason=battery fault'
event_matches '23 CLEAR denied'
event_matches '23 DECISION state=STOPPED .*flags=0x3e'
event_matches '25 DECISION state=BRAKE'
passed 'combined faults and stale clear denial'
run_case --soc 19 --scenario scenarios/priority.csv
event_matches '0 DECISION state=STOPPED .*flags=0x1e'
event_matches '1 DECISION state=BRAKE .*flags=0x0e'
event_matches '2 DECISION state=SLOW .*target=20.00 .*flags=0x0a'
event_matches '5 DECISION state=SLOW .*target=30.00 .*flags=0x02'
passed 'battery > obstacle > V2V > low charge > driver'
run_case --soc 20 --scenario scenarios/thresholds.csv
event_matches '0 FUSION distance=20.00 ttc=2.00'
event_matches '1 FUSION distance=19.99 ttc=1.9990'
event_matches '0 DECISION state=CRUISE .*flags=0x00'
event_matches '1 DECISION state=BRAKE .*fan=1'
event_matches '2 DECISION state=STOPPED .*fan=1'
event_matches '3 DECISION state=STOPPED .*fan=0'
event_matches '4 CLEAR accepted'
if grep -Eq '^[2-9] FUSION ' logs/events.log; then exit 1; fi
passed 'TTC boundary, nonclosing range, exact SOC and temperature thresholds'
run_case --scenario scenarios/no-path.csv
event_matches '5 PLAN .*status=no-path'
output_contains '0 moves | final (0,0) | travel incomplete'
passed 'unreachable goal'
for invalid in nan inf -1 100.01 21x ''; do reject_input --soc "$invalid"; done
reject_input --scenario scenarios/malformed.csv
reject_input --scenario missing.csv
reject_input --unknown
reject_input --soc 1 --soc 2
reject_input --scenario
passed 'invalid CLI and malformed CSV rejected'
mv logs/gps.csv saved.csv
ln -s /dev/full logs/gps.csv
if "$bin" >out 2>err; then exit 1; fi
grep -Fq 'dashboard or GPS' err
if grep -q 'Drive summary' out; then exit 1; fi
passed 'required GPS write failure aborts before summary'
echo "$groups integration groups passed"
