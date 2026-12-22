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
run() { $D --session --root $R --state $R/state.json & PID=$!; gdbus wait --session --timeout 5 org.victuskontrol.Daemon; }

run
is "starts on auto" "$(cat $H/pwm1_enable)" 2
is "low battery charges" "$(cat $B)" auto
is "keyboard light comes back" "$(cat $L/brightness)" 255
is "accepts fixed speed" "$(call ApplySettings '{"fanMode":"fixed","fixedRpm1":3200,"fixedRpm2":3500,"fanFailsafe":"max","keyboardColor":"#ff0000","chargeStop":70}')" "('',)"
is "manual mode" "$(cat $H/pwm1_enable)" 1
is "fan 1 speed" "$(cat $H/pwm1)" 141
is "fan 2 speed" "$(cat $H/pwm2)" 154
is "rejects junk" "$(call ApplySettings 'junk')" "('settings are not valid JSON',)"
is "keyboard colour" "$(cat $L/multi_intensity)" "255 0 0"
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
exit $fails
