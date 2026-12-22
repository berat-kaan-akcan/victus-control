# Asks victusd for a game's fan mode and stays on the bus until it is killed.
from gi.repository import Gio, GLib

bus = Gio.bus_get_sync(Gio.BusType.SESSION)
bus.call_sync("org.victuskontrol.Daemon", "/org/victuskontrol/Daemon", "org.victuskontrol.Daemon1", "SetGameFans",
              GLib.Variant("(s)", ("max",)), None, Gio.DBusCallFlags.NONE, 5000)
GLib.MainLoop().run()
