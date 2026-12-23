# Stands in for KDE's global shortcuts. Another application has the OMEN key at first.
from gi.repository import Gio, GLib

NAME = "org.kde.kglobalaccel"
XML = """<node><interface name="org.kde.KGlobalAccel">
<method name="globalShortcutsByKey"><arg type="(ai)" direction="in"/><arg type="(i)" direction="in"/><arg type="a(ssssssaiai)" direction="out"/></method>
<method name="shortcutKeys"><arg type="as" direction="in"/><arg type="a(ai)" direction="out"/></method>
<method name="setForeignShortcutKeys"><arg type="as" direction="in"/><arg type="a(ai)" direction="in"/></method>
<method name="doRegister"><arg type="as" direction="in"/></method></interface></node>"""
OMEN, OTHER = 0x10000A4, 0x41
shortcuts = {("other.desktop", "_launch"): (["Deneme", "Deneme"], [OTHER, OMEN])}


def called(_bus, _sender, _path, _interface, method, args, reply):
    if method == "globalShortcutsByKey":
        key = args[0][0][0]
        found = [(id[1], names[1], id[0], names[0], "default", "Default", keys, []) for id, (names, keys) in shortcuts.items() if key in keys]
        return reply.return_value(GLib.Variant("(a(ssssssaiai))", (found,)))
    id, names = tuple(args[0][:2]), list(args[0][2:])
    if method == "shortcutKeys":
        return reply.return_value(GLib.Variant("(a(ai))", ([([k, 0, 0, 0],) for k in shortcuts.get(id, ([], []))[1]],)))
    if method == "doRegister":
        shortcuts.setdefault(id, (names, []))
    elif id in shortcuts:
        # Like the real one: a key that somebody else has is refused silently.
        taken = {k for other, (_, keys) in shortcuts.items() if other != id for k in keys}
        shortcuts[id] = (names, [k[0][0] for k in args[1] if k[0][0] not in taken])
    print({id[0].split(".")[0] + ":" + id[1]: [hex(k) for k in keys] for id, (_, keys) in shortcuts.items()}, flush=True)
    reply.return_value(None)


bus = Gio.bus_get_sync(Gio.BusType.SESSION)
bus.register_object("/kglobalaccel", Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0], called, None, None)
Gio.bus_own_name_on_connection(bus, NAME, Gio.BusNameOwnerFlags.NONE, None, None)
GLib.MainLoop().run()
