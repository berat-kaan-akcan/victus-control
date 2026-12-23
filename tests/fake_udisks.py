# Stands in for UDisks2 with one NVMe disk and a USB stick.
# Usage: fake_udisks.py [file with "percent_used media_errors warning..."], read again at every question
import sys

from gi.repository import Gio, GLib

NAME, ROOT = "org.freedesktop.UDisks2", "/org/freedesktop/UDisks2"
NVME = NAME + ".NVMe.Controller"
MANAGER = """<node><interface name="org.freedesktop.DBus.ObjectManager"><method name="GetManagedObjects">
<arg type="a{oa{sa{sv}}}" direction="out"/></method></interface></node>"""
DISK = f"""<node><interface name="{NVME}"><method name="SmartGetAttributes"><arg type="a{{sv}}" direction="in"/>
<arg type="a{{sv}}" direction="out"/></method></interface></node>"""
V = GLib.Variant


def drive(model):
    return {"Model": V("s", model), "Revision": V("s", "1.0"), "Size": V("t", 1000204886016)}


OBJECTS = {
    ROOT + "/drives/Stick": {NAME + ".Drive": drive("USB Stick")},
    ROOT + "/drives/Disk": {
        NAME + ".Drive": drive("DENEME SSD 1TB"),
        NVME: {"SmartPowerOnHours": V("t", 3707), "SmartTemperature": V("q", 320), "SmartCriticalWarning": V("as", [])},
    },
}
SMART = {"avail_spare": V("y", 100), "spare_thresh": V("y", 5), "percent_used": V("y", 12), "total_data_read": V("t", 26916614656000),
         "total_data_written": V("t", 18036807680000), "power_cycles": V("t", 760), "unsafe_shutdowns": V("t", 39),
         "media_errors": V("t", 0), "temp_sensors": V("aq", [0] * 8), "wctemp": V("q", 357), "cctemp": V("q", 362),
         "warning_temp_time": V("u", 0), "critical_temp_time": V("u", 0)}


def called(_bus, _sender, _path, _interface, method, _args, reply):
    if len(sys.argv) > 1:
        with open(sys.argv[1]) as f:
            used, errors, *warnings = f.read().split()
        SMART.update(percent_used=V("y", int(used)), media_errors=V("t", int(errors)))
        OBJECTS[ROOT + "/drives/Disk"][NVME]["SmartCriticalWarning"] = V("as", warnings)
    if method == "GetManagedObjects":
        reply.return_value(V("(a{oa{sa{sv}}})", (OBJECTS,)))
    else:
        reply.return_value(V("(a{sv})", (SMART,)))


bus = Gio.bus_get_sync(Gio.BusType.SESSION)
for path, xml in ((ROOT, MANAGER), (ROOT + "/drives/Disk", DISK)):
    bus.register_object(path, Gio.DBusNodeInfo.new_for_xml(xml).interfaces[0], called, None, None)
Gio.bus_own_name_on_connection(bus, NAME, Gio.BusNameOwnerFlags.NONE, None, None)
GLib.MainLoop().run()
