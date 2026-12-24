/**
* Cairo-Tray: Wi-Fi signal badge on nm-applet's icon (Kenny Glow style).
* GPL-3.0-or-later.
*/
#include <string.h>
#include <math.h>
#include <cairo-dock.h>

#include "applet-struct.h"
#include "applet-wifi-badge.h"
#include "applet-inline.h"

#define NM_NAME   "org.freedesktop.NetworkManager"
#define NM_PATH   "/org/freedesktop/NetworkManager"
#define NM_IFACE  "org.freedesktop.NetworkManager"
#define NM_ACTIVE "org.freedesktop.NetworkManager.Connection.Active"
#define NM_WIFI   "org.freedesktop.NetworkManager.Device.Wireless"
#define NM_AP     "org.freedesktop.NetworkManager.AccessPoint"
#define BADGE_PX  160       // overlay buffer size along the icon's longer side
#define BADGE_SCALE 1.0     // the overlay covers the whole icon; the orb is placed inside it

static GDBusConnection *s_pBus = NULL;
static guint s_iWatch = 0, s_iSub = 0, s_iRecompute = 0, s_iRefresh = 0;
static gint s_iStrength = -1;   // -1: no Wi-Fi in use -> no badge
static gchar *s_cAccessPoint = NULL;
static gboolean s_bRunning = FALSE;
static const int s_key = 0;     // identifies our overlay
#define BADGE_KEY ((gpointer) &s_key)

// ---------------------------------------------------------------- D-Bus helpers

static GVariant *_get_prop (const gchar *cPath, const gchar *cIface, const gchar *cProp)
{
	if (! s_pBus || ! cPath || strcmp (cPath, "/") == 0)
		return NULL;
	GVariant *r = g_dbus_connection_call_sync (s_pBus, NM_NAME, cPath,
		"org.freedesktop.DBus.Properties", "Get",
		g_variant_new ("(ss)", cIface, cProp), G_VARIANT_TYPE ("(v)"),
		G_DBUS_CALL_FLAGS_NONE, 500, NULL, NULL);
	if (! r)
		return NULL;
	GVariant *v = NULL;
	g_variant_get (r, "(v)", &v);
	g_variant_unref (r);
	return v;
}

static gchar *_get_path (const gchar *cPath, const gchar *cIface, const gchar *cProp)
{
	GVariant *v = _get_prop (cPath, cIface, cProp);
	gchar *s = NULL;
	if (v && g_variant_is_of_type (v, G_VARIANT_TYPE_OBJECT_PATH))
		s = g_variant_dup_string (v, NULL);
	if (v) g_variant_unref (v);
	return s;
}

// Strength of the access point the primary connection uses, or -1 if that isn't Wi-Fi.
static gint _read_strength (gchar **cApOut)
{
	gint iStrength = -1;
	gchar *cPrimary = _get_path (NM_PATH, NM_IFACE, "PrimaryConnection");
	GVariant *t = _get_prop (cPrimary, NM_ACTIVE, "Type");
	if (t && g_variant_is_of_type (t, G_VARIANT_TYPE_STRING)
	&& strcmp (g_variant_get_string (t, NULL), "802-11-wireless") == 0)
	{
		GVariant *devs = _get_prop (cPrimary, NM_ACTIVE, "Devices");
		if (devs && g_variant_is_of_type (devs, G_VARIANT_TYPE ("ao")) && g_variant_n_children (devs) > 0)
		{
			const gchar *cDev = NULL;
			g_variant_get_child (devs, 0, "&o", &cDev);
			gchar *cAp = _get_path (cDev, NM_WIFI, "ActiveAccessPoint");
			GVariant *s = _get_prop (cAp, NM_AP, "Strength");
			if (s && g_variant_is_of_type (s, G_VARIANT_TYPE_BYTE))
			{
				iStrength = g_variant_get_byte (s);
				*cApOut = cAp;
				cAp = NULL;
			}
			if (s) g_variant_unref (s);
			g_free (cAp);
		}
		if (devs) g_variant_unref (devs);
	}
	if (t) g_variant_unref (t);
	g_free (cPrimary);
	return iStrength;
}

// ---------------------------------------------------------------- drawing

static void _rgb (cairo_pattern_t *p, double o, guint32 c, double a)
{
	cairo_pattern_add_color_stop_rgba (p, o, ((c >> 16) & 0xff) / 255., ((c >> 8) & 0xff) / 255., (c & 0xff) / 255., a);
}

// The dock stretches an overlay to the icon's shape, and inline tray icons are narrower
// than they are tall, so the buffer gets the icon's proportions and the orb is drawn
// round inside it, in the lower-right corner.
static cairo_surface_t *_draw_badge (gint iStrength, int W, int H, gboolean bNumber)
{
	// rim colours by signal quality, as for every Kenny Glow tray badge: the theme colour when
	// strong (cyan, or denim when the dock uses a Kenny-Glow-Denim icon theme), amber fair, red weak
	guint32 a, b, g;
	gboolean bDenim = (myIconsParam.cIconTheme && g_strstr_len (myIconsParam.cIconTheme, -1, "Denim") != NULL);
	if (iStrength >= 60 && bDenim) { a = 0x5f9ff2; b = 0x1550b0; g = 0x3d82e6; }
	else if (iStrength >= 60) { a = 0x5ef2ff; b = 0x2f7bff; g = 0x3fd8ff; }
	else if (iStrength >= 35) { a = 0xffd166; b = 0xff7a3d; g = 0xffb347; }
	else                      { a = 0xff8a95; b = 0xe02a3d; g = 0xff4d5e; }

	// Same geometry as the standard Kenny Glow tray badge (kenny_badge.py): within the square the
	// tray draws the icon's picture in (centred, side = the shorter dimension), the orb is centred
	// at (97,97) with radius 28 on a 128 grid.
	const double q = MIN (W, H), ox = (W - q) / 2, oy = (H - q) / 2;
	const double r = q * 28. / 128, cx = ox + q * 97. / 128, cy = oy + q * 97. / 128, S = r / 0.37;
	cairo_surface_t *surf = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, W, H);
	cairo_t *cr = cairo_create (surf);

	// outer glow
	cairo_pattern_t *p = cairo_pattern_create_radial (cx, cy, r * 0.9, cx, cy, S / 2);
	_rgb (p, 0, g, 0.55); _rgb (p, 1, g, 0);
	cairo_set_source (cr, p); cairo_paint (cr); cairo_pattern_destroy (p);
	// dark edge
	cairo_arc (cr, cx, cy, r + S * 0.035, 0, 2 * G_PI);
	cairo_set_source_rgb (cr, 0x05 / 255., 0x07 / 255., 0x0b / 255.); cairo_fill (cr);
	// glass body
	p = cairo_pattern_create_linear (0, cy - r, 0, cy + r);
	_rgb (p, 0, 0x2b3140, 1); _rgb (p, 1, 0x0c0f16, 1);
	cairo_arc (cr, cx, cy, r, 0, 2 * G_PI); cairo_set_source (cr, p); cairo_fill (cr); cairo_pattern_destroy (p);
	// gloss on the top half
	p = cairo_pattern_create_linear (0, cy - r, 0, cy + r);
	_rgb (p, 0, 0xffffff, 0.35); _rgb (p, 0.5, 0xffffff, 0.05); _rgb (p, 0.52, 0xffffff, 0);
	cairo_arc (cr, cx, cy, r, 0, 2 * G_PI); cairo_set_source (cr, p); cairo_fill (cr); cairo_pattern_destroy (p);
	// coloured rim
	p = cairo_pattern_create_linear (cx - r, cy - r, cx + r, cy + r);
	_rgb (p, 0, 0xffffff, 1); _rgb (p, 0.25, a, 1); _rgb (p, 1, b, 1);
	cairo_arc (cr, cx, cy, r - S * 0.025, 0, 2 * G_PI);
	cairo_set_line_width (cr, S * 0.05); cairo_set_source (cr, p); cairo_stroke (cr); cairo_pattern_destroy (p);
	if (! bNumber)  // too small to read (Inline rows): the rim colour tells the quality
	{
		cairo_destroy (cr);
		return surf;
	}
	// number: white with a dark outline, sized to fit
	gchar cText[8];
	g_snprintf (cText, sizeof cText, "%d", iStrength);
	cairo_select_font_face (cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
	double fs = S * 0.42;
	cairo_text_extents_t ext;
	cairo_set_font_size (cr, fs);
	cairo_text_extents (cr, cText, &ext);
	if (ext.width > r * 1.45)
	{
		fs *= r * 1.45 / ext.width;
		cairo_set_font_size (cr, fs);
		cairo_text_extents (cr, cText, &ext);
	}
	cairo_move_to (cr, cx - ext.width / 2 - ext.x_bearing, cy - ext.height / 2 - ext.y_bearing);
	cairo_text_path (cr, cText);
	cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
	cairo_set_line_width (cr, S * 0.07);
	cairo_set_source_rgb (cr, 0x05 / 255., 0x07 / 255., 0x0b / 255.);
	cairo_stroke_preserve (cr);
	cairo_set_source_rgb (cr, 1, 1, 1);
	cairo_fill (cr);

	cairo_destroy (cr);
	return surf;
}

// ---------------------------------------------------------------- applying to nm-applet's icon

static CDStatusNotifierItem *_find_nm_item (void)
{
	if (myApplet == NULL || myApplet->pData == NULL)
		return NULL;
	for (GList *it = myData.pItems; it != NULL; it = it->next)
	{
		CDStatusNotifierItem *pItem = it->data;
		if (pItem && pItem->cId && g_str_has_prefix (pItem->cId, "nm-applet"))
			return pItem;
	}
	return NULL;
}

void cd_tray_wifi_badge_paint (cairo_t *ctx, CDStatusNotifierItem *pItem, double x, double y, int iSize)
{
	if (! s_bRunning || s_iStrength < 0 || iSize <= 0 || pItem == NULL || pItem != _find_nm_item ())
		return;
	// bigger than in one row (the orb's edge on the square's lower-right corner), and with
	// the number only if it can be read
	int b = iSize * 13 / 10;
	double off = iSize - b * 125. / 128;
	cairo_surface_t *surf = _draw_badge (s_iStrength, b, b, iSize >= 28);
	cairo_save (ctx);
	cairo_rectangle (ctx, x, y, iSize, iSize);
	cairo_clip (ctx);
	cairo_set_source_surface (ctx, surf, x + off, y + off);
	cairo_paint (ctx);
	cairo_restore (ctx);
	cairo_surface_destroy (surf);
}

static void _apply (void)
{
	CDStatusNotifierItem *pItem = _find_nm_item ();
	Icon *pIcon = pItem ? pItem->pIcon : NULL;
	if (pIcon == NULL)
		return;
	if (CD_TRAY_INLINE_ROWS && cd_tray_inline_owns_icon (pIcon))
	{
		// the badge is part of the column's picture (one square among the rows)
		cairo_dock_remove_overlay_at_position (pIcon, CAIRO_OVERLAY_LOWER_RIGHT, BADGE_KEY);
		if (pIcon->image.pSurface != NULL && pIcon->pContainer != NULL)
		{
			cairo_dock_reload_icon_image (pIcon, pIcon->pContainer);
			cairo_dock_redraw_icon (pIcon);
		}
		return;
	}
	if (s_bRunning && s_iStrength >= 0)
	{
		int iw = pIcon->image.iWidth > 0 ? pIcon->image.iWidth : pIcon->iRequestedDisplayWidth;
		int ih = pIcon->image.iHeight > 0 ? pIcon->image.iHeight : pIcon->iRequestedDisplayHeight;
		int W = BADGE_PX, H = BADGE_PX;
		if (iw > 0 && ih > 0)
		{
			if (iw < ih) W = MAX (1, BADGE_PX * iw / ih);
			else H = MAX (1, BADGE_PX * ih / iw);
		}
		cairo_surface_t *surf = _draw_badge (s_iStrength, W, H, TRUE);
		CairoOverlay *pOverlay = cairo_dock_add_overlay_from_surface (pIcon, surf, W, H,
			CAIRO_OVERLAY_LOWER_RIGHT, BADGE_KEY);  // replaces our previous badge
		if (pOverlay)
			cairo_dock_set_overlay_scale (pOverlay, BADGE_SCALE);
		else
			cairo_surface_destroy (surf);
	}
	else
		cairo_dock_remove_overlay_at_position (pIcon, CAIRO_OVERLAY_LOWER_RIGHT, BADGE_KEY);
	cairo_dock_redraw_icon (pIcon);
}

static gboolean _recompute (G_GNUC_UNUSED gpointer data)
{
	s_iRecompute = 0;
	gchar *cAp = NULL;
	s_iStrength = _read_strength (&cAp);
	g_free (s_cAccessPoint);
	s_cAccessPoint = cAp;
	_apply ();
	return G_SOURCE_REMOVE;
}

static void _recompute_soon (void)
{
	if (s_iRecompute == 0)
		s_iRecompute = g_timeout_add (250, _recompute, NULL);
}

static gboolean _refresh (G_GNUC_UNUSED gpointer data)
{
	s_iRefresh = 0;
	_apply ();
	return G_SOURCE_REMOVE;
}

void cd_tray_wifi_badge_refresh_soon (void)
{
	if (s_bRunning && s_iRefresh == 0)
		s_iRefresh = g_idle_add (_refresh, NULL);
}

// ---------------------------------------------------------------- NetworkManager signals

static void _on_props_changed (G_GNUC_UNUSED GDBusConnection *c, G_GNUC_UNUSED const gchar *sender,
	const gchar *cPath, G_GNUC_UNUSED const gchar *iface, G_GNUC_UNUSED const gchar *signal,
	GVariant *params, G_GNUC_UNUSED gpointer data)
{
	const gchar *cIface = NULL;
	GVariant *changed = NULL;
	if (! g_variant_is_of_type (params, G_VARIANT_TYPE ("(sa{sv}as)")))
		return;
	g_variant_get (params, "(&s@a{sv}*)", &cIface, &changed, NULL);
	if (strcmp (cIface, NM_AP) == 0)
	{
		guchar s;
		if (s_cAccessPoint && strcmp (cPath, s_cAccessPoint) == 0
		&& g_variant_lookup (changed, "Strength", "y", &s) && (gint) s != s_iStrength)
		{
			s_iStrength = s;  // the common case: just the signal moving
			_apply ();
		}
	}
	else if ((strcmp (cIface, NM_IFACE) == 0 && g_variant_lookup_value (changed, "PrimaryConnection", NULL))
	|| (strcmp (cIface, NM_WIFI) == 0 && g_variant_lookup_value (changed, "ActiveAccessPoint", NULL))
	|| strcmp (cIface, NM_ACTIVE) == 0)
	{
		_recompute_soon ();
	}
	g_variant_unref (changed);
}

static void _on_nm_appeared (G_GNUC_UNUSED GDBusConnection *c, G_GNUC_UNUSED const gchar *name,
	G_GNUC_UNUSED const gchar *owner, G_GNUC_UNUSED gpointer data)
{
	_recompute_soon ();
}

static void _on_nm_vanished (G_GNUC_UNUSED GDBusConnection *c, G_GNUC_UNUSED const gchar *name,
	G_GNUC_UNUSED gpointer data)
{
	s_iStrength = -1;
	g_free (s_cAccessPoint);
	s_cAccessPoint = NULL;
	_apply ();
}

// ---------------------------------------------------------------- start / stop

void cd_tray_wifi_badge_start (void)
{
	if (s_bRunning)
		return;
	s_pBus = g_bus_get_sync (G_BUS_TYPE_SYSTEM, NULL, NULL);
	if (! s_pBus)
	{
		cd_warning ("Cairo-Tray: no system bus, so no Wi-Fi badge");
		return;
	}
	s_bRunning = TRUE;
	s_iSub = g_dbus_connection_signal_subscribe (s_pBus, NM_NAME, "org.freedesktop.DBus.Properties",
		"PropertiesChanged", NULL, NULL, G_DBUS_SIGNAL_FLAGS_NONE, _on_props_changed, NULL, NULL);
	s_iWatch = g_bus_watch_name_on_connection (s_pBus, NM_NAME, G_BUS_NAME_WATCHER_FLAGS_NONE,
		_on_nm_appeared, _on_nm_vanished, NULL, NULL);
}

void cd_tray_wifi_badge_stop (void)
{
	if (! s_bRunning)
		return;
	s_bRunning = FALSE;
	if (s_iRecompute) { g_source_remove (s_iRecompute); s_iRecompute = 0; }
	if (s_iRefresh) { g_source_remove (s_iRefresh); s_iRefresh = 0; }
	if (s_iWatch) { g_bus_unwatch_name (s_iWatch); s_iWatch = 0; }
	if (s_iSub) { g_dbus_connection_signal_unsubscribe (s_pBus, s_iSub); s_iSub = 0; }
	_apply ();  // removes the badge while the icon still exists
	s_iStrength = -1;
	g_free (s_cAccessPoint);
	s_cAccessPoint = NULL;
	g_clear_object (&s_pBus);
}
