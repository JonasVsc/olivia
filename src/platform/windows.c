#include "platform.h"

#define WIN32_LEAN_AND_MEAN
#define VK_USE_PLATFORM_WIN32_KHR
#include <windows.h>
#include <vulkan/vulkan.h>

#include "surface.h"
#include <string.h>

static HINSTANCE application;
static HWND window;
static uint32_t width, height;
static bool keys[256];
static unsigned pressed;
static bool closing;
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
    SetWindowTextA(window, title);
}

static unsigned held_input(void);

static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_CLOSE:
        // Keep the native window alive until Vulkan releases its surface.
        closing = true;
        return 0;
    case WM_SIZE:
        width = wparam == SIZE_MINIMIZED ? 0 : LOWORD(lparam);
        height = wparam == SIZE_MINIMIZED ? 0 : HIWORD(lparam);
        return 0;
    case WM_LBUTTONDOWN:
        SetCapture(hwnd);
        pointer.pressed = pointer.held = true;
        pointer.press_x = pointer.x = (short)LOWORD(lparam);
        pointer.press_y = pointer.y = (short)HIWORD(lparam);
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
        viewport_motion(&pointer, (short)LOWORD(lparam), (short)HIWORD(lparam));
        if (message == WM_LBUTTONUP) {
            pointer.released = true;
            pointer.held = false;
            ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (pointer.held) {
            pointer = (viewport_input){.cancel = true};
        }
        return 0;
    case WM_KILLFOCUS:
        pointer = (viewport_input){.cancel = true};
        if (GetCapture() == hwnd) {
            ReleaseCapture();
        }
        memset(keys, 0, sizeof keys);
        pressed = 0;
        return 0;
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (message == WM_KEYDOWN && wparam == VK_ESCAPE) {
            closing = true;
        }
        if (wparam < 256) {
            if (message == WM_KEYDOWN) {
                const unsigned before = held_input();
                if (!keys[wparam] && !(lparam & (1L << 30))) {
                    pointer.toggle |= wparam == VK_F5;
                    pointer.panel |= wparam == VK_F2;
                    pointer.browser |= wparam == VK_F3;
                    pointer.tab |= wparam == VK_TAB;
                    pointer.enter |= wparam == VK_RETURN;
                }
                keys[wparam] = true;
                pressed |= held_input() & ~before;
            } else {
                keys[wparam] = false;
            }
        }
        break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

bool platform_init(void) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    application = GetModuleHandleW(NULL);
    const WNDCLASSW cls = {
        .lpfnWndProc = window_proc,
        .hInstance = application,
        .hCursor = LoadCursor(NULL, IDC_ARROW),
        .lpszClassName = L"Olivia",
    };
    RECT rect = {0, 0, 960, 540};
    if (!AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE) || !RegisterClassW(&cls)) {
        return false;
    }

    const int w = rect.right - rect.left;
    const int h = rect.bottom - rect.top;
    closing = false;
    window = CreateWindowExW(0, cls.lpszClassName, L"Olivia", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2,
        w, h, NULL, NULL, application, NULL);
    if (!window) {
        UnregisterClassW(cls.lpszClassName, application);
        return false;
    }
    // A hidden benchmark window may not receive an initial WM_SIZE.
    RECT size;
    if (GetClientRect(window, &size)) {
        width = size.right;
        height = size.bottom;
    }
    return true;
}

void platform_shutdown(void) {
    DestroyWindow(window);
    UnregisterClassW(L"Olivia", application);
}

bool platform_poll(void) {
    for (;;) {
        MSG message;
        while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) {
                return false;
            }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (closing || (width && height)) {
            return !closing;
        }
        if (!WaitMessage()) {
            return false;
        }
    }
}

double platform_time_s(void) {
    static double seconds_per_tick;
    if (!seconds_per_tick) {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        seconds_per_tick = 1.0 / (double)frequency.QuadPart;
    }
    LARGE_INTEGER ticks;
    QueryPerformanceCounter(&ticks);
    return (double)ticks.QuadPart * seconds_per_tick;
}

uint32_t platform_width(void) {
    return width;
}

uint32_t platform_height(void) {
    return height;
}

static unsigned held_input(void) {
    return (keys[VK_LEFT]  || keys['A'] ? INPUT_LEFT  : 0u) |
           (keys[VK_RIGHT] || keys['D'] ? INPUT_RIGHT : 0u) |
           (keys[VK_UP]    || keys['W'] ? INPUT_UP    : 0u) |
           (keys[VK_DOWN]  || keys['S'] ? INPUT_DOWN  : 0u);
}

input_sample platform_input(void) {
    const input_sample input = {held_input(), pressed};
    pressed = 0;
    return input;
}

const char *platform_surface_extension(void) {
    return VK_KHR_WIN32_SURFACE_EXTENSION_NAME;
}

VkResult platform_create_surface(VkInstance instance, VkSurfaceKHR *surface) {
    const VkWin32SurfaceCreateInfoKHR info = {
        .sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
        .hinstance = application,
        .hwnd = window,
    };
    return vkCreateWin32SurfaceKHR(instance, &info, NULL, surface);
}
