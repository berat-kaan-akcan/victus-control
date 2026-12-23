#!/bin/bash
# Presses the OMEN key's actions and checks what they ask of the power and fan services.
# Usage: dbus-run-session --config-file=bus.conf -- test_key.sh <victus-key> <victusd>
set -u
K=$1; D=$2; R=$(mktemp -d); fails=0; PPD=; FANS=; MON=
trap 'kill $PPD $FANS $MON 2>/dev/null; rm -rf "$R"' EXIT
export DBUS_SYSTEM_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS XDG_RUNTIME_DIR=$R/run; mkdir -m 700 $R/run
H=$R/sys/class/hwmon/hwmon4; T=$R/sys/class/hwmon/hwmon7
mkdir -p $H $T $R/sys/class/dmi/id; echo 8BBE >$R/sys/class/dmi/id/board_name
echo hp >$H/name; echo 2 >$H/pwm1_enable; echo 0 >$H/pwm1; echo 0 >$H/pwm2
echo coretemp >$T/name; echo "Package id 0" >$T/temp1_label; echo 50000 >$T/temp1_input
is() { if [ "$2" == "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got '$2', want '$3'"; fails=1; fi; }
daemon() { gdbus call --session -d org.victuskontrol.Daemon -o /org/victuskontrol/Daemon -m org.victuskontrol.Daemon1.$1 "$2" >/dev/null; }
mode() { gdbus call --session -d org.victuskontrol.Daemon -o /org/victuskontrol/Daemon -m org.victuskontrol.Daemon1.Status | grep -o '"fanMode":"[a-z]*"' | cut -d'"' -f4; }
$K power 2>/dev/null; is "no power service: an error" $? 1
$K fans 2>/dev/null; is "no fan service: an error" $? 1
$K 2>/dev/null; is "no action: usage" $? 2
: >$R/ppd; python3 "$(dirname "$0")/fake_power_profiles.py" $R/ppd & PPD=$!
$D --session --root $R --state $R/state.json 2>/dev/null & FANS=$!
gdbus wait --session --timeout 5 org.freedesktop.UPower.PowerProfiles; gdbus wait --session --timeout 5 org.victuskontrol.Daemon
dbus-monitor --session "interface='org.kde.osdService'" >$R/log 2>/dev/null & MON=$!; sleep 0.3
$K power; $K power; $K power
is "goes around the three modes" "$(paste -sd' ' $R/ppd)" "profile performance profile power-saver profile balanced"
daemon SetFanMode curve
$K fans; is "full speed" "$(mode)" max
$K fans; is "back to what it was" "$(mode)" curve
daemon SetFanMode max; rm $R/run/*
$K fans; is "nothing remembered: automatic" "$(mode)" auto
sleep 0.3
is "tells on the screen" "$(grep -o 'string "[a-zF].*' $R/log | grep -v victus | cut -d'"' -f2 | paste -sd,)" "performance,power-saver,balanced,Fanlar tam hızda,Fanlar eğriyle,Fanlar otomatik"
exit $fails
