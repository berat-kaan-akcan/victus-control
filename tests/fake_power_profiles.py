# Stands in for power-profiles-daemon and appends every hold and release to a file.
# Usage: fake_power_profiles.py <log>
import os
import sys
from pathlib import Path
from gi.repository import Gio, GLib

NAME = "org.freedesktop.UPower.PowerProfiles"
PATH = "/org/freedesktop/UPower/PowerProfiles"
XML = f"""<node><interface name="{NAME}">
<method name="HoldProfile"><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/>
<arg type="u" direction="out"/></method>
<method name="ReleaseProfile"><arg type="u" direction="in"/></method>
<signal name="ProfileReleased"><arg type="u"/></signal><property name="ActiveProfile" type="s" access="readwrite"/></interface></node>"""
PLATFORM = Path(os.environ.get("VICTUS_TEST_ROOT", "/nonexistent")) / "sys/firmware/acpi/platform_profile"
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
cookie = 0
active = "balanced"


def log(text):
    with open(sys.argv[1], "a") as f:
        f.write(text + "\n")


def called(_bus, _sender, _path, _interface, method, args, reply):
    global cookie
    if method == "HoldProfile":
        cookie += 1
        log("hold " + args[0])
        reply.return_value(GLib.Variant("(u)", (cookie,)))
    else:
        log("release")
        reply.return_value(None)


def chosen(_bus, _sender, _path, _interface, _name, value):
    global active
    active = value.get_string()
    log("profile " + active)
    if PLATFORM.exists():  # the kernel's own file, which the app reads
        PLATFORM.write_text(active.replace("power-saver", "low-power") + "\n")
    bus.emit_signal(None, PATH, "org.freedesktop.DBus.Properties", "PropertiesChanged",
                    GLib.Variant("(sa{sv}as)", (NAME, {"ActiveProfile": value}, [])))
    return True


bus.register_object(PATH, Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0], called,
                    lambda *_: GLib.Variant("s", active), chosen)
Gio.bus_own_name_on_connection(bus, NAME, Gio.BusNameOwnerFlags.NONE, None, None)
GLib.MainLoop().run()
