#include "native.h"

#include <gio/gio.h>
#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_X11
#include <gdk/gdkx.h>
#endif
#include <string.h>

typedef struct {
    GMainLoop *loop;
    const char *handle;
    GVariant *response;
} request;

static void response_received(GDBusConnection *connection, const char *sender, const char *path,
                              const char *interface, const char *signal, GVariant *args, void *data) {
    (void)connection;
    (void)sender;
    (void)interface;
    (void)signal;
    request *pick = data;
    if (pick->handle && !strcmp(path, pick->handle) && !pick->response) {
        pick->response = g_variant_ref(args);
        g_main_loop_quit(pick->loop);
    }
}

static void portal_changed(GObject *proxy, GParamSpec *property, void *data) {
    (void)proxy;
    (void)property;
    g_main_loop_quit(data);
}

static desktop_result unavailable(char *error) {
    g_snprintf(error, ERROR_BYTES, "Enable xdg-desktop-portal and a desktop backend with FileChooser v3 "
               "or newer in your session, then try again.");
    return DESKTOP_ERROR;
}

static desktop_result selected_folder(GVariant *response, char *path, char *error) {
    if (!response || !g_variant_is_of_type(response, G_VARIANT_TYPE("(ua{sv})"))) {
        return unavailable(error);
    }
    guint32 status;
    g_autoptr(GVariant) results = NULL;
    g_variant_get(response, "(u@a{sv})", &status, &results);
    if (status == 1) {
        return DESKTOP_CANCEL;
    }
    g_auto(GStrv) uris = NULL;
    if (status || !g_variant_lookup(results, "uris", "^as", &uris) || !uris[0] || uris[1]) {
        return unavailable(error);
    }
    g_autofree char *host = NULL;
    g_autofree char *folder = g_filename_from_uri(uris[0], &host, NULL);
    if (!folder || (host && *host && g_ascii_strcasecmp(host, "localhost")) ||
        !g_path_is_absolute(folder) || !g_utf8_validate(folder, -1, NULL) || strlen(folder) >= PATH_BYTES) {
        g_snprintf(error, ERROR_BYTES, "Choose one local folder with a UTF-8 path shorter than %d bytes.", PATH_BYTES);
        return DESKTOP_ERROR;
    }
    memcpy(path, folder, strlen(folder) + 1);
    return DESKTOP_OK;
}

desktop_result native_pick(void *owner, const char *title, char *path, char *error) {
    g_autoptr(GDBusProxy) portal = g_dbus_proxy_new_for_bus_sync(
        G_BUS_TYPE_SESSION, G_DBUS_PROXY_FLAGS_NONE, NULL, "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser", NULL, NULL);
    g_autoptr(GVariant) version = portal ? g_dbus_proxy_get_cached_property(portal, "version") : NULL;
    g_autofree char *sender = portal ? g_dbus_proxy_get_name_owner(portal) : NULL;
    if (!sender || !version || !g_variant_is_of_type(version, G_VARIANT_TYPE_UINT32) ||
        g_variant_get_uint32(version) < 3) {
        return unavailable(error);
    }

    char parent[64] = "";
#ifdef GDK_WINDOWING_X11
    GdkWindow *window = gtk_widget_get_window(GTK_WIDGET(owner));
    if (GDK_IS_X11_WINDOW(window)) {
        g_snprintf(parent, sizeof(parent), "x11:%lx", gdk_x11_window_get_xid(window));
    }
#endif
    GVariantBuilder options;
    g_variant_builder_init(&options, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&options, "{sv}", "directory", g_variant_new_boolean(TRUE));
    g_variant_builder_add(&options, "{sv}", "multiple", g_variant_new_boolean(FALSE));

    // Subscribe first. A fast backend can send Response before OpenFile returns.
    // The same main context dispatches signals once we know the request path.
    GDBusConnection *connection = g_dbus_proxy_get_connection(portal);
    request pick = {.loop = g_main_loop_new(NULL, FALSE)};
    gulong changed = g_signal_connect(portal, "notify::g-name-owner", G_CALLBACK(portal_changed), pick.loop);
    guint id = g_dbus_connection_signal_subscribe(connection, sender, "org.freedesktop.portal.Request",
        "Response", NULL, NULL, G_DBUS_SIGNAL_FLAGS_NONE, response_received, &pick, NULL);
    g_autoptr(GVariant) reply = g_dbus_proxy_call_sync(portal, "OpenFile",
        g_variant_new("(ssa{sv})", parent, title, &options), G_DBUS_CALL_FLAGS_NONE, -1, NULL, NULL);
    if (reply && g_variant_is_of_type(reply, G_VARIANT_TYPE("(o)"))) {
        g_variant_get(reply, "(&o)", &pick.handle);
        gboolean sensitive = gtk_widget_get_sensitive(GTK_WIDGET(owner));
        gtk_widget_set_sensitive(GTK_WIDGET(owner), FALSE);
        g_main_loop_run(pick.loop);
        gtk_widget_set_sensitive(GTK_WIDGET(owner), sensitive);
    }
    g_dbus_connection_signal_unsubscribe(connection, id);
    g_signal_handler_disconnect(portal, changed);
    g_main_loop_unref(pick.loop);
    desktop_result result = selected_folder(pick.response, path, error);
    g_clear_pointer(&pick.response, g_variant_unref);
    return result;
}

bool native_can_trash(const char *path) {
    g_autoptr(GFile) folder = g_file_new_for_path(path);
    g_autoptr(GFileInfo) info = g_file_query_info(folder,
        G_FILE_ATTRIBUTE_STANDARD_TYPE "," G_FILE_ATTRIBUTE_ACCESS_CAN_TRASH,
        G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, NULL, NULL);
    return info && g_file_info_get_file_type(info) == G_FILE_TYPE_DIRECTORY &&
           g_file_info_get_attribute_boolean(info, G_FILE_ATTRIBUTE_ACCESS_CAN_TRASH);
}

desktop_result native_trash(void *owner, const char *path, char *error) {
    (void)owner;
    g_autoptr(GFile) folder = g_file_new_for_path(path);
    g_autoptr(GError) failure = NULL;
    if (g_file_trash(folder, NULL, &failure)) {
        return DESKTOP_OK;
    }
    if (g_error_matches(failure, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
        return DESKTOP_CANCEL;
    }
    g_snprintf(error, ERROR_BYTES, "Could not move this folder to the system trash. %s", failure->message);
    return DESKTOP_ERROR;
}
