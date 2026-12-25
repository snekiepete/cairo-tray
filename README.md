# Cairo-Tray

A system tray applet for [Cairo-Dock](https://github.com/Cairo-Dock), built separately
from the plug-ins package, so it works with any cairo-dock-plug-ins (stock or forked).

It shows StatusNotifierItem / AppIndicator tray icons (nm-applet, Flameshot,
Arch-Update, Steam, ...) in three ways:

- **Inline** (default): each tray icon is its own icon in the main dock, at the
  applet's position, so the tray section grows and shrinks with your apps. Tray
  icons can be smaller than the dock's other icons ("Size ratio to regular icons",
  default 70%) and are centred vertically, and the section can be framed with separators.
  "Rows of tray icons" (1-3) stacks that many tray icons in each dock slot, sharing the
  ratio's height: at 70% with 2 rows each tray icon is 35% of a dock icon. Clicks, menus
  and the hover label follow the icon under the mouse.
- **Compact**: all tray icons drawn together in one dock icon, in a grid of "Number of
  lines" rows; "Size ratio to regular icons" applies here too.
- **Sub-dock**: tray icons in a sub-dock that opens from the applet's icon.

Clicking a tray icon opens its app's menu or window; it never starts a second copy
of the app.

## Tray watcher

Apps register their tray icons with a *StatusNotifierWatcher*. Cairo-Tray installs
`cairo-tray-watcher`; start it **before** the dock and any tray apps in your session,
for example:

```sh
/usr/lib/cairo-dock/cairo-tray-watcher &
sleep 1
cairo-dock -o &
```

It always reports a tray host as present, so apps (libappindicator, Qt, Electron)
never fall back to the old XEmbed tray at login. Cairo-Tray itself never starts a
watcher of its own.

## Build and install

Needs Cairo-Dock ≥ 3.7.0 (with its development files), `libdbusmenu-gtk3`, CMake,
and for the watcher Python 3 with `python-dbus` and `python-gobject`.

```sh
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

The plug-in goes where your Cairo-Dock looks for plug-ins (read from `gldi.pc`).
Then enable **Cairo-Tray** in Cairo-Dock's settings (Add-ons), and disable
Status-Notifier and the old Notification Area if they're on.

Arch: `packaging/arch/PKGBUILD`.

## Wi-Fi signal badge

In Inline and Sub-dock modes, nm-applet's network icon gets a small glass orb in the
lower-right corner showing the Wi-Fi signal strength (0-100), in the Kenny Glow style:
cyan rim when strong (60+), amber when fair (35-59), red when weak. The strength is read
from NetworkManager over D-Bus and updates live; on wired or with no connection the badge
goes away. Turn it off with "Show the Wi-Fi signal strength as a badge" in Cairo-Tray's settings.

## Credits and license

Based on the Status-Notifier applet from
[cairo-dock-plug-ins](https://github.com/Cairo-Dock/cairo-dock-plug-ins) (3.7.0),
by Fabounet (Fabrice Rey) and the Cairo-Dock team; their copyright notices are kept
in the source files. Inline mode, the centred icon sizing, separators, the Wi-Fi badge and
`cairo-tray-watcher` by Jeff Peterson (snekiepete).

GPL-3.0-or-later.
