cmake_minimum_required (VERSION 3.10)
project ("cairo-tray" C)

# Cairo-Tray: a tray applet for Cairo-Dock, built separately against the installed
# Cairo-Dock (gldi). Based on the Status-Notifier applet from cairo-dock-plug-ins.
set (VERSION "1.2.0")

include (GNUInstallDirs)

# Same compiler settings as cairo-dock-plug-ins: the Cairo-Dock headers use OpenGL
# extension functions, which need GL_GLEXT_PROTOTYPES to be declared.
add_definitions (-std=gnu99 -Wall -Werror-implicit-function-declaration)
add_definitions (-DGL_GLEXT_PROTOTYPES="1")
find_package (PkgConfig REQUIRED)
pkg_check_modules ("PACKAGE" REQUIRED "gldi>=3.7.0" "glib-2.0>=2.36" "gio-2.0")
pkg_check_modules ("DBUSMENU_GTK" REQUIRED "dbusmenu-gtk3-0.4")

# Install where the running Cairo-Dock looks for plug-ins (from gldi.pc).
pkg_get_variable (pluginsdir gldi pluginsdir)
pkg_get_variable (pluginsdatarootdir gldi pluginsdatarootdir)
pkg_get_variable (plugins_gettext gldi plugins_gettext)
pkg_get_variable (pkgdatadir gldi pkgdatadir)
pkg_get_variable (dock_version gldi version)
if (NOT dock_version)
	set (dock_version "${PACKAGE_gldi_VERSION}")
endif ()
set (cairo_traydatadir "${pluginsdatarootdir}/plug-ins/Cairo-Tray")

set (PACKAGE_CAIRO_TRAY "cd-cairo-tray")
set (VERSION_CAIRO_TRAY "${VERSION}")
set (GETTEXT_CAIRO_TRAY "${plugins_gettext}")
# The Indicator Application Service's ApplicationAdded signal has had 'hint' and 'title'
# for many years; Status-Notifier detects old versions, we just assume current ones.
set (INDICATOR_APPLICATIONADDED_HAS_HINT 1)
set (INDICATOR_APPLICATIONADDED_HAS_TITLE 1)

message (STATUS "Cairo-Tray ${VERSION} for Cairo-Dock ${dock_version}")
message (STATUS "  plug-in:  ${pluginsdir}")
message (STATUS "  data:     ${cairo_traydatadir}")

configure_file (${CMAKE_CURRENT_SOURCE_DIR}/data/Cairo-Tray.conf.in ${CMAKE_CURRENT_BINARY_DIR}/data/Cairo-Tray.conf)
add_subdirectory (src)
add_subdirectory (data)
add_subdirectory (watcher)
