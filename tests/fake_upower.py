# Stands in for UPower: a week of a battery that is used in the evening and charged at night.
import time
from gi.repository import Gio, GLib

NAME = "org.freedesktop.UPower"
PATH = "/org/freedesktop/UPower/devices/battery_BAT1"
XML = f"""<node><interface name="{NAME}.Device"><method name="GetHistory"><arg type="s" direction="in"/><arg type="u" direction="in"/>
<arg type="u" direction="in"/><arg type="a(udu)" direction="out"/></method></interface></node>"""
CHARGING, DISCHARGING = 1, 2


def history(kind):
    now = int(time.time())
    out, percent = [(now - 90, 0.0, 0)], 80.0
    for step in range(8 * 288):  # every five minutes, eight days
        at = now - 8 * 86400 + step * 300
        phase = (step + 130) % 288
        if phase < 70 and percent > 24:
            state, percent, watts = DISCHARGING, percent - 0.8, 12.0
        elif phase >= 110 and percent < 80:
            state, percent, watts = CHARGING, percent + 2.0, 60.0
        else:
            continue
        out.append((at, percent if kind == "charge" else watts, state))
    return out[::-1]  # newest first


def called(_bus, _sender, _path, _interface, _method, args, reply):
    reply.return_value(GLib.Variant("(a(udu))", (history(args[0]),)))


bus = Gio.bus_get_sync(Gio.BusType.SESSION)
bus.register_object(PATH, Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0], called, None, None)
Gio.bus_own_name_on_connection(bus, NAME, Gio.BusNameOwnerFlags.NONE, None, None)
GLib.MainLoop().run()
