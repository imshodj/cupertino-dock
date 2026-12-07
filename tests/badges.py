# Stays on the bus: the dock drops badges when their sender disappears.
import dbus, dbus.service, dbus.mainloop.glib
from gi.repository import GLib
dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
class Entry(dbus.service.Object):
    @dbus.service.signal("com.canonical.Unity.LauncherEntry", signature="sa{sv}")
    def Update(self, uri, props): pass
e = Entry(dbus.SessionBus(), "/test")
e.Update("application://discord.desktop", {"count": dbus.Int64(7), "count-visible": True})
e.Update("application://steam.desktop", {"progress": 0.6, "progress-visible": True})
GLib.timeout_add(8000, lambda: loop.quit())
loop = GLib.MainLoop(); loop.run()
