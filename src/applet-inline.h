#ifndef __APPLET_INLINE__
#define  __APPLET_INLINE__

#include <cairo-dock.h>
#include "applet-struct.h"

GldiContainer *cd_tray_get_items_container (void);
void cd_tray_inline_add_icon (Icon *pIcon);
void cd_tray_inline_remove_icon (Icon *pIcon);
void cd_tray_inline_remove_all (void);
gboolean cd_tray_inline_owns_icon (Icon *pIcon);
GList *cd_tray_inline_get_icons (void);

// Add/remove an item's icon: in Inline mode it goes straight into the main dock,
// otherwise into the applet's own list (sub-dock/desklet), as upstream does.
// Upstream code only needs CD_APPLET_*_MY_ICONS_LIST -> CD_TRAY_*_ICON.
#define CD_TRAY_ADD_ICON(pIcon) do { \
	if (myConfig.bInlineMode) cd_tray_inline_add_icon (pIcon); \
	else CD_APPLET_ADD_ICON_IN_MY_ICONS_LIST (pIcon); } while (0)
#define CD_TRAY_REMOVE_ICON(pIcon) do { \
	if (myConfig.bInlineMode) cd_tray_inline_remove_icon (pIcon); \
	else CD_APPLET_REMOVE_ICON_FROM_MY_ICONS_LIST (pIcon); } while (0)

// Same as Cairo-Dock's CD_APPLET_ON_*_BEGIN macros, but they also accept
// clicks/scrolls on our inline icons in the main dock.
#define CD_TRAY_IS_MINE(pClickedIcon, pClickedContainer) \
	(pClickedIcon == myIcon \
	|| (myIcon != NULL && pClickedContainer == CAIRO_CONTAINER (myIcon->pSubDock)) \
	|| pClickedContainer == CAIRO_CONTAINER (myDesklet) \
	|| cd_tray_inline_owns_icon (pClickedIcon))

#define CD_TRAY_ON_CLICK_BEGIN \
CD_APPLET_ON_CLICK_PROTO \
{ \
	g_pCurrentModule = myApplet;\
	if (CD_TRAY_IS_MINE (pClickedIcon, pClickedContainer)) \
	{

#define CD_TRAY_ON_MIDDLE_CLICK_BEGIN \
CD_APPLET_ON_MIDDLE_CLICK_PROTO \
{ \
	g_pCurrentModule = myApplet;\
	if (CD_TRAY_IS_MINE (pClickedIcon, pClickedContainer)) \
	{

#define CD_TRAY_ON_SCROLL_BEGIN \
CD_APPLET_ON_SCROLL_PROTO \
{ \
	g_pCurrentModule = myApplet;\
	if (pClickedIcon != NULL && CD_TRAY_IS_MINE (pClickedIcon, pClickedContainer)) \
	{

#endif
