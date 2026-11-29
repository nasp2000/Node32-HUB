#!/usr/bin/env bash
# Bench test for the TDK program sequencer against the TDK/IPG simulator.
#
#   simulator .23 is the supply, node .24 is the hub under test.
#
# What it proves:
#   1. a program saves, starts and finishes on the hub (not in the browser);
#   2. V ramps through intermediate setpoints and reaches the second target;
#   3. energy is counted, the step counter reaches the end and the reason is
#      "completed";
#   4. OUT 0 is sent at the end (simulator reports out=OFF);
#   5. STOP aborts a running program and also sends OUT 0;
#   6. start is refused (409) with allow-write off;
#   7. a step above the program limit is refused (400) by the server;
#   8. the previous settings are restored and the test program cleared.
#
# Usage: NODE=192.168.1.24 SIM=192.168.1.23 AUTH=admin:admin bash tdk_program_bench.sh
# Exit 0 only when every check passes.
set -uo pipefail
N=${NODE:-192.168.1.24}; S=${SIM:-192.168.1.23}; A="-u ${AUTH:-admin:admin}"
TMP=${TMPDIR:-/tmp}
RUN="$TMP/tdk_prog_run.ndjson"; : > "$RUN"
KA=0; KF=0
ok(){ printf "  \033[32mOK\033[0m   %s\n" "$1"; KA=$((KA+1)); }
ko(){ printf "  \033[31mFAIL\033[0m %s\n" "$1"; KF=$((KF+1)); }
check(){ if eval "$2"; then ok "$1"; else ko "$1"; fi; }

sim(){ curl -s -m 8 -X POST -H "Content-Type: text/plain" --data "$1" "http://$S/api/cmd" >/dev/null; }
cfg(){ curl -s -m 10 $A -X POST -H "Content-Type: application/x-www-form-urlencoded" --data "$1" "http://$N/api/tdk-lambda-config" >/dev/null; }
status(){ curl -s -m 8 $A "http://$N/api/tdk-lambda-status"; }
send(){ curl -s -m 10 $A -X POST -H "Content-Type: application/x-www-form-urlencoded" --data "cmd=$1" "http://$N/api/tdk-lambda-send" >/dev/null; }
progpost(){ curl -s -m 10 $A -H "Content-Type: application/json" --data "$1" "http://$N/api/tdk-program"; }

echo ".. baseline config + simulator"
BEFORE=$(curl -s -m 8 $A "http://$N/api/tdk-lambda-config")
POLL=$(echo "$BEFORE" | python3 -c "import sys,json;d=json.load(sys.stdin);print(int(d.get('poll',True)))")
POLL_S=$(echo "$BEFORE" | python3 -c "import sys,json;d=json.load(sys.stdin);print(d.get('poll_s',60))")
CSV=$(echo "$BEFORE" | python3 -c "import sys,json;d=json.load(sys.stdin);print(int(d.get('csv',True)))")
EN=$(echo "$BEFORE" | python3 -c "import sys,json;d=json.load(sys.stdin);print(int(d.get('enabled',True)))")
LISTEN=$(echo "$BEFORE" | python3 -c "import sys,json;d=json.load(sys.stdin);print(int(d.get('listen',False)))")
ALLOW=$(echo "$BEFORE" | python3 -c "import sys,json;d=json.load(sys.stdin);print(int(d.get('allow_write',False)))")

sim "tdk.sim on"; sim "tdk.fmt genh"; sim "tdk.v 0"; sim "tdk.i 0.5"
sim "tdk.load 220"; sim "tdk.out off"; sim "tdk.noise 0.005"; sim "tdk.slew 2000"; sim "tdk.drift off"
sleep 3   # let the simulator finish applying its own commands
cfg "enabled=1&listen=0&allow_write=1&poll=0"
send "DVC%3F"; sleep 2
# The program ramps from the setpoint the hub last read: wait until that is the
# simulator's 0 V, otherwise the first ramp starts from the previous run's value.
for i in $(seq 1 8); do
  VSET=$(status | python3 -c "import sys,json;print(round(json.load(sys.stdin)['values']['vSet'],2))" 2>/dev/null)
  awk "BEGIN{exit !($VSET < 0.2)}" && break
  send "DVC%3F"; sleep 1
done
echo "  start setpoint: ${VSET:-?} V"

PROG='{"program":{"name":"Bench ramp","tick_ms":1000,"repeat":1,"out_off_end":true,
 "limits":{"vmax":12,"imax":0.5,"pmax":12,"whmax":1},
 "steps":[{"v":5,"i":0.2,"ramp":4,"hold":4,"until":0,"until_val":0,"stable":0},
          {"v":10,"i":0.2,"ramp":4,"hold":4,"until":0,"until_val":0,"stable":0}]}}'

echo
echo "== 1. save the program =="
R=$(progpost "$PROG")
check "program saved" "echo '$R' | grep -q '\"success\":true'"

echo
echo "== 2. run it and watch every second =="
R=$(curl -s -m 8 $A -X POST "http://$N/api/tdk-program-start")
echo "  start: $R"
check "start accepted" "echo '$R' | grep -q '\"success\":true'"
for i in $(seq 1 30); do
  status >> "$RUN"; echo >> "$RUN"
  ST=$(tail -1 "$RUN" | python3 -c "import sys,json;d=json.load(sys.stdin);print(d['status']['program']['state'])" 2>/dev/null)
  [ "$ST" = "done" ] && break
  [ "$ST" = "aborted" ] && break
  sleep 1
done
sleep 1

python3 - "$RUN" <<'PY'
import json, sys
lines=[json.loads(l) for l in open(sys.argv[1]) if l.strip()]
prog=[l['status']['program'] for l in lines]
states=[p['state'] for p in prog]
vset=[l['values']['vSet'] for l in lines]
vmeas=[l['values']['vMeas'] for l in lines]
imeas=[l['values']['iMeas'] for l in lines]
res=[]
res.append(("saw state running", 'running' in states, ','.join(sorted(set(states)))))
res.append(("finished as done", states and states[-1]=='done', states[-1] if states else '-'))
res.append(("reached step 2/2", any(p.get('step')==2 and p.get('steps')==2 for p in prog), ''))
res.append(("V ramp passed intermediate setpoints", any(0.5 < v < 4.5 for v in vset), 'min %.2f max %.2f'%(min(vset),max(vset))))
res.append(("second target reached (>=9.8 V set)", max(vset) >= 9.8, 'max %.2f'%max(vset)))
res.append(("measured V near 10 V", max(vmeas) > 9.2, 'max %.2f'%max(vmeas)))
res.append(("measured I near load current", max(imeas) < 0.10, 'max %.3f'%max(imeas)))
res.append(("energy counted", max(p.get('energyWh',0) for p in prog) > 0.0, '%.4f Wh'%max(p.get('energyWh',0) for p in prog)))
res.append(("run time >= 14 s", max(p.get('runMs',0) for p in prog) >= 14000, '%d ms'%max(p.get('runMs',0) for p in prog)))
res.append(("reason completed", prog[-1].get('reason','')=='completed', prog[-1].get('reason','')))
bad=[r for r in res if not r[1]]
for name,cond,extra in res:
    print(("  \033[32mOK\033[0m   " if cond else "  \033[31mFAIL\033[0m ")+name+(('  '+extra) if extra else ''))
sys.exit(1 if bad else 0)
PY
if [ $? -eq 0 ]; then KA=$((KA+1)); else KF=$((KF+1)); fi

OUT=$(curl -s -m 8 "http://$S/api/log" | python3 -c "
import sys,json
t=json.load(sys.stdin)['t']
l=[x for x in t.split('\n') if x.startswith('[TDK SIM]')]
print(l[-1] if l else '')")
check "output off after the run (sim out=OFF)" "echo '$OUT' | grep -q 'out=OFF'" || true

echo
echo "== 3. STOP mid-run =="
progpost "$PROG" >/dev/null; sleep 1
curl -s -m 8 $A -X POST "http://$N/api/tdk-program-start" >/dev/null
sleep 4
curl -s -m 8 $A -X POST "http://$N/api/tdk-program-stop" >/dev/null
sleep 2
STP=$(status | python3 -c "import sys,json;d=json.load(sys.stdin);p=d['status']['program'];print(p['state'],p['reason'])")
check "state aborted after STOP" "echo '$STP' | grep -q '^aborted'"
OUT=$(curl -s -m 8 "http://$S/api/log" | python3 -c "
import sys,json
t=json.load(sys.stdin)['t']
l=[x for x in t.split('\n') if x.startswith('[TDK SIM]')]
print(l[-1] if l else '')")
check "output off after STOP" "echo '$OUT' | grep -q 'out=OFF'" || true

echo
echo "== 4. refused without allow-write =="
cfg "allow_write=0"; sleep 1
R=$(curl -s -m 8 -o "$TMP/tdk_prog_guard.json" -w '%{http_code}' $A -X POST "http://$N/api/tdk-program-start")
check "start returns 409 with writes off" "[ '$R' = '409' ]"
cfg "allow_write=1"; sleep 1

echo
echo "== 5. server refuses a step above the limit =="
BAD='{"program":{"name":"Bad","tick_ms":2000,"repeat":1,"out_off_end":true,
 "limits":{"vmax":12,"imax":0.5,"pmax":6,"whmax":1},
 "steps":[{"v":20,"i":0.1,"ramp":1,"hold":1,"until":0,"until_val":0,"stable":0}]}}'
R=$(curl -s -m 8 -o "$TMP/tdk_prog_bad.json" -w '%{http_code}' $A -H 'Content-Type: application/json' --data "$BAD" "http://$N/api/tdk-program")
check "invalid step returns 400" "[ '$R' = '400' ]"
check "reason names the limit" "grep -q 'voltage' '$TMP/tdk_prog_bad.json'"

echo
echo "== 6. clear + restore =="
R=$(progpost '{"clear":true}')
check "program cleared" "echo '$R' | grep -q '\"success\":true'"
cfg "enabled=$EN&listen=$LISTEN&allow_write=$ALLOW&poll=$POLL&poll_s=$POLL_S&csv=$CSV"
sim "tdk.v 0"; sim "tdk.out off"
echo "  config restored: enabled=$EN listen=$LISTEN allow_write=$ALLOW poll=$POLL poll_s=$POLL_S csv=$CSV"
echo "  simulator left safe: 0 V, output off"

echo
if [ $KF -eq 0 ]; then
  echo "== RESULT: $KA passed, 0 failed =="
  exit 0
fi
echo "== RESULT: $KA passed, $KF failed =="
exit 1
