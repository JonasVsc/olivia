#include "launcher.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <stdlib.h>

#ifdef _MSC_VER
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

enum {
    FOLDER_LABEL = 10, FOLDER, PROJECTS, LIST, SELECTION, SELECTED_PATH,
    NEW_PROJECT, NAME_FIELD, DESTINATION, PREVIEW, STATUS, LOG, BUTTON
};

typedef struct {
    HWND window;
    HFONT font;
    launcher *app;
    int dpi;
    bool modal, closing;
} ui;

// Display strings only. In particular, never round-trip a filename through
// a control. Compiler diagnostics can contain bytes outside UTF-8.
static wchar_t *display(const char *text, bool lines) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *wide = n ? calloc((size_t)n, 2 * sizeof *wide) : NULL;
    if (!wide || !MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, n)) {
        free(wide);
        return NULL;
    }
    if (lines) {
        size_t end = (size_t)n;
        for (int i = 0; i < n; ++i) {
            end += wide[i] == L'\n' && (!i || wide[i - 1] != L'\r');
        }
        for (int i = n - 1; i >= 0; --i) {
            wide[--end] = wide[i];
            if (wide[i] == L'\n' && (!i || wide[i - 1] != L'\r')) {
                wide[--end] = L'\r';
            }
        }
    }
    return wide;
}

bool ui_confirm(void *owner, const char *title, const char *message, bool danger) {
    wchar_t *heading = display(title, false);
    wchar_t *body = display(message, false);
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

static HWND item(ui *u, int id) {
    return GetDlgItem(u->window, id);
}

static void set_text(ui *u, int id, const char *text) {
    wchar_t *wide = display(text, id == LOG || id == STATUS);
    SetWindowTextW(item(u, id), wide ? wide : L"");
    free(wide);
}

static int pixels(ui *u, int logical) {
    return MulDiv(logical, u->dpi, 96);
}

static void place(ui *u, int id, int x, int y, int w, int h) {
    MoveWindow(item(u, id), pixels(u, x), pixels(u, y), pixels(u, w), pixels(u, h), TRUE);
}

static void layout(ui *u) {
    RECT area;
    GetClientRect(u->window, &area);
    int right = MulDiv(area.right, 96, u->dpi) - 16;
    int bottom = MulDiv(area.bottom, 96, u->dpi) - 16;
    int below = bottom - 184 - bottom / 5;

    place(u, FOLDER_LABEL, 16, 22, 100, 24);
    place(u, FOLDER, 122, 18, right - 330, 25);
    place(u, BUTTON + CHOOSE, right - 200, 15, 200, 30);
    place(u, PROJECTS, 16, 65, 120, 24);
    place(u, BUTTON + EXISTING, right - 142, 56, 142, 30);
    place(u, LIST, 16, 94, right - 16, below - 104);
    place(u, SELECTION, 16, below + 5, 100, 24);
    place(u, SELECTED_PATH, 122, below + 2, right - 376, 25);
    place(u, BUTTON + TRASH, right - 246, below, 142, 30);
    place(u, BUTTON + OPEN, right - 96, below, 96, 30);
    place(u, NEW_PROJECT, 16, below + 56, 100, 24);
    place(u, NAME_FIELD, 122, below + 52, right - 226, 25);
    place(u, BUTTON + CREATE, right - 96, below + 50, 96, 30);
    place(u, DESTINATION, 16, below + 91, 100, 24);
    place(u, PREVIEW, 122, below + 87, right - 122, 25);
    place(u, STATUS, 16, below + 130, right - 120, 44);
    place(u, BUTTON + RETRY, right - 96, below + 130, 96, 30);
    place(u, LOG, 16, below + 180, right - 16, bottom - below - 180);
}

static bool controls(ui *u) {
    static const struct {
        int id;
        const wchar_t *kind, *text;
        DWORD style;
    } fields[] = {
        {FOLDER_LABEL, L"STATIC", L"Projects folder", 0},
        {FOLDER, L"EDIT", L"", ES_AUTOHSCROLL | ES_READONLY | WS_TABSTOP},
        {BUTTON + CHOOSE, L"BUTTON", L"Choose projects &folder…", WS_TABSTOP},
        {PROJECTS, L"STATIC", L"&Projects", 0},
        {LIST, L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | WS_HSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT},
        {BUTTON + EXISTING, L"BUTTON", L"Open &existing…", WS_TABSTOP},
        {SELECTION, L"STATIC", L"Selection", 0},
        {SELECTED_PATH, L"EDIT", L"", ES_AUTOHSCROLL | ES_READONLY | WS_TABSTOP},
        {BUTTON + OPEN, L"BUTTON", L"&Open", WS_TABSTOP},
        {BUTTON + TRASH, L"BUTTON", L"&Delete project…", WS_TABSTOP},
        {NEW_PROJECT, L"STATIC", L"&New project", 0},
        {NAME_FIELD, L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP},
        {BUTTON + CREATE, L"BUTTON", L"&Create", WS_TABSTOP},
        {DESTINATION, L"STATIC", L"Destination", 0},
        {PREVIEW, L"EDIT", L"", ES_AUTOHSCROLL | ES_READONLY | WS_TABSTOP},
        {STATUS, L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_TABSTOP | WS_VSCROLL},
        {BUTTON + RETRY, L"BUTTON", L"&Retry", WS_TABSTOP},
        {LOG, L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_TABSTOP | WS_VSCROLL | WS_HSCROLL},
    };
    NONCLIENTMETRICSW metrics = {.cbSize = sizeof metrics};
    if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof metrics, &metrics, 0) ||
        !(u->font = CreateFontIndirectW(&metrics.lfMessageFont))) {
        return false;
    }
    for (size_t i = 0; i < ARRAYSIZE(fields); ++i) {
        int id = fields[i].id;
        bool edge = id == NAME_FIELD || id == LOG || id == LIST;
        HWND child = CreateWindowExW(edge ? WS_EX_CLIENTEDGE : 0, fields[i].kind, fields[i].text,
            WS_CHILD | WS_VISIBLE | fields[i].style, 0, 0, 0, 0, u->window,
            (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
        if (!child) {
            return false;
        }
        SendMessageW(child, WM_SETFONT, (WPARAM)u->font, FALSE);
    }
    SendMessageW(item(u, NAME_FIELD), EM_SETLIMITTEXT, PATH_BYTES - 1, 0);
    layout(u);
    return true;
}

static void projects(ui *u, const launcher_view *v) {
    HWND list = item(u, LIST);
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    HDC dc = GetDC(list);
    HGDIOBJ old = SelectObject(dc, u->font);
    LONG width = 0;
    for (size_t i = 0; i < v->count; ++i) {
        wchar_t *name = display(launcher_name(u->app, i), false);
        if (!name || SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)name) < 0) {
            // Never present a later row under the index of a missing one.
            free(name);
            break;
        }
        SIZE size = {0};
        GetTextExtentPoint32W(dc, name, lstrlenW(name), &size);
        width = max(width, size.cx);
        free(name);
    }
    SelectObject(dc, old);
    ReleaseDC(list, dc);
    SendMessageW(list, LB_SETHORIZONTALEXTENT, (WPARAM)width + 8, 0);
    SendMessageW(list, LB_SETCURSEL, v->selected, 0);
}

static bool read_name(ui *u, char *name) {
    wchar_t wide[PATH_BYTES];
    return GetWindowTextW(item(u, NAME_FIELD), wide, PATH_BYTES) > 0 &&
           WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1,
                               name, PATH_BYTES, NULL, NULL) > 0;
}

static void destination(ui *u) {
    char name[PATH_BYTES], path[PATH_BYTES];
    bool entered = GetWindowTextLengthW(item(u, NAME_FIELD)) > 0;
    bool valid = read_name(u, name) && launcher_destination(u->app, name, path);
    set_text(u, PREVIEW, valid ? path : entered ? "Enter a valid project folder name." : "");
    EnableWindow(item(u, BUTTON + CREATE), valid && !launcher_read(u->app)->busy);
}

static void update(ui *u, bool reload) {
    const launcher_view *v = launcher_read(u->app);
    if (reload) {
        set_text(u, FOLDER, v->root);
        projects(u, v);
    }
    set_text(u, SELECTED_PATH, v->path);
    set_text(u, STATUS, v->status);
    set_text(u, LOG, v->log);
    SendMessageW(item(u, LOG), EM_SETSEL, (WPARAM)-1, -1);
    SendMessageW(item(u, LOG), EM_LINESCROLL, 0, SendMessageW(item(u, LOG), EM_GETLINECOUNT, 0, 0));
    EnableWindow(item(u, LIST), !v->busy);
    EnableWindow(item(u, BUTTON + CHOOSE), !v->busy);
    EnableWindow(item(u, BUTTON + EXISTING), !v->busy);
    EnableWindow(item(u, BUTTON + OPEN), !v->busy && v->selected != SIZE_MAX);
    EnableWindow(item(u, BUTTON + TRASH), !v->busy && v->can_delete);
    EnableWindow(item(u, BUTTON + RETRY), !v->busy && v->retry);
    EnableWindow(item(u, NAME_FIELD), !v->busy && v->root[0]);
    destination(u);
}

static void perform(ui *u, action command) {
    char name[PATH_BYTES];
    if (u->modal || launcher_read(u->app)->busy || (command == CREATE && !read_name(u, name))) {
        return;
    }
    // Native dialogs pump messages too. Freeze selection through confirmation.
    u->modal = true;
    launcher_action(u->app, command, command == CREATE ? name : NULL);
    if (command == CHOOSE || command == CREATE) {
        SetWindowTextW(item(u, NAME_FIELD), L"");
    }
    update(u, true);
    u->modal = false;
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM w, LPARAM l) {
    ui *u = (ui *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (!u || !u->app) {
        return DefWindowProcW(window, message, w, l);
    }
    switch (message) {
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize = (POINT){pixels(u, 650), pixels(u, 530)};
        return 0;
    case WM_SIZE:
        if (w != SIZE_MINIMIZED) {
            layout(u);
        }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(w) != WA_INACTIVE && !u->closing) {
            perform(u, REFRESH);
        }
        break;
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (u->modal || launcher_read(u->app)->busy) {
            return 0;
        }
        if (id == NAME_FIELD && HIWORD(w) == EN_CHANGE) {
            destination(u);
        } else if (id == LIST && HIWORD(w) == LBN_SELCHANGE) {
            launcher_select(u->app, (size_t)SendMessageW(item(u, LIST), LB_GETCURSEL, 0, 0));
            update(u, false);
        } else if (id >= BUTTON && id < BUTTON + REFRESH && HIWORD(w) == BN_CLICKED) {
            perform(u, (action)(id - BUTTON));
        }
        return 0;
    }
    case WM_TIMER:
        if (!u->modal && launcher_read(u->app)->busy && launcher_tick(u->app)) {
            bool done = !launcher_read(u->app)->busy;
            if (done && u->closing) {
                DestroyWindow(window);
            } else {
                update(u, done);
            }
        }
        return 0;
    case WM_CLOSE:
        if (!u->modal) {
            if (launcher_read(u->app)->busy) {
                u->closing = true;
                ShowWindow(window, SW_HIDE);
            } else {
                DestroyWindow(window);
            }
        }
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, w, l);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show) {
    (void)previous;
    (void)args;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {
        return EXIT_FAILURE;
    }
    WNDCLASSW cls = {
        .lpfnWndProc = window_proc, .hInstance = instance,
        .hCursor = LoadCursorW(NULL, IDC_ARROW), .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1),
        .lpszClassName = L"OliviaLauncher",
    };
    ui u = {.dpi = (int)GetDpiForSystem()};
    if (RegisterClassW(&cls)) {
        u.window = CreateWindowExW(0, cls.lpszClassName, L"Olivia Launcher",
            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
            pixels(&u, 840), pixels(&u, 640), NULL, NULL, instance, NULL);
    }
    int result = EXIT_FAILURE;
    if (u.window && controls(&u) && SetTimer(u.window, 1, 75, NULL) &&
        (u.app = launcher_start(u.window))) {
        SetWindowLongPtrW(u.window, GWLP_USERDATA, (LONG_PTR)&u);
        update(&u, true);
        ShowWindow(u.window, show);
        SetFocus(item(&u, launcher_read(u.app)->root[0] ? LIST : BUTTON + CHOOSE));
        MSG msg;
        while (GetMessageW(&msg, NULL, 0, 0) > 0) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN &&
                (msg.hwnd == item(&u, LIST) || msg.hwnd == item(&u, NAME_FIELD))) {
                int id = msg.hwnd == item(&u, LIST) ? BUTTON + OPEN : BUTTON + CREATE;
                if (IsWindowEnabled(item(&u, id))) {
                    SendMessageW(item(&u, id), BM_CLICK, 0, 0);
                }
            } else if (!IsDialogMessageW(u.window, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        launcher_stop(u.app);
        result = EXIT_SUCCESS;
    } else {
        MessageBoxW(u.window, L"Cannot initialize the launcher. Check your local settings and cache folders.",
                    L"Olivia Launcher", MB_ICONERROR);
        DestroyWindow(u.window);
    }
    DeleteObject(u.font);
    CoUninitialize();
    return result;
}
