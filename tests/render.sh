#!/bin/bash
# Renders every page against the real service on fake hardware, on a private bus.
# Usage: dbus-run-session -- render.sh <victusd> <render_pages> <output dir> [width height]
set -u; PID=; PPD=; UPOWER=; AGENT=; UDISKS=; KEYS=
D=$1; shift; R=$(mktemp -d); trap 'kill $PID $PPD $UPOWER $AGENT $UDISKS $KEYS 2>/dev/null; rm -rf "$R"' EXIT
H=$R/sys/class/hwmon/hwmon4; T=$R/sys/class/hwmon/hwmon7; B=$R/sys/devices/platform/victus-battery; C=$R/sys/class/power_supply/BAT1; L=$R/sys/class/leds/hp::kbd_backlight
mkdir -p $H $T $B $C $L $R/sys/class/dmi/id; echo 8BBE >$R/sys/class/dmi/id/board_name
echo hp >$H/name; echo 2 >$H/pwm1_enable; echo 96 >$H/pwm1; echo 96 >$H/pwm2
echo coretemp >$T/name; echo "Package id 0" >$T/temp1_label; echo 50000 >$T/temp1_input
echo auto >$B/charge_mode; echo Battery >$C/type; echo 93 >$C/capacity; echo "Not charging" >$C/status; echo 0 >$C/power_now; echo 49070000 >$C/energy_now; echo 52940000 >$C/energy_full; echo 70070000 >$C/energy_full_design; echo 0 >$L/brightness; echo 0 0 0 >$L/multi_intensity
# Harmless stand-ins, so a click on "update" is recorded and not carried out.
mkdir $R/bin; export PATH=$R/bin:$PATH CALLS=$R/calls; : >$CALLS
fake() { printf '#!/bin/bash\n%s\n' "$2" >$R/bin/$1; chmod +x $R/bin/$1; }
fake checkupdates 'printf "firefox 146.0-1 -> 146.0.1-1\nmesa 3:26.3.3-1 -> 3:26.3.4-1\nnvidia-utils 620.85.02-2 -> 620.91.01-1\nhaskell-isocline 1.1.0-1 -> 1.1.0-2\n%s" "$(for i in 1 2 3 4 5 6; do echo "library-$i 1.$i-1 -> 1.$i.1-1"; done)"'
fake paru 'echo "some-tool-bin 2.0-1 -> 2.1-1"; exit 0'
fake fwupdmgr 'echo "{\"Devices\":[{\"Name\":\"KIOXIA EXCERIA PRO SSD\",\"Version\":\"EIFA10.3\",\"Releases\":[{\"Version\":\"EIFA10.4\"}]}]}"'
fake systemd-run 'printf "%s|" "$@" >>$CALLS; echo >>$CALLS'
export HOME=$R/home; mkdir $HOME # settings of an earlier or parallel run must not leak in
W=$R/sys/class/powercap/intel-rapl-mmio:0; mkdir -p $W; echo package-0 >$W/name; echo 115000000 | tee $W/constraint_{0,1}_power_limit_uw >/dev/null
mkdir -p $R/share/applications; printf "[Desktop Entry]\nType=Application\nName=Deneme Tarayıcısı\nExec=cat %%U\n" >$R/share/applications/test.desktop
export XDG_DATA_DIRS=$R/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}
fake limit-smi 'echo "nvidia-smi $*" >>$CALLS'
mkdir -p $R/sys/firmware/acpi; echo low-power >$R/sys/firmware/acpi/platform_profile
A=$R/sys/class/power_supply/ACAD; mkdir -p $A; echo Mains >$A/type; echo 1 >$A/online
for i in $(seq 200 -4 4); do echo "$(date -d "$i days ago" +%F) $((5400 + i / 2 + i % 3)) 7007"; done | sed -E "s/ ([0-9]{2})([0-9]{2})/ \1.\2/g" >$R/battery-health
export VICTUS_TEST_ROOT=$R
$D --session --root $R --state $R/state.json --nvidia-smi $R/bin/limit-smi & PID=$!
gdbus wait --session --timeout 5 org.victuskontrol.Daemon
mkdir -p $R/proc/sys/vm; : >$R/proc/sys/vm/drop_caches
# A pretend game, seen by the real watcher.
export DBUS_SYSTEM_BUS_ADDRESS=$DBUS_SESSION_BUS_ADDRESS
mkdir -p $R/proc/77; printf 'reaper\0SteamLaunch\0AppId=1\0--\0/s/steamapps/common/Hades/run\0' >$R/proc/77/cmdline
python3 "$(dirname "$0")/fake_power_profiles.py" $CALLS & PPD=$!
python3 "$(dirname "$0")/fake_upower.py" & UPOWER=$!
python3 "$(dirname "$0")/fake_udisks.py" & UDISKS=$!
python3 "$(dirname "$0")/fake_kglobalaccel.py" >$R/keys & KEYS=$!
gdbus wait --session --timeout 5 org.freedesktop.UPower.PowerProfiles; gdbus wait --session --timeout 5 org.freedesktop.UPower; gdbus wait --session --timeout 5 org.freedesktop.UDisks2; gdbus wait --session --timeout 5 org.kde.kglobalaccel
XDG_CONFIG_HOME=$HOME/.qttest/config "$(dirname "$D")/../agent/victus-memory" --root $R --interval 500 & AGENT=$!
gdbus wait --session --timeout 5 org.victuskontrol.Agent
VICTUS_TEST_BUS=$DBUS_SESSION_BUS_ADDRESS QT_QPA_PLATFORM=offscreen "$@"; code=$?
echo "drop caches: $(cat $R/proc/sys/vm/drop_caches)"
echo "cpu limit: $(cat $W/constraint_0_power_limit_uw)"
echo "keyboard: $(cat $L/multi_intensity), charge: $(cat $B/charge_mode), fan mode: $(cat $H/pwm1_enable)"
sed "s/^/ran: /" $CALLS
echo "keys: $(tail -1 $R/keys)"
exit $code
