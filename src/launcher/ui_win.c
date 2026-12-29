#include "screen.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <objbase.h>
#include <stdlib.h>
#include <wchar.h>

#ifdef _MSC_VER
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

typedef struct {
    HWND window;
    HDC canvas;
    HBITMAP bitmap;
    SIZE size;
    HFONT font;
    launcher_screen screen;
    int dpi, height, wheel_x, wheel_y;
    wchar_t high;
    bool pressed, pending_size;
} ui;

static wchar_t *display(const char *text) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0);
    wchar_t *wide = n ? calloc((size_t)n, sizeof *wide) : NULL;
    if (wide && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, n)) {
        free(wide);
        return NULL;
    }
    return wide;
}

bool ui_confirm(void *owner, const char *title, const char *message, bool danger) {
    wchar_t *heading = display(title);
    wchar_t *body = display(message);
    TASKDIALOG_BUTTON accept = {IDYES, danger ? L"Move to trash" : L"Trust and open"};
    TASKDIALOGCONFIG dialog = {
        .cbSize = sizeof dialog, .hwndParent = owner,
        .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW,
        .pszWindowTitle = L"Olivia Launcher", .pszMainIcon = TD_WARNING_ICON,
        .pszMainInstruction = heading, .pszContent = body,
        .dwCommonButtons = TDCBF_CANCEL_BUTTON, .nDefaultButton = IDCANCEL,
        .cButtons = 1, .pButtons = &accept,
    };
    int pressed = IDCANCEL;
    bool result = heading && body && SUCCEEDED(TaskDialogIndirect(&dialog, &pressed, NULL, NULL))
                  && pressed == IDYES;
    free(heading);
    free(body);
    return result;
}

static bool set_font(ui *u) {
    NONCLIENTMETRICSW metrics = {.cbSize = sizeof metrics};
    if (!SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof metrics, &metrics, 0, u->dpi)) {
        return false;
    }
    HFONT font = CreateFontIndirectW(&metrics.lfMessageFont);
    HGDIOBJ previous = font ? SelectObject(u->canvas, font) : NULL;
    TEXTMETRICW line;
    if (!previous || !GetTextMetricsW(u->canvas, &line)) {
        if (previous) {
            SelectObject(u->canvas, previous);
        }
        DeleteObject(font);
        return false;
    }
    DeleteObject(u->font);
    u->font = font;
    u->height = MulDiv(line.tmHeight, 96, u->dpi);
    return true;
}

static int pixels(const ui *u, int logical) {
    return MulDiv(logical, u->dpi, 96);
}

// Invert the rounded left edge of each logical pixel, including at 125% DPI.
static int coordinate(const ui *u, int pixel) {
    return pixel < 0 ? -1 : (pixel * 96 + 47) / u->dpi;
}

static RECT bounds(const ui *u, ui_rect r) {
    return (RECT){pixels(u, r.x), pixels(u, r.y),
                  pixels(u, r.x + r.width), pixels(u, r.y + r.height)};
}

static COLORREF rgb(uint32_t color) {
    return RGB(color >> 16, color >> 8, color);
}

static void fill(void *context, ui_rect area, uint32_t color) {
    ui *u = context;
    RECT rect = bounds(u, area);
    SetDCBrushColor(u->canvas, rgb(color));
    FillRect(u->canvas, &rect, GetStockObject(DC_BRUSH));
}

// ExtTextOutW accepts at most 8192 units. Measure and draw long diagnostics
// in identical chunks, always ending at a UTF-8 scalar boundary.
static int run(HDC dc, const char *text, size_t length, int x, int y, const RECT *clip) {
    int width = 0;
    while (length) {
        wchar_t wide[4096];
        size_t n = min(length, ARRAYSIZE(wide));
        while (n && n < length && (text[n] & 0xc0) == 0x80) {
            --n;
        }
        int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, (int)n,
                                        wide, ARRAYSIZE(wide));
        SIZE size;
        if (!count || !GetTextExtentPoint32W(dc, wide, count, &size)) {
            break;
        }
        if (clip && x + width < clip->right && x + width + size.cx > clip->left) {
            ExtTextOutW(dc, x + width, y, ETO_CLIPPED, clip, wide, (UINT)count, NULL);
        }
        width += size.cx;
        text += n;
        length -= n;
    }
    return width;
}

static int measure(void *context, const char *text, size_t length) {
    ui *u = context;
    return MulDiv(run(u->canvas, text, length, 0, 0, NULL), 96, u->dpi);
}

static int line_height(void *context) {
    return ((ui *)context)->height;
}

static void draw_text(void *context, const char *text, size_t length, int x, int y,
                      uint32_t color, ui_rect area) {
    ui *u = context;
    RECT clip = bounds(u, area);
    SetTextColor(u->canvas, rgb(color));
    run(u->canvas, text, length, pixels(u, x), pixels(u, y), &clip);
}

static void paint(ui *u, HDC dc) {
    RECT client;
    if (u->screen.dispatching || !GetClientRect(u->window, &client) || IsRectEmpty(&client)) {
        return;
    }
    if (client.right != u->size.cx || client.bottom != u->size.cy) {
        HBITMAP bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
        if (!bitmap || !SelectObject(u->canvas, bitmap)) {
            DeleteObject(bitmap);
            return;
        }
        DeleteObject(u->bitmap);
        u->bitmap = bitmap;
        u->size = (SIZE){client.right, client.bottom};
    }
    launcher_screen_paint(&u->screen, (ui_painter){u, fill, draw_text});
    BitBlt(dc, 0, 0, client.right, client.bottom, u->canvas, 0, 0, SRCCOPY);
}

static void resize(ui *u);

static void send_event(ui *u, launcher_event e) {
    launcher_result result = launcher_screen_event(&u->screen, e);
    if (result.quit) {
        PostQuitMessage(0);
    } else if (result.hide) {
        ShowWindow(u->window, SW_HIDE);
    } else if (u->pending_size && !u->screen.dispatching) {
        resize(u);
    } else if (result.redraw) {
        InvalidateRect(u->window, NULL, FALSE);
    }
}

static void resize(ui *u) {
    // Native dialogs run a nested message loop. Replay the final size on return.
    u->pending_size = u->screen.dispatching;
    if (u->pending_size) {
        return;
    }
    RECT client = {0};
    if (!IsIconic(u->window)) {
        GetClientRect(u->window, &client);
    }
    send_event(u, (launcher_event){.kind = SCREEN_RESIZE,
               .width = coordinate(u, client.right - 1) + 1,
               .height = coordinate(u, client.bottom - 1) + 1});
}

static void commit(ui *u, const wchar_t *text, int length) {
    char utf8[PATH_BYTES];
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, length,
                                utf8, sizeof utf8, NULL, NULL);
    if (n) {
        send_event(u, (launcher_event){.kind = SCREEN_TEXT, .text = utf8, .length = (size_t)n});
    }
}

static void paste(ui *u) {
    u->high = 0;
    if (!launcher_screen_accepts_text(&u->screen) || !OpenClipboard(u->window)) {
        return;
    }
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *text = data ? GlobalLock(data) : NULL;
    if (text) {
        const size_t count = GlobalSize(data) / sizeof *text;
        const wchar_t *end = wmemchr(text, 0, min(count, PATH_BYTES));
        if (end) {
            commit(u, text, (int)(end - text));
        }
        GlobalUnlock(data);
    }
    CloseClipboard();
}

static ui_key key(WPARAM code) {
    switch (code) {
    case VK_TAB: return UI_KEY_TAB;
    case VK_RETURN: return UI_KEY_ENTER;
    case VK_SPACE: return UI_KEY_SPACE;
    case VK_LEFT: return UI_KEY_LEFT;
    case VK_RIGHT: return UI_KEY_RIGHT;
    case VK_UP: return UI_KEY_UP;
    case VK_DOWN: return UI_KEY_DOWN;
    case VK_HOME: return UI_KEY_HOME;
    case VK_END: return UI_KEY_END;
    case VK_PRIOR: return UI_KEY_PAGE_UP;
    case VK_NEXT: return UI_KEY_PAGE_DOWN;
    case VK_BACK: return UI_KEY_BACKSPACE;
    case VK_DELETE: return UI_KEY_DELETE;
    case 'A': return UI_KEY_A;
    default: return UI_KEY_NONE;
    }
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w, LPARAM l) {
    ui *u = (ui *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (!u) {
        return DefWindowProcW(window, message, w, l);
    }
    switch (message) {
    case WM_GETMINMAXINFO: {
        RECT r = {0, 0, pixels(u, SCREEN_MIN_WIDTH), pixels(u, SCREEN_MIN_HEIGHT)};
        AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, u->dpi);
        ((MINMAXINFO *)l)->ptMinTrackSize = (POINT){r.right - r.left, r.bottom - r.top};
        return 0;
    }
    case WM_DPICHANGED: {
        u->dpi = HIWORD(w);
        set_font(u);
        const RECT *r = (const RECT *)l;
        SetWindowPos(window, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        resize(u);
        return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_FONTCHANGE:
        if (set_font(u)) {
            resize(u);
        }
        return 0;
    case WM_SIZE:
        resize(u);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        paint(u, BeginPaint(window, &ps));
        EndPaint(window, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        paint(u, (HDC)w);
        return 0;
    case WM_SETFOCUS:
        send_event(u, (launcher_event){.kind = SCREEN_FOCUS});
        return 0;
    case WM_KILLFOCUS:
        u->high = 0;
        send_event(u, (launcher_event){.kind = SCREEN_BLUR});
        if (GetCapture() == window) {
            ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (u->pressed) {
            u->pressed = false;
            send_event(u, (launcher_event){.kind = SCREEN_UP, .x = -1, .y = -1});
        }
        return 0;
    case WM_MOUSELEAVE:
        if (!u->pressed) {
            send_event(u, (launcher_event){.kind = SCREEN_MOVE, .x = -1, .y = -1});
        }
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL: {
        POINT pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        launcher_event e = {.kind = SCREEN_MOVE, .shift = (w & MK_SHIFT) != 0,
                            .ctrl = (w & MK_CONTROL) != 0};
        if (message == WM_LBUTTONDOWN) {
            SetFocus(window);
            SetCapture(window);
            u->pressed = true;
            e.kind = SCREEN_DOWN;
        } else if (message == WM_LBUTTONUP) {
            u->pressed = false;
            if (GetCapture() == window) {
                ReleaseCapture();
            }
            e.kind = SCREEN_UP;
        } else if (message == WM_MOUSEMOVE) {
            TRACKMOUSEEVENT tracking = {sizeof tracking, TME_LEAVE, window, 0};
            TrackMouseEvent(&tracking);
        } else {
            ScreenToClient(window, &pt);
            e.kind = SCREEN_WHEEL;
            int delta = SCREEN_WHEEL_LINES * GET_WHEEL_DELTA_WPARAM(w);
            if (message == WM_MOUSEWHEEL) {
                u->wheel_y -= delta;
            } else {
                u->wheel_x += delta;
            }
            e.dx = u->wheel_x / WHEEL_DELTA;
            e.dy = u->wheel_y / WHEEL_DELTA;
            u->wheel_x %= WHEEL_DELTA;
            u->wheel_y %= WHEEL_DELTA;
        }
        e.x = coordinate(u, pt.x);
        e.y = coordinate(u, pt.y);
        send_event(u, e);
        return 0;
    }
    case WM_KEYDOWN: {
        const bool shift = GetKeyState(VK_SHIFT) < 0;
        const bool ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;
        const ui_key code = key(w);
        if ((ctrl && w == 'V') || (shift && w == VK_INSERT)) {
            paste(u);
        } else if (code != UI_KEY_NONE) {
            send_event(u, (launcher_event){.kind = SCREEN_KEY, .key = code, .ctrl = ctrl,
                       .shift = shift, .repeat = (l & (1L << 30)) != 0});
        } else {
            break;
        }
        return 0;
    }
    case WM_PASTE:
        paste(u);
        return 0;
    case WM_CHAR: {
        // DefWindowProcW also delivers IME results here, one UTF-16 unit at a time.
        const wchar_t units[] = {u->high, (wchar_t)w};
        u->high = 0;
        if (IS_HIGH_SURROGATE(w)) {
            u->high = (wchar_t)w;
        } else if (IS_LOW_SURROGATE(w) && units[0]) {
            commit(u, units, 2);
        } else if (w >= 32 && w != 127 && !IS_LOW_SURROGATE(w)) {
            commit(u, units + 1, 1);
        }
        return 0;
    }
    case WM_TIMER:
        if (w == 1) {
            send_event(u, (launcher_event){.kind = SCREEN_TIMER});
        }
        return 0;
    case WM_CLOSE:
        send_event(u, (launcher_event){.kind = SCREEN_CLOSE});
        return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show) {
    (void)previous;
    (void)args;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {
        return EXIT_FAILURE;
    }
    WNDCLASSW cls = {
        .lpfnWndProc = window_proc, .hInstance = instance,
        .hCursor = LoadCursorW(NULL, IDC_ARROW), .lpszClassName = L"OliviaLauncher",
    };
    static ui u;
    u.dpi = (int)GetDpiForSystem();
    RECT r = {0, 0, pixels(&u, SCREEN_WIDTH), pixels(&u, SCREEN_HEIGHT)};
    if (RegisterClassW(&cls) && AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, u.dpi)) {
        u.window = CreateWindowExW(0, cls.lpszClassName, L"Olivia Launcher", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
            NULL, NULL, instance, NULL);
    }
    int result = EXIT_FAILURE;
    launcher *app = u.window ? launcher_start(u.window) : NULL;
    u.dpi = (int)GetDpiForWindow(u.window);
    u.canvas = CreateCompatibleDC(NULL);
    if (app && u.canvas && set_font(&u) &&
        launcher_screen_init(&u.screen, app, (ui_metrics){&u, measure, line_height}) &&
        SetTimer(u.window, 1, SCREEN_TIMER_MS, NULL)) {
        SetBkMode(u.canvas, TRANSPARENT);
        SetWindowLongPtrW(u.window, GWLP_USERDATA, (LONG_PTR)&u);
        resize(&u);
        ShowWindow(u.window, show);
        MSG msg;
        while (GetMessageW(&msg, NULL, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        KillTimer(u.window, 1);
        SetWindowLongPtrW(u.window, GWLP_USERDATA, 0);
        result = EXIT_SUCCESS;
    } else {
        MessageBoxW(u.window, L"Cannot initialize the launcher. Check your local settings and cache folders.",
                    L"Olivia Launcher", MB_ICONERROR);
    }
    if (app) {
        launcher_stop(app);
    }
    DestroyWindow(u.window);
    DeleteDC(u.canvas);
    DeleteObject(u.bitmap);
    DeleteObject(u.font);
    CoUninitialize();
    return result;
}
