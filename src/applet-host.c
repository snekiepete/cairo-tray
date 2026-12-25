/**
* This file is a part of the Cairo-Dock project
*
* Copyright : (C) see the 'copyright' file.
* E-mail    : see the 'copyright' file.
*
* This program is free software; you can redistribute it and/or
* modify it under the terms of the GNU General Public License
* as published by the Free Software Foundation; either version 3
* of the License, or (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
* You should have received a copy of the GNU General Public License
* along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include "applet-struct.h"
#include "applet-item.h"
#include "applet-draw.h"
#include "applet-host.h"
#include "applet-inline.h"
#include "applet-host-kde.h"
#include "applet-host-ias.h"

CDStatusNotifierItem * cd_satus_notifier_find_item_from_service (const gchar *cService, const gchar *cObjectPath)
{
	cd_return_val_if_fail (cService != NULL && cObjectPath != NULL, NULL);
	CDStatusNotifierItem *pItem;
	GList *it;
	for (it = myData.pItems; it != NULL; it = it->next)
	{
		pItem = it->data;
		if (strcmp (pItem->cService, cService) == 0 && strcmp (pItem->cObjectPath, cObjectPath) == 0)
			return pItem;
	}
	return NULL;
}

CDStatusNotifierItem * cd_satus_notifier_find_item_from_position (int iPosition)
{
	CDStatusNotifierItem *pItem;
	GList *it;
	for (it = myData.pItems; it != NULL; it = it->next)
	{
		pItem = it->data;
		if (pItem->iPosition == iPosition)
			return pItem;
	}
	return NULL;
}


  ///////////////////////
 /// Add/remove item ///
///////////////////////

gint _compare_pos (gconstpointer a, gconstpointer b)
{
	const CDStatusNotifierItem *pItemA = (CDStatusNotifierItem*)a;
	const CDStatusNotifierItem *pItemB = (CDStatusNotifierItem*)b;
	if (pItemA->iPosition < pItemB->iPosition) return -1;
	if (pItemA->iPosition > pItemB->iPosition) return 1;
	return 0;
}

void cd_status_notifier_add_item_in_list (CDStatusNotifierItem *pItem)
{
	if (myData.pItems == NULL && ! myConfig.bInlineMode)
		gldi_icon_insert_in_container (myIcon, myContainer, ! CAIRO_DOCK_ANIMATE_ICON);

	myData.pItems = g_list_insert_sorted (myData.pItems, pItem, _compare_pos);
}

void cd_status_notifier_remove_item_in_list (CDStatusNotifierItem *pItem)
{
	myData.pItems = g_list_remove (myData.pItems, pItem);

	if (myData.pItems == NULL && ! myConfig.bInlineMode)
		gldi_icon_detach (myIcon);
}

void cd_satus_notifier_remove_item (const gchar *cService, const gchar *cObjectPath, int iPosition)
{
	CDStatusNotifierItem *pItem = NULL;
	if (cService) pItem = cd_satus_notifier_find_item_from_service (cService,
		(cObjectPath && *cObjectPath) ? cObjectPath : CD_STATUS_NOTIFIER_ITEM_OBJ);
	else pItem = cd_satus_notifier_find_item_from_position (iPosition);
	// not an error since we automatically remove items if they disconnect, but also get
	// removal notifications from the watcher
	if (pItem == NULL) return;
	
	cd_status_notifier_remove_item_in_list (pItem);
	
	if (! _item_is_visible (pItem))  // the item was passive, therefore not visible.
		return;
	if (myConfig.bCompactMode)
	{
		cd_satus_notifier_reload_compact_mode ();
	}
	else
	{
		Icon *pIcon = cd_satus_notifier_get_icon_from_item (pItem);
		CD_TRAY_REMOVE_ICON (pIcon);
	}
	
	cd_debug ("=== item %s removed", pItem->cTitle?pItem->cTitle:pItem->cLabel);
	cd_free_item (pItem);
}


  //////////////////////////
 /// Start/stop service ///
//////////////////////////

/* watch Watcher + IAS ->
Watcher ON -> make proxy -> register -> ok => Get items -> ok => load items
                                                        -> ko => broken; if IAS watched: Get Applications
                                     -> ko => broken; if IAS watched: Get Applications
IAS ON -> make proxy -> watch -> ok => watched; if broken: Get Applications 
                              -> ko => X
*/

void cd_satus_notifier_launch_service (void)
{
	if (myData.pThemePaths == NULL)
		myData.pThemePaths = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);  // (path dir,ref count).
	
	// see if a Watcher and/or an Indicator Application Service (IAS) is on the bus.
	cd_satus_notifier_detect_watcher ();
	cd_satus_notifier_detect_ias ();
}


void cd_satus_notifier_stop_service (void)
{
	// disconnect from the watcher
	cd_satus_notifier_unregister_from_watcher ();
	cd_satus_notifier_unregister_from_ias ();
	
	// Cairo-Tray: remove the icons first, while the items still exist (Inline mode unlinks
	// each item's icon and menu as it removes the icon), then free the items.
	if (myConfig.bInlineMode)
		cd_tray_inline_remove_all ();
	else if (! myConfig.bCompactMode)
		CD_APPLET_DELETE_MY_ICONS_LIST;
	
	// free all the items.
	g_list_free_full (myData.pItems, (GDestroyNotify) cd_free_item);
	myData.pItems = NULL;
	
	// free the themes table.
	g_hash_table_destroy (myData.pThemePaths);
}


void cd_satus_notifier_launch_our_watcher (void)
{
	if (! myData.bHaveIAS && ! myData.bHaveWatcher)
	{
		cd_message ("starting our own watcher...");
		;  // Cairo-Tray: never start the bundled watcher; sn-watcher.py runs from the session.
	}
}

  ///////////////////
 /// THEMES PATH ///
///////////////////

// Icon folders apps gave us that we already added to the dock's icon search path. Kept for
// as long as the plug-in is loaded (also across turning the applet off and on), so a folder
// is added only once; see cd_satus_notifier_remove_theme_path() for why we never remove one.
static GHashTable *s_pAddedIconPaths = NULL;

static void _add_path_to_icon_theme_once (const gchar *cThemePath)
{
	if (s_pAddedIconPaths == NULL)
		s_pAddedIconPaths = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
	if (g_hash_table_contains (s_pAddedIconPaths, cThemePath))
		return;
	g_hash_table_add (s_pAddedIconPaths, g_strdup (cThemePath));
	cairo_dock_add_path_to_icon_theme (cThemePath);
}

void cd_satus_notifier_add_theme_path (const gchar * cThemePath)
{
	cd_return_if_fail (cThemePath != NULL && *cThemePath != '\0');
	int ref = GPOINTER_TO_INT (g_hash_table_lookup (myData.pThemePaths, cThemePath));  // 0 si le theme n'est pas dans la table.
	ref ++;  // on incremente la reference.
	g_hash_table_insert (myData.pThemePaths, g_strdup (cThemePath), GINT_TO_POINTER (ref));  // et on la met a jour dans la table.
	
	if (ref == 1)  // premiere fois qu'on voit ce chemin.
		_add_path_to_icon_theme_once (cThemePath);
}

void cd_satus_notifier_remove_theme_path (const gchar * cThemePath)
{
	cd_return_if_fail (cThemePath != NULL);
	int ref = GPOINTER_TO_INT (g_hash_table_lookup (myData.pThemePaths, cThemePath));
	if (ref == 0)  // pas dans la table, rien a faire (ne devrait pas arriver).
		return;
	
	if (ref == 1)  // derniere reference.
	{
		g_hash_table_remove (myData.pThemePaths, cThemePath);  // on le supprime de la table.
		
		// Cairo-Tray: don't call cairo_dock_remove_path_from_icon_theme(): in Cairo-Dock
		// (3.7.0 and earlier) its search is inverted and it removes the *first* folder of the
		// icon search path (usually ~/.local/share/icons, where user icon themes live), so all
		// the dock's icons fall back to another theme. Keeping an app's icon folder in the
		// search path is harmless; _add_path_to_icon_theme_once() never adds it twice.
	}
	else  // on decremente la reference.
	{
		ref --;
		g_hash_table_insert (myData.pThemePaths, g_strdup (cThemePath), GINT_TO_POINTER (ref));  // et on la met a jour dans la table.
	}
}


void cd_satus_notifier_load_icons_from_items (void)
{
	if (myConfig.bInlineMode)  // each item gets its own icon in the main dock.
	{
		cd_tray_inline_remove_all ();
		// one icon per item, or with rows: one icon per column of up to iInlineLines items
		// (a column goes into the dock once all its items point to it, so it draws them all)
		int iRows = CD_TRAY_INLINE_ROWS ? myConfig.iInlineLines : 1;
		int k = 0;
		Icon *pColumn = NULL;
		GList *pSection = NULL;
		GList *il;
		for (il = myData.pItems; il != NULL; il = il->next)  // in upstream's sorted order (by item position).
		{
			CDStatusNotifierItem *pInlineItem = il->data;
			if (! _item_is_visible (pInlineItem))
				continue;
			if (k % iRows == 0)
			{
				if (pColumn)
					pSection = g_list_append (pSection, pColumn);
				pColumn = cd_satus_notifier_create_icon_for_item (pInlineItem);
			}
			else if (pColumn)
				pInlineItem->pIcon = pColumn;
			k ++;
		}
		if (pColumn)
			pSection = g_list_append (pSection, pColumn);
		if (pSection)
			cd_tray_inline_add_icons (pSection);
		return;
	}
	GList *pIcons = NULL;
	CDStatusNotifierItem *pItem;
	GList *it;
	for (it = myData.pItems; it != NULL; it = it->next)
	{
		pItem = it->data;
		if (_item_is_visible (pItem))
		{
			Icon *pIcon = cd_satus_notifier_create_icon_for_item (pItem);
			if (pIcon)
				pIcons = g_list_prepend (pIcons, pIcon);
		}
	}
	CD_APPLET_LOAD_MY_ICONS_LIST (pIcons, NULL, "Slide", NULL);
}
