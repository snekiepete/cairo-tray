SET (cd-cairo-tray_LIB_SRCS
	applet-init.c           applet-init.h
	applet-config.c         applet-config.h
	applet-host.c           applet-host.h
	applet-host-kde.c       applet-host-kde.h
	applet-host-ias.c       applet-host-ias.h
	applet-item.c           applet-item.h
	applet-inline.c         applet-inline.h
	applet-wifi-badge.c     applet-wifi-badge.h
	applet-draw.c           applet-draw.h
	applet-notifications.c  applet-notifications.h
	applet-struct.h
)

add_library (${PACKAGE_CAIRO_TRAY} SHARED ${cd-cairo-tray_LIB_SRCS})
set_target_properties (${PACKAGE_CAIRO_TRAY} PROPERTIES PREFIX "lib")

add_definitions (-DMY_APPLET_SHARE_DATA_DIR="${cairo_traydatadir}")
add_definitions (-DMY_APPLET_PREVIEW_FILE="preview.jpg")
add_definitions (-DMY_APPLET_CONF_FILE="Cairo-Tray.conf")
add_definitions (-DMY_APPLET_USER_DATA_DIR="Cairo-Tray")
add_definitions (-DMY_APPLET_VERSION="${VERSION_CAIRO_TRAY}")
add_definitions (-DMY_APPLET_GETTEXT_DOMAIN="${GETTEXT_CAIRO_TRAY}")
add_definitions (-DMY_APPLET_DOCK_VERSION="${dock_version}")
add_definitions (-DMY_APPLET_ICON_FILE="icon.png")
add_definitions (-DINDICATOR_APPLICATIONADDED_HAS_HINT=${INDICATOR_APPLICATIONADDED_HAS_HINT})
add_definitions (-DINDICATOR_APPLICATIONADDED_HAS_TITLE=${INDICATOR_APPLICATIONADDED_HAS_TITLE})
add_definitions (-DCD_PLUGINS_DIR="${pluginsdir}")

target_include_directories (${PACKAGE_CAIRO_TRAY} PRIVATE ${PACKAGE_INCLUDE_DIRS} ${DBUSMENU_GTK_INCLUDE_DIRS})
target_link_libraries (${PACKAGE_CAIRO_TRAY} ${PACKAGE_LINK_LIBRARIES} ${DBUSMENU_GTK_LINK_LIBRARIES})

install (TARGETS ${PACKAGE_CAIRO_TRAY} DESTINATION ${pluginsdir})
