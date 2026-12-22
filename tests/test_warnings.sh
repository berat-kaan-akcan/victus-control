#!/bin/bash
# Lets a pretend computer get hot, run low and keep its graphics card awake, and checks the notifications.
# Usage: dbus-run-session --config-file=bus.conf -- test_warnings.sh <victus-memory>
set -u
W=$1; R=$(mktemp -d); fails=0; PID=; MON=
trap 'kill $PID $MON 2>/dev/null; rm -rf "$R"' EXIT
export XDG_CONFIG_HOME=$R/config DBUS_SYSTEM_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS; mkdir -p $R/config/victus-kontrol
T=$R/sys/class/hwmon/hwmon7; P=$R/sys/class/power_supply; G=$R/sys/bus/pci/devices/0000:01:00.0
mkdir -p $T $P/AC $P/BAT1 $G/power $G/drm/card0/card0-HDMI-A-1
echo coretemp >$T/name; echo "Package id 0" >$T/temp1_label; echo 50000 >$T/temp1_input
echo Mains >$P/AC/type; echo 1 >$P/AC/online; echo Battery >$P/BAT1/type; echo 15 >$P/BAT1/capacity
echo 0x10de >$G/vendor; echo 0x030000 >$G/class; echo suspended >$G/power/runtime_status; echo disconnected >$G/drm/card0/card0-HDMI-A-1/status
printf '#!/bin/bash\necho asked >>%s/asked\necho "45, 9.5, $(cat %s/util), 210, 5, 6141"\n' $R $R >$R/smi; chmod +x $R/smi; echo 0 >$R/util; : >$R/asked
is() { if [ "$2" == "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got '$2', want '$3'"; fails=1; fi; }
count() { grep -c "string \"$1" $R/log; }
soon() { for _ in $(seq 80); do [ "$(count "$2")" == 1 ] && break; sleep 0.1; done; is "$1" "$(count "$2")" 1; }
setting() { echo "{\"memoryPressureAction\":\"nothing\",\"gameMode\":false,\"warnGpuMinutes\":5,\"warnHot\":$1,\"warnBattery\":$2,\"warnGpu\":$3}" >$R/config/victus-kontrol/settings.json; }
# A hundred times faster: half a minute passes in 0.3 s, five minutes in 3 s.
start() { $W --root $R --interval 50 --speed 100 --nvidia-smi $R/smi 2>/dev/null & PID=$!; }
dbus-monitor --session "member='Notify'" >$R/log 2>/dev/null & MON=$!

setting false false false; timeout 3 $W --root $R --interval 50; is "does not run when switched off" $? 0
setting true true true; start; sleep 1
is "calm: no notification" "$(grep -c 'member=Notify' $R/log)" 0
echo 97000 >$T/temp1_input
soon "hot" "İşlemci 97 °C"
echo 0 >$P/AC/online
soon "battery low once unplugged" "Pil %15"
echo connected >$G/drm/card0/card0-HDMI-A-1/status; echo active >$G/power/runtime_status; sleep 4
is "card with a screen: not even asked" "$(cat $R/asked)" ""
echo 60 >$R/util; echo disconnected >$G/drm/card0/card0-HDMI-A-1/status; sleep 4
is "working card: asked" "$(head -1 $R/asked)" asked
is "working card: no warning" "$(count 'Ekran kartı boşuna')" 0
echo 0 >$R/util
soon "idle card" "Ekran kartı boşuna uyanık"
sleep 1
is "nothing is said twice" "$(grep -c 'member=Notify' $R/log)" 3
kill $PID; wait $PID 2>/dev/null

: >$R/log; setting false false true; start; sleep 1
is "switched off warnings stay quiet" "$(grep -c 'member=Notify' $R/log)" 0
exit $fails
