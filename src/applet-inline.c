/**
* Cairo-Tray: Inline mode.
* Each tray item gets its own icon in the main dock, placed at the applet's
* position, so the section grows and shrinks.
*  - tray icons can be smaller than the dock's icons (myConfig.iInlineSize, in %)
*  - the section can be wrapped with separators (myConfig.bInlineSeparators)
*/

#include <stdlib.h>
#include "applet-struct.h"
#include "applet-inline.h"
#include "applet-item.h"
#include "applet-host.h"

// Icons we placed directly in the main dock, in display order.
static GList *s_pInlineIcons = NULL;

// Separators around the section (automatic separators: not saved in the theme).
static Icon *s_pSepLeft = NULL;
static Icon *s_pSepRight = NULL;
// Pending "put the separators back" callback (0 if none).
static guint s_iSepRestoreId = 0;

// Gap between consecutive tray icons' order values (kept tiny so they stay before the next applet).
#define CD_TRAY_ORDER_STEP 0.001

GldiContainer *cd_tray_get_items_container (void)
{
	if (myConfig.bInlineMode)
		return myContainer;
	return (myIcon->pSubDock ? CAIRO_CONTAINER (myIcon->pSubDock) : NULL);
}

gboolean cd_tray_inline_owns_icon (Icon *pIcon)
{
	return (pIcon != NULL && g_list_find (s_pInlineIcons, pIcon) != NULL);
}

GList *cd_tray_inline_get_icons (void)
{
	return s_pInlineIcons;
}


  //////////////////
 /// SEPARATORS ///
//////////////////

static void _update_separators (void);

static gboolean _restore_separators (G_GNUC_UNUSED gpointer data)
{
	s_iSepRestoreId = 0;
	_update_separators ();
	return G_SOURCE_REMOVE;
}

// The dock destroys automatic separators on its own: when an icon leaves the dock
// (e.g. a window closes), it removes any automatic separator left next to it.
// Forget ours then, so we never touch a separator that is gone, and put it back
// once the dock is done (our own removals clear the pointer first, so they don't get here).
static gboolean _on_separator_destroyed (G_GNUC_UNUSED gpointer data, GldiObject *obj)
{
	gboolean bOurs = FALSE;
	if (obj == GLDI_OBJECT (s_pSepLeft))
	{
		s_pSepLeft = NULL;
		bOurs = TRUE;
	}
	if (obj == GLDI_OBJECT (s_pSepRight))
	{
		s_pSepRight = NULL;
		bOurs = TRUE;
	}
	if (bOurs && s_iSepRestoreId == 0)
		s_iSepRestoreId = g_idle_add (_restore_separators, NULL);
	return GLDI_NOTIFICATION_LET_PASS;
}

// Order of the first icon after the applet in the same group that isn't ours (applet + 1 if none).
static double _next_order (void)
{
	double fNext = myIcon->fOrder + 1;
	if (myDock == NULL)
		return fNext;
	GList *ic;
	for (ic = myDock->icons; ic != NULL; ic = ic->next)
	{
		Icon *pOther = ic->data;
		if (pOther == myIcon || pOther == s_pSepLeft || pOther == s_pSepRight || cd_tray_inline_owns_icon (pOther))
			continue;
		if (pOther->iGroup == myIcon->iGroup && pOther->fOrder > myIcon->fOrder && pOther->fOrder < fNext)
			fNext = pOther->fOrder;
	}
	return fNext;
}

static Icon *_make_separator (double fOrder)
{
	Icon *pRef = (s_pInlineIcons ? s_pInlineIcons->data : myIcon);
	Icon *pSep = gldi_auto_separator_icon_new (pRef, pRef);
	if (pSep == NULL)
		return NULL;
	pSep->fOrder = fOrder;
	pSep->iGroup = myIcon->iGroup;
	gldi_object_register_notification (pSep, NOTIFICATION_DESTROY,
		(GldiNotificationFunc) _on_separator_destroyed, GLDI_RUN_AFTER, NULL);
	gldi_icon_insert_in_container (pSep, myContainer, ! CAIRO_DOCK_ANIMATE_ICON);
	return pSep;
}

static void _remove_separator (Icon **pSepPtr)
{
	Icon *pSep = *pSepPtr;
	if (pSep == NULL)
		return;
	*pSepPtr = NULL;  // forget it first; the destroy notification then finds nothing to clear.
	gldi_icon_detach (pSep);
	gldi_object_unref (GLDI_OBJECT (pSep));
}

// Is the nearest icon to the left of the section (that isn't ours) already a separator?
// e.g. the launchers / running-apps separator when no app is open. Then we skip our left
// separator, so the dock never shows two separators side by side.
static gboolean _left_neighbour_is_separator (void)
{
	if (myDock == NULL)
		return FALSE;
	Icon *pPrev = NULL;
	GList *ic;
	for (ic = myDock->icons; ic != NULL; ic = ic->next)
	{
		Icon *pOther = ic->data;
		if (pOther == myIcon || cd_tray_inline_owns_icon (pOther))
			break;  // reached the section
		if (pOther == s_pSepLeft || pOther == s_pSepRight)
			continue;
		pPrev = pOther;
	}
	return (pPrev != NULL && GLDI_OBJECT_IS_SEPARATOR_ICON (pPrev));
}

// Icons come and go in the dock (windows open and close): check the left separator again
// once the dock has settled.
static gboolean s_bWatchingDock = FALSE;
static gboolean _on_dock_icons_changed (G_GNUC_UNUSED gpointer data, Icon *pIcon, CairoDock *pDock)
{
	if (pDock != myDock || pIcon == s_pSepLeft || pIcon == s_pSepRight || cd_tray_inline_owns_icon (pIcon))
		return GLDI_NOTIFICATION_LET_PASS;
	if (s_iSepRestoreId == 0)
		s_iSepRestoreId = g_idle_add (_restore_separators, NULL);
	return GLDI_NOTIFICATION_LET_PASS;
}
static void _watch_dock (gboolean bWatch)
{
	if (bWatch == s_bWatchingDock)
		return;
	s_bWatchingDock = bWatch;
	if (bWatch)
	{
		gldi_object_register_notification (&myDockObjectMgr, NOTIFICATION_INSERT_ICON,
			(GldiNotificationFunc) _on_dock_icons_changed, GLDI_RUN_AFTER, NULL);
		gldi_object_register_notification (&myDockObjectMgr, NOTIFICATION_REMOVE_ICON,
			(GldiNotificationFunc) _on_dock_icons_changed, GLDI_RUN_AFTER, NULL);
	}
	else
	{
		gldi_object_remove_notification (&myDockObjectMgr, NOTIFICATION_INSERT_ICON,
			(GldiNotificationFunc) _on_dock_icons_changed, NULL);
		gldi_object_remove_notification (&myDockObjectMgr, NOTIFICATION_REMOVE_ICON,
			(GldiNotificationFunc) _on_dock_icons_changed, NULL);
	}
}

// Separators exist only when enabled, in a dock, and while the section has icons.
static void _update_separators (void)
{
	gboolean bWanted = (myConfig.bInlineSeparators && s_pInlineIcons != NULL && myDock != NULL);
	if (! bWanted)
	{
		if (s_iSepRestoreId != 0)  // nothing to restore anymore (also: the applet may be stopping).
		{
			g_source_remove (s_iSepRestoreId);
			s_iSepRestoreId = 0;
		}
		_remove_separator (&s_pSepLeft);
		_remove_separator (&s_pSepRight);
		_watch_dock (FALSE);
		return;
	}
	_watch_dock (TRUE);
	if (_left_neighbour_is_separator ())  // the dock already separates us on the left
		_remove_separator (&s_pSepLeft);
	else if (s_pSepLeft == NULL)  // right at the applet's position, before the first tray icon.
		s_pSepLeft = _make_separator (myIcon->fOrder + CD_TRAY_ORDER_STEP / 2);
	if (s_pSepRight == NULL)  // just before the next applet, so the section can grow in between.
	{
		double fNext = _next_order ();
		s_pSepRight = _make_separator (myIcon->fOrder + (fNext - myIcon->fOrder) * 0.99);
	}
}


  /////////////////
 /// TRAY ICONS ///
/////////////////

void cd_tray_inline_add_icon (Icon *pIcon)
{
	g_return_if_fail (pIcon != NULL && myContainer != NULL);

	// place it after the last tray icon (or right at the applet's own position for the first one).
	double fOrder = myIcon->fOrder;
	GList *ic;
	for (ic = s_pInlineIcons; ic != NULL; ic = ic->next)
	{
		Icon *pOther = ic->data;
		if (pOther->fOrder > fOrder)
			fOrder = pOther->fOrder;
	}
	pIcon->fOrder = fOrder + CD_TRAY_ORDER_STEP;
	pIcon->iGroup = myIcon->iGroup;  // same group as the applet, so separators stay correct.

	// smaller than the dock's icons, if asked: a narrower box at full height, so the picture
	// (drawn as a square of the box's width, see _load_item_image) sits at the dock's vertical center.
	// With rows, the column is as wide as one row's icon: the ratio shared by the rows.
	cd_tray_inline_wanted_size (&pIcon->iRequestedDisplayWidth, &pIcon->iRequestedDisplayHeight);

	s_pInlineIcons = g_list_append (s_pInlineIcons, pIcon);
	gldi_icon_insert_in_container (pIcon, myContainer, CAIRO_DOCK_ANIMATE_ICON);
	_update_separators ();
}

// Since 3.7.0 each item points to its icon (pItem->pIcon), and an item's menu is attached
// to the icon it was shown on - the dock destroys such a menu together with the icon.
// Before we destroy an icon: clear the item's pointer and detach its menu, so nothing uses
// an icon that is gone and the menu survives (as upstream does in its reload).
static CDStatusNotifierItem *s_pHoveredItem = NULL;  // only compared, never dereferenced

static void _forget_icon (Icon *pIcon)
{
	s_pHoveredItem = NULL;
	GList *it;
	for (it = myData.pItems; it != NULL; it = it->next)
	{
		CDStatusNotifierItem *pItem = it->data;
		if (pItem->pIcon == pIcon)
			pItem->pIcon = NULL;
		if (pItem->pMenu != NULL && g_object_get_data (G_OBJECT (pItem->pMenu), "gldi-icon") == pIcon)
			gldi_menu_reinit (GTK_WIDGET (pItem->pMenu), NULL);
	}
}

void cd_tray_inline_remove_icon (Icon *pIcon)
{
	if (pIcon == NULL || g_list_find (s_pInlineIcons, pIcon) == NULL)
		return;
	s_pInlineIcons = g_list_remove (s_pInlineIcons, pIcon);
	_forget_icon (pIcon);
	gldi_icon_detach (pIcon);
	gldi_object_unref (GLDI_OBJECT (pIcon));
	_update_separators ();
}

void cd_tray_inline_remove_all (void)
{
	while (s_pInlineIcons != NULL)
	{
		Icon *pIcon = s_pInlineIcons->data;
		s_pInlineIcons = g_list_remove (s_pInlineIcons, pIcon);
		_forget_icon (pIcon);
		gldi_icon_detach (pIcon);
		gldi_object_unref (GLDI_OBJECT (pIcon));
	}
	_update_separators ();  // the list is empty: removes both separators.
}


  ////////////
 /// ROWS ///
////////////

// The size a tray icon (or a column of rows) asks the dock for, from the dock's current icon
// size: 0x0 = the dock's own size (ratio 100%, one row).
void cd_tray_inline_wanted_size (int *iWidth, int *iHeight)
{
	int iRatio = (myConfig.iInlineSize > 0 && myConfig.iInlineSize < 100) ? myConfig.iInlineSize : 100;
	int iRows = CD_TRAY_INLINE_ROWS ? myConfig.iInlineLines : 1;
	*iWidth = *iHeight = 0;
	if (iRatio < 100 || iRows > 1)
	{
		*iWidth = MAX (8, myIconsParam.iIconWidth * iRatio / 100 / iRows);
		*iHeight = myIconsParam.iIconHeight;
	}
}

// The dock's icon size changed (Apply in its settings): it reloads every icon, but the applet
// itself isn't in the dock in Inline mode, so it isn't told. Each tray icon checks its size as
// it is reloaded, and the section is rebuilt with the new sizes if needed.
void cd_tray_inline_check_size (Icon *pIcon)
{
	int w, h;
	cd_tray_inline_wanted_size (&w, &h);
	if (pIcon->iRequestedDisplayWidth != w || pIcon->iRequestedDisplayHeight != h)
		cd_tray_inline_relayout_soon ();
}

void cd_tray_inline_forget_icon (Icon *pIcon)
{
	if (pIcon != NULL)
		_forget_icon (pIcon);
}

GList *cd_tray_inline_items_of (Icon *pIcon)
{
	GList *pList = NULL, *it;
	for (it = myData.pItems; it != NULL && pIcon != NULL; it = it->next)
	{
		CDStatusNotifierItem *pItem = it->data;
		if (pItem->pIcon == pIcon && _item_is_visible (pItem))
			pList = g_list_append (pList, pItem);
	}
	return pList;
}

CDStatusNotifierItem *cd_tray_inline_item_at_pointer (Icon *pIcon)
{
	GList *pList = cd_tray_inline_items_of (pIcon);
	CDStatusNotifierItem *pFound = pList ? pList->data : NULL;
	int k = g_list_length (pList);
	if (k > 1 && myContainer != NULL)
	{
		// the mouse along the icon's height, in the icon's own pixels (as Compact mode does)
		double fSizeX, fSizeY;
		cairo_dock_get_current_icon_size (pIcon, myContainer, &fSizeX, &fSizeY);
		int iWidth = cairo_dock_icon_get_allocated_width (pIcon);
		int iHeight = cairo_dock_icon_get_allocated_height (pIcon);
		double y = (myContainer->bIsHorizontal ?
			(myContainer->iMouseY - pIcon->fDrawY) : (myContainer->iMouseX - pIcon->fDrawX)) / fSizeY * iHeight;
		// same geometry as the column's picture (see _load_item_image)
		int s = MAX (1, MIN (iWidth, iHeight / myConfig.iInlineLines));
		double top = (iHeight - myConfig.iInlineLines * s) / 2.;  // as drawn: rows start where a full column's do
		int row = CLAMP ((int) ((y - top) / s), 0, k - 1);
		pFound = g_list_nth_data (pList, row);
	}
	g_list_free (pList);
	return pFound;
}

CDStatusNotifierItem *cd_tray_inline_hovered_item (void)
{
	return s_pHoveredItem;
}

static guint s_iRelayoutId = 0;
static gboolean _relayout (G_GNUC_UNUSED gpointer data)
{
	s_iRelayoutId = 0;
	if (myApplet != NULL && myConfig.bInlineMode)
		cd_satus_notifier_load_icons_from_items ();
	return G_SOURCE_REMOVE;
}

void cd_tray_inline_relayout_soon (void)
{
	if (s_iRelayoutId == 0)
		s_iRelayoutId = g_idle_add (_relayout, NULL);
}

void cd_tray_inline_discard_icon (Icon *pIcon)
{
	if (pIcon != NULL)
	{
		_forget_icon (pIcon);
		gldi_object_unref (GLDI_OBJECT (pIcon));
	}
	cd_tray_inline_relayout_soon ();
}

// The hover label of a column: the name of the item under the mouse.
gboolean cd_tray_inline_on_mouse_moved (GldiModuleInstance *myApplet, GldiContainer *pContainer, G_GNUC_UNUSED gboolean *bStartAnimation)
{
	CD_APPLET_ENTER;
	if (! CD_TRAY_INLINE_ROWS || ! CAIRO_DOCK_IS_DOCK (pContainer))
		CD_APPLET_LEAVE (GLDI_NOTIFICATION_LET_PASS);
	Icon *pIcon = cairo_dock_get_pointed_icon (CAIRO_DOCK (pContainer)->icons);
	CDStatusNotifierItem *pItem = (pIcon && cd_tray_inline_owns_icon (pIcon)) ? cd_tray_inline_item_at_pointer (pIcon) : NULL;
	if (pItem != s_pHoveredItem)
	{
		s_pHoveredItem = pItem;
		if (pItem != NULL)
		{
			gchar *cLabel = cd_satus_notifier_item_label (pItem);
			if (g_strcmp0 (cLabel, pIcon->cName) != 0)
			{
				gldi_icon_set_name (pIcon, cLabel);
				cairo_dock_redraw_container (pContainer);
			}
			g_free (cLabel);
		}
	}
	CD_APPLET_LEAVE (GLDI_NOTIFICATION_LET_PASS);
}
