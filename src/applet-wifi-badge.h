#ifndef __APPLET_WIFI_BADGE__
#define  __APPLET_WIFI_BADGE__

#include <cairo-dock.h>
#include "applet-struct.h"

// Kenny Glow Wi-Fi signal badge: a glowing glass orb with the signal strength (0-100),
// drawn over nm-applet's tray icon. The strength comes from NetworkManager over D-Bus.
void cd_tray_wifi_badge_start (void);
void cd_tray_wifi_badge_stop (void);
void cd_tray_wifi_badge_refresh_soon (void);  // re-apply after item icons are (re)created

#endif
