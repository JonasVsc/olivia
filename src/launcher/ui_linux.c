#include "screen.h"

#include <gtk/gtk.h>
#include <pango/pangocairo.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    launcher_screen screen;
    GtkWidget *window, *area;
    GtkIMContext *im;
    PangoLayout *layout;
    cairo_t *cr;
    int line_height;
    double wheel_x, wheel_y;
    uint32_t held;
    GQueue deferred;
    bool resize_pending, pasting, discard;
} ui;

static void wrap_prompt(GtkWidget *widget, gpointer data) {
    (void)data;
    if (GTK_IS_LABEL(widget)) {
        gtk_label_set_line_wrap_mode(GTK_LABEL(widget), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_max_width_chars(GTK_LABEL(widget), 100);
    }
}

bool ui_confirm(void *owner, const char *title, const char *message, bool danger) {
    GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(owner), GTK_DIALOG_MODAL,
        GTK_MESSAGE_WARNING, GTK_BUTTONS_NONE, "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", message);
    GtkWidget *area = gtk_message_dialog_get_message_area(GTK_MESSAGE_DIALOG(dialog));
    gtk_container_foreach(GTK_CONTAINER(area), wrap_prompt, nullptr);
    gtk_window_set_resizable(GTK_WINDOW(dialog), TRUE);
    GtkWidget *cancel = gtk_dialog_add_button(GTK_DIALOG(dialog), "_Cancel", GTK_RESPONSE_CANCEL);
    gtk_dialog_add_button(GTK_DIALOG(dialog), danger ? "Move to _trash" : "_Trust and open",
                          GTK_RESPONSE_ACCEPT);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
    gtk_widget_grab_focus(cancel);
    int result = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    return result == GTK_RESPONSE_ACCEPT;
}

static int width(void *context, const char *s, size_t n) {
    ui *u = context;
    int pixels;
    pango_layout_set_text(u->layout, s, (int)n);
    pango_layout_get_pixel_size(u->layout, &pixels, nullptr);
    return pixels;
}

static int height(void *context) {
    const ui *u = context;
    return u->line_height;
}

static void source(cairo_t *cr, uint32_t color) {
    cairo_set_source_rgba(cr, ((color >> 16) & 255) / 255.0, ((color >> 8) & 255) / 255.0,
                          (color & 255) / 255.0, (color >> 24) / 255.0);
}

static void fill(void *context, ui_rect r, uint32_t color) {
    ui *u = context;
    source(u->cr, color);
    cairo_rectangle(u->cr, r.x, r.y, r.width, r.height);
    cairo_fill(u->cr);
}

static void text(void *context, const char *s, size_t n, int x, int y, uint32_t color, ui_rect clip) {
    ui *u = context;
    cairo_save(u->cr);
    cairo_rectangle(u->cr, clip.x, clip.y, clip.width, clip.height);
    cairo_clip(u->cr);
    source(u->cr, color);
    cairo_move_to(u->cr, x, y);
    pango_layout_set_text(u->layout, s, (int)n);
    pango_cairo_show_layout(u->cr, u->layout);
    cairo_restore(u->cr);
}

static gboolean draw(GtkWidget *area, cairo_t *cr, ui *u) {
    (void)area;
    u->cr = cr;
    launcher_screen_paint(&u->screen, (ui_painter){u, fill, text});
    u->cr = nullptr;
    return TRUE;
}

static void cancel_paste(ui *u) {
    u->discard = true;
    GdkEvent *event;
    while ((event = g_queue_pop_head(&u->deferred))) {
        gdk_event_free(event);
    }
}

static void style_changed(GtkWidget *area, ui *u) {
    // A nested dialog can resize the window while the screen rejects reentry.
    u->resize_pending = u->screen.dispatching;
    if (u->resize_pending) {
        return;
    }
    // Discard clicks that refer to the old geometry.
    cancel_paste(u);
    pango_layout_context_changed(u->layout);
    pango_layout_set_text(u->layout, "", 0);
    pango_layout_get_pixel_size(u->layout, nullptr, &u->line_height);
    const launcher_event e = {
        .kind = SCREEN_RESIZE, .width = gtk_widget_get_allocated_width(area),
        .height = gtk_widget_get_allocated_height(area)
    };
    if (launcher_screen_event(&u->screen, e).redraw) {
        gtk_widget_queue_draw(area);
    }
}

static void size_changed(GtkWidget *area, gpointer detail, ui *u) {
    (void)detail;
    style_changed(area, u);
}

static void sensitivity_changed(GtkWidget *window, GParamSpec *property, ui *u) {
    (void)property;
    // GTK clears keyboard focus when the portal disables its owner.
    if (gtk_widget_get_sensitive(window)) {
        gtk_widget_grab_focus(u->area);
    }
}

static void send_event(ui *u, launcher_event event) {
    const launcher_result result = launcher_screen_event(&u->screen, event);
    if (u->resize_pending && !u->screen.dispatching) {
        style_changed(u->area, u);
    }
    if (result.redraw) {
        gtk_widget_queue_draw(u->area);
    }
    if (result.hide) {
        gtk_widget_hide(u->window);
    }
    if (result.quit) {
        gtk_main_quit();
    }
}

static void commit(GtkIMContext *im, const char *s, ui *u) {
    (void)im;
    send_event(u, (launcher_event){.kind = SCREEN_TEXT, .text = s, .length = strlen(s)});
}

static void paste(GtkClipboard *clipboard, const char *s, gpointer data);

static ui_key key(guint value) {
    switch (value) {
    case GDK_KEY_Tab: case GDK_KEY_ISO_Left_Tab: case GDK_KEY_KP_Tab: return UI_KEY_TAB;
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: return UI_KEY_ENTER;
    case GDK_KEY_space: case GDK_KEY_KP_Space: return UI_KEY_SPACE;
    case GDK_KEY_Left: case GDK_KEY_KP_Left: return UI_KEY_LEFT;
    case GDK_KEY_Right: case GDK_KEY_KP_Right: return UI_KEY_RIGHT;
    case GDK_KEY_Up: case GDK_KEY_KP_Up: return UI_KEY_UP;
    case GDK_KEY_Down: case GDK_KEY_KP_Down: return UI_KEY_DOWN;
    case GDK_KEY_Home: case GDK_KEY_KP_Home: return UI_KEY_HOME;
    case GDK_KEY_End: case GDK_KEY_KP_End: return UI_KEY_END;
    case GDK_KEY_Page_Up: case GDK_KEY_KP_Page_Up: return UI_KEY_PAGE_UP;
    case GDK_KEY_Page_Down: case GDK_KEY_KP_Page_Down: return UI_KEY_PAGE_DOWN;
    case GDK_KEY_BackSpace: return UI_KEY_BACKSPACE;
    case GDK_KEY_Delete: case GDK_KEY_KP_Delete: return UI_KEY_DELETE;
    case GDK_KEY_a: case GDK_KEY_A: return UI_KEY_A;
    default: return UI_KEY_NONE;
    }
}

static gboolean keyboard(ui *u, GdkEventKey *event) {
    const guint value = event->keyval;
    const ui_key k = key(value);
    const uint32_t bit = 1u << k;
    const bool shift = (event->state & GDK_SHIFT_MASK) || value == GDK_KEY_ISO_Left_Tab;
    const bool ctrl = event->state & GDK_CONTROL_MASK;
    const bool repeat = u->held & bit;
    if (event->type == GDK_KEY_RELEASE) {
        u->held &= ~bit;
        return gtk_im_context_filter_keypress(u->im, event);
    }
    u->held |= bit;
    if ((ctrl && (value == GDK_KEY_v || value == GDK_KEY_V)) ||
        (shift && (value == GDK_KEY_Insert || value == GDK_KEY_KP_Insert))) {
        if (!launcher_screen_accepts_text(&u->screen)) {
            return TRUE;
        }
        gtk_im_context_reset(u->im);
        u->pasting = true;
        u->discard = false;
        gtk_clipboard_request_text(gtk_widget_get_clipboard(u->area, GDK_SELECTION_CLIPBOARD),
                                   paste, u);
        return TRUE;
    }
    // Space can commit text or activate a button. The screen chooses by focus.
    const bool consumed = gtk_im_context_filter_keypress(u->im, event);
    if (k != UI_KEY_NONE && (!consumed || k == UI_KEY_SPACE)) {
        send_event(u, (launcher_event){.kind = SCREEN_KEY, .key = k, .shift = shift,
                                      .ctrl = ctrl, .repeat = repeat});
        return TRUE;
    }
    return consumed;
}

static int lines(double *fraction, double delta) {
    *fraction += SCREEN_WHEEL_LINES * delta;
    const int whole = (int)*fraction;
    *fraction -= whole;
    return whole;
}

static gboolean input(GtkWidget *area, GdkEvent *event, ui *u) {
    // Another process may own the clipboard. Preserve input order so neither
    // focus changes nor activation can overtake the text they depend on.
    const bool motion = event->type == GDK_MOTION_NOTIFY || event->type == GDK_LEAVE_NOTIFY;
    if (u->pasting && (motion || event->type == GDK_KEY_PRESS || event->type == GDK_KEY_RELEASE ||
                       event->type == GDK_BUTTON_PRESS || event->type == GDK_BUTTON_RELEASE ||
                       event->type == GDK_SCROLL)) {
        const GdkEvent *last = g_queue_peek_tail(&u->deferred);
        if (motion && last && last->type == event->type) {
            gdk_event_free(g_queue_pop_tail(&u->deferred));
        }
        g_queue_push_tail(&u->deferred, gdk_event_copy(event));
        return TRUE;
    }
    launcher_event e = {};
    switch (event->type) {
    case GDK_FOCUS_CHANGE:
        if (event->focus_change.in) {
            gtk_im_context_focus_in(u->im);
            send_event(u, (launcher_event){.kind = SCREEN_FOCUS});
        } else {
            cancel_paste(u);
            u->held = 0;
            gtk_im_context_focus_out(u->im);
            gtk_im_context_reset(u->im);
            send_event(u, (launcher_event){.kind = SCREEN_BLUR});
        }
        return FALSE;
    case GDK_KEY_PRESS:
    case GDK_KEY_RELEASE:
        return keyboard(u, &event->key);
    case GDK_BUTTON_PRESS:
    case GDK_BUTTON_RELEASE:
        if (event->button.button != GDK_BUTTON_PRIMARY) {
            return FALSE;
        }
        if (event->type == GDK_BUTTON_PRESS) {
            gtk_widget_grab_focus(area);
            gtk_im_context_reset(u->im);
        }
        e.kind = event->type == GDK_BUTTON_PRESS ? SCREEN_DOWN : SCREEN_UP;
        break;
    case GDK_LEAVE_NOTIFY:
    case GDK_MOTION_NOTIFY:
        e.kind = SCREEN_MOVE;
        break;
    case GDK_SCROLL:
        e.kind = SCREEN_WHEEL;
        switch (event->scroll.direction) {
        case GDK_SCROLL_UP: e.dy = -SCREEN_WHEEL_LINES; break;
        case GDK_SCROLL_DOWN: e.dy = SCREEN_WHEEL_LINES; break;
        case GDK_SCROLL_LEFT: e.dx = -SCREEN_WHEEL_LINES; break;
        case GDK_SCROLL_RIGHT: e.dx = SCREEN_WHEEL_LINES; break;
        case GDK_SCROLL_SMOOTH:
            e.dx = lines(&u->wheel_x, event->scroll.delta_x);
            e.dy = lines(&u->wheel_y, event->scroll.delta_y);
            break;
        }
        break;
    default:
        return FALSE;
    }
    double x, y;
    GdkModifierType state;
    gdk_event_get_coords(event, &x, &y);
    gdk_event_get_state(event, &state);
    e.x = x < 0 ? -1 : (int)x;
    e.y = y < 0 ? -1 : (int)y;
    e.shift = state & GDK_SHIFT_MASK;
    e.ctrl = state & GDK_CONTROL_MASK;
    send_event(u, e);
    return TRUE;
}

static void paste(GtkClipboard *clipboard, const char *s, gpointer data) {
    (void)clipboard;
    ui *u = data;
    u->pasting = false;
    if (s && !u->discard && !u->screen.closing && gtk_widget_has_focus(u->area)) {
        commit(u->im, s, u);
    }
    GdkEvent *event;
    while (!u->pasting && !u->screen.closing && (event = g_queue_pop_head(&u->deferred))) {
        input(u->area, event, u);
        gdk_event_free(event);
    }
}

static gboolean close_window(GtkWidget *window, GdkEvent *event, ui *u) {
    (void)window;
    (void)event;
    send_event(u, (launcher_event){.kind = SCREEN_CLOSE});
    return TRUE;
}

static gboolean poll_launcher(gpointer data) {
    send_event(data, (launcher_event){.kind = SCREEN_TIMER});
    return G_SOURCE_CONTINUE;
}

static void run(ui *u) {
    u->im = gtk_im_multicontext_new();
    gtk_im_context_set_use_preedit(u->im, FALSE);
    gtk_im_context_set_client_window(u->im, gtk_widget_get_window(u->area));
    g_signal_connect(u->im, "commit", G_CALLBACK(commit), u);
    g_signal_connect(u->area, "draw", G_CALLBACK(draw), u);
    g_signal_connect(u->area, "event", G_CALLBACK(input), u);
    g_signal_connect(u->area, "size-allocate", G_CALLBACK(size_changed), u);
    g_signal_connect(u->area, "notify::scale-factor", G_CALLBACK(size_changed), u);
    g_signal_connect(u->area, "style-updated", G_CALLBACK(style_changed), u);
    g_signal_connect(u->window, "notify::sensitive", G_CALLBACK(sensitivity_changed), u);
    g_signal_connect(u->window, "delete-event", G_CALLBACK(close_window), u);
    gtk_widget_show_all(u->window);
    gtk_widget_grab_focus(u->area);
    style_changed(u->area, u);
    guint timer = g_timeout_add(SCREEN_TIMER_MS, poll_launcher, u);
    gtk_main();
    g_source_remove(timer);
    cancel_paste(u);
    g_signal_handlers_disconnect_by_data(u->window, u);
    g_signal_handlers_disconnect_by_data(u->area, u);
    g_signal_handlers_disconnect_by_data(u->im, u);
    gtk_im_context_set_client_window(u->im, nullptr);
    g_object_unref(u->im);
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    ui u = {.window = gtk_window_new(GTK_WINDOW_TOPLEVEL), .area = gtk_drawing_area_new()};
    gtk_window_set_title(GTK_WINDOW(u.window), "Olivia Launcher");
    gtk_window_set_default_size(GTK_WINDOW(u.window), SCREEN_WIDTH, SCREEN_HEIGHT);
    gtk_widget_set_size_request(u.area, SCREEN_MIN_WIDTH, SCREEN_MIN_HEIGHT);
    gtk_widget_set_can_focus(u.area, TRUE);
    gtk_widget_add_events(u.area, GDK_FOCUS_CHANGE_MASK | GDK_KEY_PRESS_MASK | GDK_KEY_RELEASE_MASK |
        GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK |
        GDK_LEAVE_NOTIFY_MASK | GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    gtk_container_add(GTK_CONTAINER(u.window), u.area);
    gtk_widget_realize(u.area);
    u.layout = gtk_widget_create_pango_layout(u.area, "");
    pango_layout_set_single_paragraph_mode(u.layout, TRUE);
    pango_layout_get_pixel_size(u.layout, nullptr, &u.line_height);
    launcher *app = launcher_start(u.window);
    bool ready = app && launcher_screen_init(&u.screen, app, (ui_metrics){&u, width, height});
    if (ready) {
        run(&u);
    } else {
        GtkWidget *dialog = gtk_message_dialog_new(GTK_WINDOW(u.window), GTK_DIALOG_MODAL,
            GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
            "Cannot initialize the launcher. Check your settings and cache folders.");
        gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
    }
    if (app) {
        launcher_stop(app);
    }
    g_object_unref(u.layout);
    gtk_widget_destroy(u.window);
    return ready ? EXIT_SUCCESS : EXIT_FAILURE;
}
