#!/bin/bash
# Runs the real daemon against a fake hardware tree on a private session bus.
# Usage: dbus-run-session -- test_daemon.sh <victusd>
set -u
D=$1; R=$(mktemp -d); H=$R/sys/class/hwmon/hwmon4; fails=0
trap 'kill $PID 2>/dev/null; rm -rf "$R"' EXIT
mkdir -p $H $R/sys/class/hwmon/hwmon7 $R/sys/class/dmi/id
echo 8BBE >$R/sys/class/dmi/id/board_name
echo hp >$H/name; echo 2 >$H/pwm1_enable; echo 96 >$H/pwm1; echo 96 >$H/pwm2
B=$R/sys/devices/platform/victus-battery/charge_mode; C=$R/sys/class/power_supply/BAT1/capacity; L=$R/sys/class/leds/hp::kbd_zoned_backlight-left
mkdir -p $(dirname $B) $(dirname $C) $L; echo auto >$B; echo Battery >$(dirname $C)/type; echo 60 >$C
echo 0 >$L/brightness; echo 0 0 0 >$L/multi_intensity
T=$R/sys/class/hwmon/hwmon7; echo coretemp >$T/name; echo "Package id 0" >$T/temp1_label; echo 50000 >$T/temp1_input
call() { gdbus call --session --dest org.victuskontrol.Daemon --object-path /org/victuskontrol/Daemon --method org.victuskontrol.Daemon1."$@"; }
is() { if [ "$2" == "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got '$2', want '$3'"; fails=1; fi; }
W=$R/sys/class/powercap/intel-rapl-mmio:0; mkdir -p $W; echo package-0 >$W/name; echo 115000000 | tee $W/constraint_{0,1}_power_limit_uw >/dev/null
AC=$R/sys/class/power_supply/AC; mkdir -p $AC; echo Mains >$AC/type; echo 1 >$AC/online
printf '#!/bin/bash\necho "$*" >>%s\n' $R/smi.log >$R/smi; chmod +x $R/smi; : >$R/smi.log
watts() { echo $(($(cat $W/constraint_0_power_limit_uw) / 1000000)); }
fail() { $D --failsafe --root $R --state $R/state.json --nvidia-smi $R/smi; }
run() { $D --session --root $R --state $R/state.json --nvidia-smi $R/smi & PID=$!; gdbus wait --session --timeout 5 org.victuskontrol.Daemon; }

run
is "starts on auto" "$(cat $H/pwm1_enable)" 2
is "low battery charges" "$(cat $B)" auto
is "keyboard light comes back" "$(cat $L/brightness)" 255
is "accepts fixed speed" "$(call ApplySettings '{"fanMode":"fixed","fixedRpm1":3200,"fixedRpm2":3500,"fanFailsafe":"max","keyboardColor":"#ff0000","chargeStop":70}')" "('',)"
is "manual mode" "$(cat $H/pwm1_enable)" 1
is "fan 1 speed" "$(cat $H/pwm1)" 141
is "fan 2 speed" "$(cat $H/pwm2)" 154
is "rejects junk" "$(call ApplySettings 'junk')" "('settings are not valid JSON',)"
is "no graphics card" "$(call GraphicsUse | grep -o '"present":[a-z]*')" '"present":false'
is "no health without a reading" "$(call BatteryHealth)" "('[]',)"
echo 52500000 >$(dirname $C)/energy_full; echo 70000000 >$(dirname $C)/energy_full_design; sleep 2.3
is "notes the battery health" "$(call BatteryHealth)" "('[{\"day\":\"$(date +%F)\",\"percent\":75}]',)"
is "refuses an unknown fan mode" "$(call SetFanMode warp)" "('unknown fan mode',)"
call SetFanMode max >/dev/null; is "changes only the fan mode" "$(cat $H/pwm1_enable) $(grep -c '"fixedRpm1": 3200' $R/state.json)" "0 1"
call SetFanMode fixed >/dev/null; is "and back" "$(cat $H/pwm1_enable) $(cat $H/pwm1)" "1 141"
is "keyboard colour" "$(cat $L/multi_intensity)" "255 0 0"
is "a missing cache switch is reported" "$(call DropCaches)" "('could not empty the disk cache',)"
mkdir -p $R/proc/sys/vm; : >$R/proc/sys/vm/drop_caches
is "empties the disk cache" "$(call DropCaches) $(cat $R/proc/sys/vm/drop_caches)" "('',) 3"
# A game's fan mode ends with the program that asked for it: the call below leaves the bus at once.
is "refuses an unknown game mode" "$(call SetGameFans warp)" "('unknown fan mode',)"
is "accepts a game mode" "$(call SetGameFans max)" "('',)"
sleep 0.3; is "it ends when the caller is gone" "$(cat $H/pwm1_enable)" 1
python3 "$(dirname "$0")/hold_game_fans.py" & HOLD=$!; sleep 1
is "a caller that stays keeps full speed" "$(cat $H/pwm1_enable)" 0
is "the chosen mode is not overwritten" "$(call Status | grep -o '"fanMode":"[^"]*"')" '"fanMode":"fixed"'
is "and not stored" "$(grep -c '"fanMode": "fixed"' $R/state.json)" 1
kill -KILL $HOLD; wait $HOLD 2>/dev/null; sleep 0.3
is "a killed caller gives the fans back" "$(cat $H/pwm1_enable)" 1
echo 70 >$C; echo 96000 >$T/temp1_input; sleep 2.3
is "charging pauses at the limit" "$(cat $B)" inhibit
is "overheat forces max" "$(cat $H/pwm1_enable)" 0
echo 50000 >$T/temp1_input; sleep 2.3
is "back to manual when cool" "$(cat $H/pwm1_enable)" 1
mv $T/temp1_input $T/gone; sleep 2.3
is "lost sensor means auto" "$(cat $H/pwm1_enable)" 2
mv $T/gone $T/temp1_input; sleep 2.3
kill -TERM $PID; wait $PID
is "clean stop returns to auto" "$(cat $H/pwm1_enable)" 2
SERVICE_RESULT=success $D --failsafe --root $R --state $R/state.json
is "stopping resumes charging" "$(cat $B)" auto
run; sleep 0.3
is "remembers settings" "$(cat $H/pwm1_enable)" 1
is "remembers the charge limit" "$(cat $B)" inhibit
kill -KILL $PID; wait $PID 2>/dev/null
SERVICE_RESULT=signal $D --failsafe --root $R --state $R/state.json
is "crash uses the chosen failsafe" "$(cat $H/pwm1_enable)" 0
SERVICE_RESULT=success $D --failsafe --root $R --state $R/state.json
is "normal stop is always auto" "$(cat $H/pwm1_enable)" 2
G=$R/sys/bus/pci/devices/0000:01:00.0; mkdir -p $G/power $G/drm/renderD129 $R/dev/dri $R/proc/50/fd; echo 0x10de >$G/vendor; echo 0x030000 >$G/class
echo suspended >$G/power/runtime_status; touch $R/dev/nvidia0 $R/dev/nvidiactl $R/dev/dri/renderD129
echo chrome >$R/proc/50/comm; echo "0::/user.slice/user@1000.service/app.slice/app-Chrome-50.scope" >$R/proc/50/cgroup; ln -s /dev/nvidia0 $R/proc/50/fd/9
run; : >$R/smi.log
is "sees who has the graphics card open" "$(call GraphicsUse | grep -oE '"(holders":[^]]*\]|asleep":[a-z]*|watching":[a-z]*)' | tr '\n' ' ')" '"asleep":true "holders":[{"program":"chrome","unit":"app-Chrome-50.scope"}] "watching":true '
echo active >$G/power/runtime_status; sleep 2.3
is "counts a wake" "$(call GraphicsUse | grep -oE '"(count":[0-9]*|asleep":[a-z]*)' | tr '\n' ' ')" '"asleep":false "count":1 '
is "no power limit at first" "$(watts) $(cat $R/smi.log)" "115 "
call ApplySettings '{"cpuLimit":true,"cpuWatts":45,"cpuWattsBattery":20,"gpuLimit":true,"gpuMaxMhz":1500}' >/dev/null; sleep 0.3
is "limits both" "$(watts) $(cat $R/smi.log)" "45 -lgc 210,1500"
echo 0 >$AC/online; sleep 2.3; is "battery has its own limit" "$(watts)" 20
kill -KILL $PID; wait $PID 2>/dev/null; : >$R/smi.log; SERVICE_RESULT=signal fail
is "a crash lifts both" "$(watts) $(cat $R/smi.log)" "115 -rgc"
run; sleep 0.3; is "they come back" "$(watts)" 20
: >$R/smi.log; call ApplySettings '{}' >/dev/null; sleep 0.3; is "switching off lifts both" "$(watts) $(cat $R/smi.log)" "115 -rgc"
# Keyboard effects: the colour moves, the brightness does not, and it stops on battery.
colours() { for i in 1 2 3 4 5 6 7 8; do echo "$(cat $L/multi_intensity)"; sleep 0.12; done | sort -u | wc -l; }
echo 1 >$AC/online; sleep 2.3
call ApplySettings '{"keyboardEffect":"breathe","keyboardSpeed":"fast","keyboardColor":"#ff0000","keyboardBrightness":60}' >/dev/null
N=$(colours); is "the light breathes" "$((N >= 5)) $(cat $L/brightness)" "1 153"
is "in the chosen colour" "$(cut -d' ' -f2- $L/multi_intensity)" "0 0"
echo 0 >$AC/online; sleep 2.3; is "and rests on battery" "$(colours) $(cat $L/multi_intensity)" "1 255 0 0"
echo 1 >$AC/online; sleep 3.5; N=$(colours); is "goes on with the charger" "$((N >= 5))" 1
kill -TERM $PID; wait $PID; is "stopping leaves the full light" "$(cat $L/multi_intensity)" "255 0 0"
exit $fails
