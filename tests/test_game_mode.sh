#!/bin/bash
# Starts and ends pretend games and checks what the watcher asks of the power and fan services.
# Usage: dbus-run-session --config-file=bus.conf -- test_game_mode.sh <victus-memory> <victusd>
set -u
W=$1; D=$2; HERE=$(dirname "$0"); R=$(mktemp -d); fails=0; PID=; PPD=; FANS=; MON=
trap 'kill $PID $PPD $FANS $MON 2>/dev/null; rm -rf "$R"' EXIT
export XDG_CONFIG_HOME=$R/config DBUS_SYSTEM_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS; mkdir -p $R/config/victus-kontrol $R/proc
H=$R/sys/class/hwmon/hwmon4; T=$R/sys/class/hwmon/hwmon7; AC=$R/sys/class/power_supply/AC
mkdir -p $H $T $AC $R/sys/class/dmi/id; echo 8BBE >$R/sys/class/dmi/id/board_name; echo Mains >$AC/type; echo 1 >$AC/online
echo hp >$H/name; echo 2 >$H/pwm1_enable; echo 0 >$H/pwm1; echo 0 >$H/pwm2
echo coretemp >$T/name; echo "Package id 0" >$T/temp1_label; echo 50000 >$T/temp1_input
is() { if [ "$2" == "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got '$2', want '$3'"; fails=1; fi; }
# Waits for the expected state instead of a fixed time, so a busy computer does not fail the test.
soon() { for _ in $(seq 60); do [ "$($2)" == "$3" ] && break; sleep 0.1; done; is "$1" "$($2)" "$3"; : >$R/ppd; }
state() { echo "$(paste -sd' ' $R/ppd) $(fan)"; }
setting() { echo "{\"memoryPressureAction\":\"nothing\",\"warnHot\":false,\"warnBattery\":false,\"warnGpu\":false,\"warnSsd\":false$1}" >$R/config/victus-kontrol/settings.json; }
agent() { gdbus call --session --dest org.victuskontrol.Agent --object-path /org/victuskontrol/Agent --method org.victuskontrol.Agent1.$1 2>/dev/null; }
play() { mkdir -p $R/proc/77; printf 'reaper\0SteamLaunch\0AppId=1\0--\0/s/steamapps/common/%s/run\0' "$1" >$R/proc/77/cmdline; }
quit() { rm -r $R/proc/77; }
fan() { cat $H/pwm1_enable; }
ppd() { python3 $HERE/fake_power_profiles.py $R/ppd & PPD=$!; gdbus wait --session --timeout 5 org.freedesktop.UPower.PowerProfiles; }
fans() { $D --session --root $R --state $R/state.json & FANS=$!; gdbus wait --session --timeout 5 org.victuskontrol.Daemon; }
: >$R/ppd; ppd; fans
dbus-monitor --session "member='Notify'" >$R/log 2>/dev/null & MON=$!

setting ',"gameMode":false'; timeout 3 $W --root $R --interval 100 2>/dev/null; is "does not run when both are off" $? 0
setting ',"gameFan":"max"'; $W --root $R --interval 200 2>/dev/null & PID=$!; gdbus wait --session --timeout 5 org.victuskontrol.Agent; sleep 0.5
is "no game: nothing changes" "$(state)" " 2"
play Hades
soon "game: performance and full speed" state "hold performance 0"
is "status names the game" "$(agent Status)" "('{\"fans\":\"max\",\"game\":\"Hades\",\"performance\":true}',)"
notified() { grep -c 'Hades: performans modu, fanlar tam hızda' $R/log; }
soon "one notification" notified 1
quit
soon "game over: both are given back" state "release 2"
is "no game in the status" "$(agent Status)" "('{\"fans\":\"\",\"game\":\"\",\"performance\":false}',)"

echo 0 >$AC/online; sleep 0.5; play Hades; sleep 0.6
is "on battery: nothing changes" "$(state)" " 2"
echo 1 >$AC/online
soon "plugged in during the game: it starts" state "hold performance 0"
echo 0 >$AC/online
soon "unplugged during the game: it ends" state "release 2"
setting ',"gameOnBattery":true'; agent Refresh >/dev/null
soon "allowed on battery: fans untouched" state "hold performance 2"
echo 1 >$AC/online
soon "changed source: holds again after the desktop" state "release hold performance 2"

setting ',"gameFan":"curve","gamePerformance":false'; agent Refresh >/dev/null
soon "changed choices apply during the game" state "release 1"
kill $FANS; wait $FANS 2>/dev/null; fans
soon "a restarted fan service is asked again" fan 1
setting ',"gameFan":"max"'; agent Refresh >/dev/null
soon "performance again" state "hold performance 0"
kill $PPD; wait $PPD 2>/dev/null; ppd
soon "a restarted power service is asked again" state "hold performance 0"

setting ',"notGames":["Hades"],"gameFan":"max"'; agent Refresh >/dev/null
soon "not a game: ends" state "release 2"
setting ',"gameFan":"max"'; agent Refresh >/dev/null; soon "counts again" fan 0
kill -KILL $PID; wait $PID 2>/dev/null
soon "a killed watcher leaves no fan mode behind" fan 2
exit $fails
