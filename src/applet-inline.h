#ifndef __APPLET_INLINE__
#define  __APPLET_INLINE__

#include <cairo-dock.h>
#include "applet-struct.h"

GldiContainer *cd_tray_get_items_container (void);
void cd_tray_inline_add_icon (Icon *pIcon);
void cd_tray_inline_add_icons (GList *pIcons);  // a whole section, in display order (takes the list)
void cd_tray_inline_picture_area (Icon *pIcon, int iWidth, double *fX, double *fWidth);  // inside the icon's sides
void cd_tray_inline_remove_icon (Icon *pIcon);
void cd_tray_inline_remove_all (void);
gboolean cd_tray_inline_owns_icon (Icon *pIcon);
GList *cd_tray_inline_get_icons (void);

// Rows (Inline mode with "inline lines" > 1): each dock icon is a column holding up to
// that many items (every item of a column has pItem->pIcon == the column's icon).
#define CD_TRAY_INLINE_ROWS (myConfig.bInlineMode && myConfig.iInlineLines > 1)
GList *cd_tray_inline_items_of (Icon *pIcon);  // the column's visible items, top to bottom (free the list)
CDStatusNotifierItem *cd_tray_inline_item_at_pointer (Icon *pIcon);  // the item under the mouse
CDStatusNotifierItem *cd_tray_inline_hovered_item (void);  // compare only, never dereference
void cd_tray_inline_relayout_soon (void);  // regroup the items into columns
void cd_tray_inline_discard_icon (Icon *pIcon);  // an icon made for one item, not used in rows
void cd_tray_inline_forget_icon (Icon *pIcon);
void cd_tray_inline_wanted_size (int *iWidth, int *iHeight);  // what a tray icon asks the dock for
void cd_tray_inline_check_size (Icon *pIcon);  // rebuild if the dock's icon size changed
gboolean cd_tray_inline_on_mouse_moved (GldiModuleInstance *myApplet, GldiContainer *pContainer, gboolean *bStartAnimation);

// Add/remove an item's icon: in Inline mode it goes straight into the main dock,
// otherwise into the applet's own list (sub-dock/desklet), as upstream does.
// Upstream code only needs CD_APPLET_*_MY_ICONS_LIST -> CD_TRAY_*_ICON.
#define CD_TRAY_INLINE_REBUILDS (CD_TRAY_INLINE_ROWS || (myConfig.bInlineMode && myConfig.iInlineMargin > 0))
#define CD_TRAY_ADD_ICON(pIcon) do { \
	if (CD_TRAY_INLINE_REBUILDS) cd_tray_inline_discard_icon (pIcon); \
	else if (myConfig.bInlineMode) cd_tray_inline_add_icon (pIcon); \
	else CD_APPLET_ADD_ICON_IN_MY_ICONS_LIST (pIcon); } while (0)
#define CD_TRAY_REMOVE_ICON(pIcon) do { \
	if (CD_TRAY_INLINE_REBUILDS) { cd_tray_inline_forget_icon (pIcon); cd_tray_inline_relayout_soon (); } \
	else if (myConfig.bInlineMode) cd_tray_inline_remove_icon (pIcon); \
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
