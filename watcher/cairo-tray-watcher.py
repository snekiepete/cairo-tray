#!/usr/bin/python3
# sn-watcher.py - minimal standalone StatusNotifierWatcher.
# Stores Ayatana path-style registrations as "<bus name>/<path>"
# (cairo-dock's bundled watcher records them as ""). Start before cairo-dock.
import sys
import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

BUS_NAME = 'org.kde.StatusNotifierWatcher'
OBJ_PATH = '/StatusNotifierWatcher'
IFACE = 'org.kde.StatusNotifierWatcher'
PROPS_IFACE = 'org.freedesktop.DBus.Properties'


class Watcher(dbus.service.Object):
    def __init__(self, bus):
        self.items = []
        self.hosts = []
        super().__init__(bus, OBJ_PATH)
        bus.add_signal_receiver(
            self._owner_changed, signal_name='NameOwnerChanged',
            dbus_interface='org.freedesktop.DBus',
            bus_name='org.freedesktop.DBus', path='/org/freedesktop/DBus')

    def _owner_changed(self, name, old, new):
        if new:
            return
        for item in [i for i in self.items if i.split('/', 1)[0] == name]:
            self.items.remove(item)
            self.StatusNotifierItemUnregistered(item)
        if name in self.hosts:
            self.hosts.remove(name)
            if not self.hosts:
                pass  # never announce "no host": apps would fall back to XEmbed for good

    @dbus.service.method(IFACE, in_signature='s', out_signature='',
                         sender_keyword='sender')
    def RegisterStatusNotifierItem(self, service, sender=None):
        service = str(service)
        if service.startswith('/'):
            item = sender + service
        elif '/' in service:
            item = service
        else:
            item = service + '/StatusNotifierItem'
        if item not in self.items:
            self.items.append(item)
            self.StatusNotifierItemRegistered(item)

    @dbus.service.method(IFACE, in_signature='s', out_signature='',
                         sender_keyword='sender')
    def RegisterStatusNotifierHost(self, service, sender=None):
        if sender not in self.hosts:
            self.hosts.append(sender)
            self.StatusNotifierHostRegistered()

    @dbus.service.signal(IFACE, signature='s')
    def StatusNotifierItemRegistered(self, item):
        pass

    @dbus.service.signal(IFACE, signature='s')
    def StatusNotifierItemUnregistered(self, item):
        pass

    @dbus.service.signal(IFACE, signature='')
    def StatusNotifierHostRegistered(self):
        pass

    @dbus.service.signal(IFACE, signature='')
    def StatusNotifierHostUnregistered(self):
        pass

    def _props(self):
        return {
            'RegisteredStatusNotifierItems': dbus.Array(self.items, signature='s'),
            'IsStatusNotifierHostRegistered': dbus.Boolean(True),  # always claim a host, so apps started before the dock still use SNI
            'ProtocolVersion': dbus.Int32(0),
        }

    @dbus.service.method(PROPS_IFACE, in_signature='ss', out_signature='v')
    def Get(self, interface, prop):
        props = self._props()
        if interface != IFACE or prop not in props:
            raise dbus.exceptions.DBusException(
                'org.freedesktop.DBus.Error.UnknownProperty', prop)
        return props[prop]

    @dbus.service.method(PROPS_IFACE, in_signature='s', out_signature='a{sv}')
    def GetAll(self, interface):
        if interface != IFACE:
            return dbus.Dictionary({}, signature='sv')
        return dbus.Dictionary(self._props(), signature='sv')

    @dbus.service.method(PROPS_IFACE, in_signature='ssv', out_signature='')
    def Set(self, interface, prop, value):
        raise dbus.exceptions.DBusException(
            'org.freedesktop.DBus.Error.PropertyReadOnly', prop)


def main():
    DBusGMainLoop(set_as_default=True)
    bus = dbus.SessionBus()
    watcher = Watcher(bus)
    try:
        name = dbus.service.BusName(BUS_NAME, bus, do_not_queue=True)
    except dbus.exceptions.NameExistsException:
        print('sn-watcher: watcher already running; exiting.', file=sys.stderr)
        sys.exit(1)
    GLib.MainLoop().run()


if __name__ == '__main__':
    main()
