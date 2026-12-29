#define _POSIX_C_SOURCE 200809L
#include "platform.h"

#define VK_USE_PLATFORM_XLIB_KHR
#include <X11/Xlib.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <vulkan/vulkan.h>

#include "surface.h"
#include <string.h>
#include <time.h>

static Display *display;
static Window window;
static Atom protocols[2];
static uint32_t width, height;
static bool mapped, detectable_repeat;
static bool keys[256];
static unsigned pressed;
static KeyCode left, right, up, down, a, d, w, s, escape, f2, f3, f5, tab, enter;
static viewport_input pointer;

viewport_input platform_viewport(void) {
    const viewport_input sample = pointer;
    pointer.pressed = false;
    pointer.released = false;
    pointer.toggle = false;
    pointer.panel = false;
    pointer.browser = false;
    pointer.moved = pointer.tab = pointer.enter = pointer.cancel = false;
    return sample;
}

void platform_title(const char *title) {
    XStoreName(display, window, title);
}

static unsigned held_input(void);

static void map_keys(void) {
    memset(keys, 0, sizeof keys);
    pressed = 0;
    left = XKeysymToKeycode(display, XK_Left);
    right = XKeysymToKeycode(display, XK_Right);
    up = XKeysymToKeycode(display, XK_Up);
    down = XKeysymToKeycode(display, XK_Down);
    a = XKeysymToKeycode(display, XK_a);
    d = XKeysymToKeycode(display, XK_d);
    w = XKeysymToKeycode(display, XK_w);
    s = XKeysymToKeycode(display, XK_s);
    f5 = XKeysymToKeycode(display, XK_F5);
    tab = XKeysymToKeycode(display, XK_Tab);
    enter = XKeysymToKeycode(display, XK_Return);
    f2 = XKeysymToKeycode(display, XK_F2);
    f3 = XKeysymToKeycode(display, XK_F3);
    escape = XKeysymToKeycode(display, XK_Escape);
}

bool platform_init(void) {
    // The Vulkan driver can use this display from its own threads.
    if (!XInitThreads()) {
        return false;
    }
    display = XOpenDisplay(nullptr);
    if (!display) {
        return false;
    }

    Screen *screen = DefaultScreenOfDisplay(display);
    width = 960;
    height = 540;
    mapped = false;
    window = XCreateSimpleWindow(display, RootWindowOfScreen(screen),
        (WidthOfScreen(screen) - (int)width) / 2, (HeightOfScreen(screen) - (int)height) / 2,
        width, height, 0, 0, BlackPixelOfScreen(screen));
    char *names[] = {"WM_PROTOCOLS", "WM_DELETE_WINDOW"};
    if (!window || !XInternAtoms(display, names, 2, False, protocols) ||
        !XSetWMProtocols(display, window, &protocols[1], 1)) {
        platform_shutdown();
        return false;
    }
    XStoreName(display, window, "Olivia");
    XSelectInput(display, window,
        KeyPressMask | KeyReleaseMask | FocusChangeMask | StructureNotifyMask |
        ButtonPressMask | ButtonReleaseMask | PointerMotionMask);
    // Prevent auto-repeat from synthesizing releases between input polls.
    Bool supported = False;
    detectable_repeat = XkbSetDetectableAutoRepeat(display, True, &supported) && supported;
    map_keys();
    XMapWindow(display, window);
    XFlush(display);
    return true;
}

void platform_shutdown(void) {
    // Closing the connection also destroys its window.
    XCloseDisplay(display);
}

bool platform_poll(void) {
    // XNextEvent blocks while the window is unmapped, including on minimize.
    while (!mapped || XPending(display)) {
        XEvent event;
        XNextEvent(display, &event);
        switch (event.type) {
        case MapNotify:
            mapped = true;
            break;
        case UnmapNotify:
            mapped = false;
            memset(keys, 0, sizeof keys);
            pressed = 0;
            pointer = (viewport_input){.cancel = true};
            break;
        case ConfigureNotify:
            width = (uint32_t)event.xconfigure.width;
            height = (uint32_t)event.xconfigure.height;
            break;
        case FocusOut:
            memset(keys, 0, sizeof keys);
            pressed = 0;
            pointer = (viewport_input){.cancel = true};
            break;
        case MappingNotify:
            XRefreshKeyboardMapping(&event.xmapping);
            map_keys();
            break;
        case ButtonPress:
        case ButtonRelease:
            if (event.xbutton.button == Button1) {
                pointer.x = event.xbutton.x;
                pointer.y = event.xbutton.y;
                pointer.held = event.type == ButtonPress;
                pointer.released = !pointer.held;
                if (pointer.held) {
                    pointer.pressed = true;
                    pointer.press_x = pointer.x;
                    pointer.press_y = pointer.y;
                }
            }
            break;
        case MotionNotify:
            viewport_motion(&pointer, event.xmotion.x, event.xmotion.y);
            break;
        case KeyPress:
        case KeyRelease:
            if (!detectable_repeat && event.type == KeyRelease && XPending(display)) {
                XEvent next;
                XPeekEvent(display, &next);
                if (next.type == KeyPress && next.xkey.keycode == event.xkey.keycode &&
                    next.xkey.time == event.xkey.time) {
                    break;
                }
            }
            if (event.type == KeyPress && event.xkey.keycode == escape) {
                return false;
            }
            if (event.xkey.keycode < 256) {
                if (event.type == KeyPress) {
                    const unsigned before = held_input();
                    if (!keys[event.xkey.keycode]) {
                        pointer.toggle |= event.xkey.keycode == f5;
                        pointer.panel |= event.xkey.keycode == f2;
                        pointer.browser |= event.xkey.keycode == f3;
                        pointer.tab |= event.xkey.keycode == tab;
                        pointer.enter |= event.xkey.keycode == enter;
                    }
                    keys[event.xkey.keycode] = true;
                    pressed |= held_input() & ~before;
                } else {
                    keys[event.xkey.keycode] = false;
                }
            }
            break;
        case ClientMessage:
            if (event.xclient.message_type == protocols[0] && event.xclient.format == 32 &&
                (Atom)event.xclient.data.l[0] == protocols[1]) {
                return false;
            }
            break;
        case DestroyNotify:
            return false;
        }
    }
    return true;
}

double platform_time_s(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec * 1e-9;
}

uint32_t platform_width(void) {
    return width;
}

uint32_t platform_height(void) {
    return height;
}

static unsigned held_input(void) {
    return (keys[left]  || keys[a] ? INPUT_LEFT  : 0u) |
           (keys[right] || keys[d] ? INPUT_RIGHT : 0u) |
           (keys[up]    || keys[w] ? INPUT_UP    : 0u) |
           (keys[down]  || keys[s] ? INPUT_DOWN  : 0u);
}

input_sample platform_input(void) {
    const input_sample input = {held_input(), pressed};
    pressed = 0;
    return input;
}

const char *platform_surface_extension(void) {
    return VK_KHR_XLIB_SURFACE_EXTENSION_NAME;
}

VkResult platform_create_surface(VkInstance instance, VkSurfaceKHR *surface) {
    const VkXlibSurfaceCreateInfoKHR info = {
        .sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR,
        .dpy = display,
        .window = window,
    };
    return vkCreateXlibSurfaceKHR(instance, &info, nullptr, surface);
}
