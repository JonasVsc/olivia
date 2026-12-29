#include "launcher.h"

#include <gtk/gtk.h>
#include <stdlib.h>

typedef struct {
    launcher *app;
    GtkWidget *window, *folder, *list, *selection, *name, *preview, *status, *log;
    GtkWidget *buttons[REFRESH];
    bool modal, closing;
} ui;

bool ui_confirm(void *owner, const char *title, const char *message, bool danger) {
    GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(owner), GTK_DIALOG_MODAL,
        GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE, "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", message);
    GtkWidget *cancel = gtk_dialog_add_button(GTK_DIALOG(dialog), "_Cancel", GTK_RESPONSE_CANCEL);
    gtk_dialog_add_button(GTK_DIALOG(dialog), danger ? "Move to _trash" : "_Trust and open",
                          GTK_RESPONSE_ACCEPT);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
    gtk_widget_grab_focus(cancel);
    int result = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    return result == GTK_RESPONSE_ACCEPT;
}

static void destination(GtkEditable *field, ui *u) {
    const char *name = gtk_entry_get_text(GTK_ENTRY(field));
    char path[PATH_BYTES];
    bool valid = launcher_destination(u->app, name, path);
    gtk_entry_set_text(GTK_ENTRY(u->preview),
                       valid ? path : *name ? "Enter a valid project folder name." : "");
    gtk_widget_set_sensitive(u->buttons[CREATE], valid && !launcher_read(u->app)->busy);
}

static void remove_row(GtkWidget *row, gpointer data) {
    (void)data;
    gtk_widget_destroy(row);
}

static void projects(ui *u, const launcher_view *v) {
    gtk_container_foreach(GTK_CONTAINER(u->list), remove_row, NULL);
    for (size_t i = 0; i < v->count; ++i) {
        GtkWidget *label = gtk_label_new(launcher_name(u->app, i));
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        gtk_widget_set_margin_start(label, 6);
        gtk_widget_set_margin_top(label, 4);
        gtk_widget_set_margin_bottom(label, 4);
        gtk_list_box_insert(GTK_LIST_BOX(u->list), label, -1);
        if (i == v->selected) {
            gtk_list_box_select_row(GTK_LIST_BOX(u->list),
                                    GTK_LIST_BOX_ROW(gtk_widget_get_parent(label)));
        }
    }
    gtk_widget_show_all(u->list);
}

static void set_text(GtkWidget *view, const char *text, bool scroll) {
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
    char *valid = g_utf8_make_valid(text, -1);
    gtk_text_buffer_set_text(buffer, valid, -1);
    g_free(valid);
    if (scroll) {
        GtkTextIter end;
        gtk_text_buffer_get_end_iter(buffer, &end);
        gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(view), &end, 0, TRUE, 0, 1);
    }
}

static void update(ui *u, bool reload) {
    const launcher_view *v = launcher_read(u->app);
    if (reload) {
        gtk_entry_set_text(GTK_ENTRY(u->folder), v->root);
        projects(u, v);
    }
    gtk_entry_set_text(GTK_ENTRY(u->selection), v->path);
    set_text(u->status, v->status, false);
    set_text(u->log, v->log, true);
    gtk_widget_set_sensitive(u->list, !v->busy);
    gtk_widget_set_sensitive(u->buttons[CHOOSE], !v->busy);
    gtk_widget_set_sensitive(u->buttons[EXISTING], !v->busy);
    gtk_widget_set_sensitive(u->buttons[OPEN], !v->busy && v->selected != SIZE_MAX);
    gtk_widget_set_sensitive(u->buttons[TRASH], !v->busy && v->can_delete);
    gtk_widget_set_sensitive(u->buttons[RETRY], !v->busy && v->retry);
    gtk_widget_set_sensitive(u->name, !v->busy && v->root[0]);
    destination(GTK_EDITABLE(u->name), u);
}

static void perform(ui *u, action command) {
    if (u->modal || launcher_read(u->app)->busy) {
        return;
    }
    // Keep nested GTK loops from refreshing the selection during a dialog.
    u->modal = true;
    const char *name = command == CREATE ? gtk_entry_get_text(GTK_ENTRY(u->name)) : NULL;
    launcher_action(u->app, command, name);
    if (command == CHOOSE || command == CREATE) {
        gtk_entry_set_text(GTK_ENTRY(u->name), "");
    }
    update(u, true);
    u->modal = false;
}

static void clicked(GtkWidget *button, ui *u) {
    for (size_t i = 0; i < REFRESH; ++i) {
        if (button == u->buttons[i]) {
            perform(u, (action)i);
            return;
        }
    }
}

static void selected(GtkListBox *list, GtkListBoxRow *row, ui *u) {
    (void)list;
    if (!u->modal && !launcher_read(u->app)->busy) {
        launcher_select(u->app, row ? (size_t)gtk_list_box_row_get_index(row) : SIZE_MAX);
        update(u, false);
    }
}

static gboolean focus(GtkWidget *window, GdkEventFocus *event, ui *u) {
    (void)window;
    (void)event;
    perform(u, REFRESH);
    return FALSE;
}

static gboolean close_window(GtkWidget *window, GdkEvent *event, ui *u) {
    (void)event;
    if (!u->modal) {
        if (launcher_read(u->app)->busy) {
            u->closing = true;
            gtk_widget_hide(window);
        } else {
            gtk_main_quit();
        }
    }
    return TRUE;
}

static gboolean poll_launcher(gpointer data) {
    ui *u = data;
    if (!u->modal && launcher_read(u->app)->busy && launcher_tick(u->app)) {
        bool done = !launcher_read(u->app)->busy;
        if (u->closing && done) {
            gtk_main_quit();
        } else {
            u->modal = true;
            update(u, done);
            u->modal = false;
        }
    }
    return G_SOURCE_CONTINUE;
}

static void button(ui *u, GtkGrid *grid, action id, const char *text, int x, int y, int width) {
    GtkWidget *widget = gtk_button_new_with_mnemonic(text);
    u->buttons[id] = widget;
    gtk_grid_attach(grid, widget, x, y, width, 1);
    g_signal_connect(widget, "clicked", G_CALLBACK(clicked), u);
}

static void label(GtkGrid *grid, const char *text, GtkWidget *target, int y) {
    GtkWidget *widget = gtk_label_new_with_mnemonic(text);
    gtk_label_set_mnemonic_widget(GTK_LABEL(widget), target);
    gtk_widget_set_halign(widget, GTK_ALIGN_START);
    gtk_grid_attach(grid, widget, 0, y, 1, 1);
}

static GtkWidget *entry(GtkGrid *grid, const char *text, int y, int width, bool editable) {
    GtkWidget *widget = gtk_entry_new();
    gtk_editable_set_editable(GTK_EDITABLE(widget), editable);
    gtk_entry_set_has_frame(GTK_ENTRY(widget), editable);
    gtk_widget_set_hexpand(widget, TRUE);
    label(grid, text, widget, y);
    gtk_grid_attach(grid, widget, 1, y, width, 1);
    return widget;
}

static void scroll_area(GtkGrid *grid, GtkWidget *child, int y, int width, int height) {
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll), height);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(scroll), child);
    gtk_grid_attach(grid, scroll, 0, y, width, 1);
}

static void controls(ui *u) {
    GtkGrid *grid = GTK_GRID(gtk_grid_new());
    gtk_grid_set_row_spacing(grid, 8);
    gtk_grid_set_column_spacing(grid, 8);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 16);
    gtk_container_add(GTK_CONTAINER(u->window), GTK_WIDGET(grid));
    u->folder = entry(grid, "Projects folder", 0, 1, false);
    button(u, grid, CHOOSE, "Choose projects _folder…", 2, 0, 2);
    u->list = gtk_list_box_new();
    gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(u->list), FALSE);
    gtk_widget_set_vexpand(u->list, TRUE);
    label(grid, "_Projects", u->list, 1);
    button(u, grid, EXISTING, "Open _existing…", 2, 1, 2);
    scroll_area(grid, u->list, 2, 4, 140);
    u->selection = entry(grid, "Selection", 3, 1, false);
    button(u, grid, TRASH, "_Delete project…", 2, 3, 1);
    button(u, grid, OPEN, "_Open", 3, 3, 1);
    u->name = entry(grid, "_New project", 4, 2, true);
    gtk_widget_set_margin_top(u->name, 12);
    button(u, grid, CREATE, "_Create", 3, 4, 1);
    gtk_widget_set_margin_top(u->buttons[CREATE], 12);
    u->preview = entry(grid, "Destination", 5, 3, false);
    u->status = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(u->status), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(u->status), GTK_WRAP_WORD_CHAR);
    scroll_area(grid, u->status, 6, 3, 50);
    button(u, grid, RETRY, "_Retry", 3, 6, 1);
    u->log = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(u->log), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(u->log), TRUE);
    scroll_area(grid, u->log, 7, 4, 112);
    g_signal_connect(u->list, "row-selected", G_CALLBACK(selected), u);
    g_signal_connect(u->name, "changed", G_CALLBACK(destination), u);
    g_signal_connect(u->window, "focus-in-event", G_CALLBACK(focus), u);
    g_signal_connect(u->window, "delete-event", G_CALLBACK(close_window), u);
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    ui u = {.window = gtk_window_new(GTK_WINDOW_TOPLEVEL), .modal = true};
    gtk_window_set_title(GTK_WINDOW(u.window), "Olivia Launcher");
    gtk_window_set_default_size(GTK_WINDOW(u.window), 840, 610);
    u.app = launcher_start(u.window);
    if (!u.app) {
        GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(u.window), GTK_DIALOG_MODAL,
            GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
            "Cannot initialize the launcher. Check your settings and cache folders.");
        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
        gtk_widget_destroy(u.window);
        return EXIT_FAILURE;
    }
    controls(&u);
    update(&u, true);
    gtk_widget_show_all(u.window);
    gtk_widget_grab_focus(launcher_read(u.app)->root[0] ? u.list : u.buttons[CHOOSE]);
    u.modal = false;
    guint timer = g_timeout_add(75, poll_launcher, &u);
    gtk_main();
    g_source_remove(timer);
    u.modal = true;
    gtk_widget_destroy(u.window);
    launcher_stop(u.app);
    return EXIT_SUCCESS;
}
