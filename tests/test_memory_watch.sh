#!/bin/bash
# Runs the memory watch against fake memory pressure on a private session bus.
# Usage: dbus-run-session -- test_memory_watch.sh <victus-memory>
set -u
W=$1; R=$(mktemp -d); fails=0; PID=; MON=
trap 'kill $PID $MON 2>/dev/null; rm -rf "$R"' EXIT
export XDG_CONFIG_HOME=$R/config; mkdir -p $R/config/victus-kontrol $R/proc/pressure
A=$R/sys/fs/cgroup/user.slice/user-$UID.slice/user@$UID.service/app.slice; mkdir -p $A/app-big-1.scope $A/app-small-2.scope
echo $((400<<20)) >$A/app-big-1.scope/memory.current; echo $((40<<20)) >$A/app-small-2.scope/memory.current
is() { if [ "$2" == "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got '$2', want '$3'"; fails=1; fi; }
clean() { : >$A/app-big-1.scope/memory.reclaim; : >$A/app-small-2.scope/memory.reclaim; }
pressure() { echo "some avg10=$1 avg60=0.00 avg300=0.00 total=0" >$R/proc/pressure/memory; }
setting() { echo "{\"memoryPressureAction\":\"$1\",\"gameMode\":false,\"warnHot\":false,\"warnBattery\":false,\"warnGpu\":false,\"warnSsd\":false}" >$R/config/victus-kontrol/settings.json; }
start() { $W --root $R --interval 100 2>/dev/null & PID=$!; }
dbus-monitor --session "member='Notify'" >$R/log 2>/dev/null & MON=$!

setting nothing; pressure 90.00; clean; timeout 3 $W --root $R --interval 100; is "does not run when switched off" $? 0
setting limit; pressure 1.00; start; sleep 0.5
is "calm: nothing happens" "$(cat $A/app-big-1.scope/memory.reclaim)" ""
pressure 40.00; sleep 0.7
is "shortage: a quarter of the largest is compressed" "$(cat $A/app-big-1.scope/memory.reclaim)" $((100<<20))
is "the others are left alone" "$(cat $A/app-small-2.scope/memory.reclaim)" ""
kill $PID; wait $PID 2>/dev/null
clean; setting notify; : >$R/log; start; sleep 0.8
is "notify: only asks" "$(cat $A/app-big-1.scope/memory.reclaim)" ""
is "notify: names the largest" "$(grep -c 'En çok yer kaplayan: big' $R/log)" 1
exit $fails
