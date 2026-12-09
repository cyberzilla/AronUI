#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include "core/aron_internal.h"

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <uxtheme.h>

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif
#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
#ifndef WM_DWMCOLORIZATIONCOLORCHANGED
#define WM_DWMCOLORIZATIONCOLORCHANGED 0x0320
#endif

#define ARON_WM_APP_INVALIDATE (WM_APP + 1)
#define ARON_TIMER_ID 1u

static_assert(HTCLIENT == 1, "HTCLIENT value mismatch");
static_assert(HTCAPTION == 2, "HTCAPTION value mismatch");
static_assert(HTMINBUTTON == 8, "HTMINBUTTON value mismatch");
static_assert(HTMAXBUTTON == 9, "HTMAXBUTTON value mismatch");
static_assert(HTLEFT == 10, "HTLEFT value mismatch");
static_assert(HTRIGHT == 11, "HTRIGHT value mismatch");
static_assert(HTTOP == 12, "HTTOP value mismatch");
static_assert(HTTOPLEFT == 13, "HTTOPLEFT value mismatch");
static_assert(HTTOPRIGHT == 14, "HTTOPRIGHT value mismatch");
static_assert(HTBOTTOM == 15, "HTBOTTOM value mismatch");
static_assert(HTBOTTOMLEFT == 16, "HTBOTTOMLEFT value mismatch");
static_assert(HTBOTTOMRIGHT == 17, "HTBOTTOMRIGHT value mismatch");
static_assert(HTCLOSE == 20, "HTCLOSE value mismatch");

struct AronPlatformWindow {
    HWND hwnd;
    uint32_t dpi;
    int min_width;
    int min_height;
    bool custom_titlebar;
    bool has_noredirection;
    bool dark;
    AronBackdropMode backdrop;
    AronPlatformCallbacks callbacks;
    bool has_callbacks;
    void *user_data;

    float titlebar_h_dip;
    AronRect min_btn_dip;
    AronRect max_btn_dip;
    AronRect close_btn_dip;

    HCURSOR cur_arrow;
    HCURSOR cur_hand;
    HCURSOR cur_ibeam;
    HCURSOR cur_size_we;
    HCURSOR cur_size_ns;
    AronCursor active_cursor;

    wchar_t high_surrogate;
    bool tracking_mouse_leave;
    bool tracking_nc_leave;
    bool should_quit;
};

static const wchar_t *ARON_WND_CLASS = L"AronUIWindowClass";

/* ---- UTF-8 <-> UTF-16 helpers ---- */

static wchar_t *aron__utf8_to_wide(const char *utf8) {
    if (utf8 == NULL) {
        utf8 = "";
    }
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if (len <= 0) {
        return NULL;
    }
    wchar_t *w = (wchar_t *)malloc((size_t)len * sizeof(wchar_t));
    if (w == NULL) {
        return NULL;
    }
    if (MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, len) <= 0) {
        free(w);
        return NULL;
    }
    return w;
}

static bool aron__wide_to_utf8(const wchar_t *wide, char *out, size_t cap) {
    if (out == NULL || cap == 0u) {
        return false;
    }
    out[0] = '\0';
    if (wide == NULL || wide[0] == L'\0') {
        return true;
    }
    int needed = WideCharToMultiByte(CP_UTF8, 0, wide, -1, NULL, 0, NULL, NULL);
    if (needed <= 0 || (size_t)needed > cap) {
        return false;
    }
    int written = WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)cap, NULL, NULL);
    if (written <= 0) {
        out[0] = '\0';
        return false;
    }
    return true;
}

/* ---- DPI & OS feature detection ---- */

static void aron__ensure_dpi_awareness(void) {
    static bool initialized = false;
    if (initialized) {
        return;
    }
    initialized = true;

    typedef BOOL(WINAPI * SetDpiAwarenessCtxFn)(HANDLE);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32 != NULL) {
        SetDpiAwarenessCtxFn fn =
            (SetDpiAwarenessCtxFn)(uintptr_t)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (fn != NULL) {
            /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = (HANDLE)-4 */
            if (fn((HANDLE)(intptr_t)-4)) {
                return;
            }
        }
        typedef BOOL(WINAPI * SetDpiAwareFn)(void);
        SetDpiAwareFn fallback =
            (SetDpiAwareFn)(uintptr_t)GetProcAddress(u32, "SetProcessDPIAware");
        if (fallback != NULL) {
            (void)fallback();
        }
    }
}

static uint32_t aron__query_hwnd_dpi(HWND hwnd) {
    typedef UINT(WINAPI * GetDpiForWinFn)(HWND);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32 != NULL && hwnd != NULL) {
        GetDpiForWinFn fn =
            (GetDpiForWinFn)(uintptr_t)GetProcAddress(u32, "GetDpiForWindow");
        if (fn != NULL) {
            UINT d = fn(hwnd);
            if (d >= 96u) {
                return (uint32_t)d;
            }
        }
    }
    HDC hdc = GetDC(hwnd);
    uint32_t dpi = (hdc != NULL) ? (uint32_t)GetDeviceCaps(hdc, LOGPIXELSX) : 96u;
    if (hdc != NULL) {
        ReleaseDC(hwnd, hdc);
    }
    return (dpi >= 96u) ? dpi : 96u;
}

static int aron__metrics_for_dpi(int index, uint32_t dpi) {
    typedef int(WINAPI * GetMetricsDpiFn)(int, UINT);
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32 != NULL) {
        GetMetricsDpiFn fn =
            (GetMetricsDpiFn)(uintptr_t)GetProcAddress(u32, "GetSystemMetricsForDpi");
        if (fn != NULL) {
            return fn(index, (UINT)(dpi ? dpi : 96u));
        }
    }
    return GetSystemMetrics(index);
}

static bool aron__is_win11_backdrop_supported(void) {
    typedef struct {
        ULONG dwOSVersionInfoSize;
        ULONG dwMajorVersion;
        ULONG dwMinorVersion;
        ULONG dwBuildNumber;
        ULONG dwPlatformId;
        WCHAR szCSDVersion[128];
    } AronRtlOsVer;
    typedef LONG(WINAPI * RtlGetVersionFn)(AronRtlOsVer *);

    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll == NULL) {
        return false;
    }
    RtlGetVersionFn fn = (RtlGetVersionFn)(uintptr_t)GetProcAddress(ntdll, "RtlGetVersion");
    if (fn == NULL) {
        return false;
    }
    AronRtlOsVer ver;
    memset(&ver, 0, sizeof(ver));
    ver.dwOSVersionInfoSize = sizeof(ver);
    if (fn(&ver) != 0) {
        return false;
    }
    return (ver.dwMajorVersion > 10ul) ||
           (ver.dwMajorVersion == 10ul && ver.dwBuildNumber >= 22621ul);
}

/* ---- Pure-C testable hit-test logic ---- */

int aron_win32_calc_nchittest(AronRect win_screen_rect, float cur_x, float cur_y,
                              int resize_px, bool maximized, bool custom_titlebar,
                              float titlebar_h_px, AronRect min_btn, AronRect max_btn,
                              AronRect close_btn, bool over_client_ctrl) {
    if (!aron_rect_contains(win_screen_rect, (AronVec2){cur_x, cur_y})) {
        return HTNOWHERE;
    }

    float left = win_screen_rect.x;
    float top = win_screen_rect.y;
    float right = win_screen_rect.x + win_screen_rect.w;
    float bottom = win_screen_rect.y + win_screen_rect.h;

    if (!maximized && resize_px > 0) {
        float r = (float)resize_px;
        bool on_l = cur_x < left + r;
        bool on_r = cur_x >= right - r;
        bool on_t = cur_y < top + r;
        bool on_b = cur_y >= bottom - r;

        if (on_t && on_l) return HTTOPLEFT;
        if (on_t && on_r) return HTTOPRIGHT;
        if (on_b && on_l) return HTBOTTOMLEFT;
        if (on_b && on_r) return HTBOTTOMRIGHT;
        if (on_l) return HTLEFT;
        if (on_r) return HTRIGHT;
        if (on_t) return HTTOP;
        if (on_b) return HTBOTTOM;
    }

    if (custom_titlebar) {
        AronVec2 pt = {cur_x, cur_y};
        if (close_btn.w > 0.0f && close_btn.h > 0.0f && aron_rect_contains(close_btn, pt)) {
            return HTCLOSE;
        }
        if (max_btn.w > 0.0f && max_btn.h > 0.0f && aron_rect_contains(max_btn, pt)) {
            return HTMAXBUTTON;
        }
        if (min_btn.w > 0.0f && min_btn.h > 0.0f && aron_rect_contains(min_btn, pt)) {
            return HTMINBUTTON;
        }
        if (titlebar_h_px > 0.0f && cur_y >= top && cur_y < top + titlebar_h_px) {
            return over_client_ctrl ? HTCLIENT : HTCAPTION;
        }
    }

    return HTCLIENT;
}

/* ---- System theme / DWM chrome ---- */

static bool aron__win32_query_system_dark(void) {
    DWORD val = 1u;
    DWORD sz = sizeof(val);
    HKEY key = NULL;
    LSTATUS st = RegOpenKeyExW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        0, KEY_READ, &key);
    if (st == ERROR_SUCCESS && key != NULL) {
        DWORD type = 0;
        if (RegQueryValueExW(key, L"AppsUseLightTheme", NULL, &type, (LPBYTE)&val, &sz) != ERROR_SUCCESS ||
            type != REG_DWORD) {
            val = 1u;
        }
        RegCloseKey(key);
    }
    return (val == 0u);
}

static AronColor aron__win32_query_system_accent(void) {
    DWORD argb = 0;
    BOOL opaque = FALSE;
    if (SUCCEEDED(DwmGetColorizationColor(&argb, &opaque))) {
        uint8_t r = (uint8_t)((argb >> 16) & 0xFFu);
        uint8_t g = (uint8_t)((argb >> 8) & 0xFFu);
        uint8_t b = (uint8_t)(argb & 0xFFu);
        return aron_rgb(r, g, b);
    }
    /* WinUI 3 default teal-blue accent fallback */
    return aron_rgb(0, 120, 212);
}

static bool aron__win32_set_accent_blur(HWND hwnd, bool dark, AronBackdropMode backdrop) {
    typedef enum {
        WCA_ACCENT_STATE_DISABLED = 0,
        WCA_ACCENT_ENABLE_BLURBEHIND = 3,
        WCA_ACCENT_ENABLE_ACRYLICBLURBEHIND = 4
    } WCA_ACCENT_STATE;
    typedef struct {
        WCA_ACCENT_STATE AccentState;
        DWORD AccentFlags;
        DWORD GradientColor;
        DWORD AnimationId;
    } ACCENT_POLICY;
    typedef struct {
        DWORD Attrib;
        PVOID pvData;
        SIZE_T cbData;
    } WINCOMPATTRDATA;
    typedef BOOL(WINAPI *SetWinCompAttrFn)(HWND, WINCOMPATTRDATA *);

    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (!u32 || !hwnd) return false;
    SetWinCompAttrFn fn = (SetWinCompAttrFn)(uintptr_t)GetProcAddress(u32, "SetWindowCompositionAttribute");
    if (!fn) return false;

    ACCENT_POLICY pol;
    memset(&pol, 0, sizeof(pol));
    if (backdrop == ARON_BACKDROP_SOLID) {
        pol.AccentState = WCA_ACCENT_STATE_DISABLED;
    } else if (backdrop == ARON_BACKDROP_ACRYLIC) {
        pol.AccentState = WCA_ACCENT_ENABLE_ACRYLICBLURBEHIND;
        pol.AccentFlags = 2u;
        pol.GradientColor = dark ? 0x99202226u : 0xA8F5F7FAu;
    } else {
        pol.AccentState = WCA_ACCENT_ENABLE_BLURBEHIND;
        pol.AccentFlags = 2u;
        pol.GradientColor = dark ? 0xB81E2024u : 0xB8F3F5F8u;
    }
    WINCOMPATTRDATA data = {19u /* WCA_ACCENT_POLICY */, &pol, sizeof(pol)};
    return fn(hwnd, &data) != FALSE;
}

static AronBackdropMode aron__win32_sync_dwm_chrome(AronPlatformWindow *win, bool dark,
                                                     AronBackdropMode backdrop) {
    if (win == NULL || win->hwnd == NULL) {
        return ARON_BACKDROP_SOLID;
    }
    win->dark = dark;

    BOOL dark_val = dark ? TRUE : FALSE;
    (void)DwmSetWindowAttribute(win->hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark_val, sizeof(dark_val));

    DWORD corner = 2u; /* DWMWCP_ROUND */
    (void)DwmSetWindowAttribute(win->hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));

    AronBackdropMode effective = ARON_BACKDROP_SOLID;
    if (backdrop != ARON_BACKDROP_SOLID && win->has_noredirection) {
        if (aron__is_win11_backdrop_supported()) {
            MARGINS m = {-1, -1, -1, -1};
            if (SUCCEEDED(DwmExtendFrameIntoClientArea(win->hwnd, &m))) {
                int bt = 2; /* DWMSBT_MAINWINDOW (Mica) */
                if (backdrop == ARON_BACKDROP_ACRYLIC) bt = 3;      /* DWMSBT_TRANSIENTWINDOW */
                else if (backdrop == ARON_BACKDROP_MICA_ALT) bt = 4; /* DWMSBT_TABBEDWINDOW */
                if (SUCCEEDED(DwmSetWindowAttribute(win->hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &bt, sizeof(bt)))) {
                    effective = backdrop;
                }
            }
        } else if (aron__win32_set_accent_blur(win->hwnd, dark, backdrop)) {
            MARGINS m = {-1, -1, -1, -1};
            (void)DwmExtendFrameIntoClientArea(win->hwnd, &m);
            effective = backdrop;
        }
    }

    if (effective == ARON_BACKDROP_SOLID) {
        if (aron__is_win11_backdrop_supported()) {
            int bt_none = 1; /* DWMSBT_NONE */
            (void)DwmSetWindowAttribute(win->hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &bt_none, sizeof(bt_none));
        } else {
            (void)aron__win32_set_accent_blur(win->hwnd, dark, ARON_BACKDROP_SOLID);
        }
        /* Keep extended frame margins intact on custom-titlebar DirectComposition windows to prevent margin flicker */
        if (!win->custom_titlebar) {
            MARGINS m = {0, 0, 0, 0};
            (void)DwmExtendFrameIntoClientArea(win->hwnd, &m);
        }
    }

    if (IsWindowVisible(win->hwnd)) {
        InvalidateRect(win->hwnd, NULL, FALSE);
    }
    win->backdrop = effective;
    return effective;
}

/* ---- Event translation ---- */

static void aron__emit_event(AronPlatformWindow *w, const AronPlatformEvent *ev) {
    if (w != NULL && w->has_callbacks && w->callbacks.on_event != NULL) {
        w->callbacks.on_event(w->user_data, ev);
    }
}

static uint32_t aron__current_mods(void) {
    uint32_t m = 0u;
    if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) m |= ARON_MOD_SHIFT;
    if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) m |= ARON_MOD_CTRL;
    if ((GetKeyState(VK_MENU) & 0x8000) != 0) m |= ARON_MOD_ALT;
    return m;
}

static AronKey aron__map_vk(WPARAM wp) {
    switch (wp) {
    case VK_TAB:    return ARON_KEY_TAB;
    case VK_RETURN: return ARON_KEY_ENTER;
    case VK_ESCAPE: return ARON_KEY_ESCAPE;
    case VK_BACK:   return ARON_KEY_BACKSPACE;
    case VK_DELETE: return ARON_KEY_DELETE;
    case VK_LEFT:   return ARON_KEY_LEFT;
    case VK_RIGHT:  return ARON_KEY_RIGHT;
    case VK_UP:     return ARON_KEY_UP;
    case VK_DOWN:   return ARON_KEY_DOWN;
    case VK_HOME:   return ARON_KEY_HOME;
    case VK_END:    return ARON_KEY_END;
    case VK_SPACE:  return ARON_KEY_SPACE;
    case 'A':       return ARON_KEY_A;
    case 'C':       return ARON_KEY_C;
    case 'V':       return ARON_KEY_V;
    case 'X':       return ARON_KEY_X;
    default:        return ARON_KEY_NONE;
    }
}

static float aron__px_to_dip(int px, uint32_t dpi) {
    return ((float)px * 96.0f) / (float)(dpi ? dpi : 96u);
}

static AronRect aron__dip_rect_to_screen(HWND hwnd, uint32_t dpi, AronRect dip) {
    if (dip.w <= 0.0f || dip.h <= 0.0f) {
        return (AronRect){0.0f, 0.0f, 0.0f, 0.0f};
    }
    POINT origin = {0, 0};
    ClientToScreen(hwnd, &origin);
    float scale = (float)(dpi ? dpi : 96u) / 96.0f;
    return (AronRect){
        (float)origin.x + dip.x * scale,
        (float)origin.y + dip.y * scale,
        dip.w * scale,
        dip.h * scale
    };
}

static LRESULT CALLBACK aron__win32_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return TRUE;
    }

    AronPlatformWindow *w = (AronPlatformWindow *)(uintptr_t)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (w == NULL) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    switch (msg) {
    case WM_NCCALCSIZE:
        if (w->custom_titlebar && wp == TRUE) {
            NCCALCSIZE_PARAMS *ncp = (NCCALCSIZE_PARAMS *)lp;
            if (IsZoomed(hwnd)) {
                int fx = aron__metrics_for_dpi(SM_CXSIZEFRAME, w->dpi);
                int pad = aron__metrics_for_dpi(SM_CXPADDEDBORDER, w->dpi);
                int inset = fx + pad;
                ncp->rgrc[0].left += inset;
                ncp->rgrc[0].top += inset;
                ncp->rgrc[0].right -= inset;
                ncp->rgrc[0].bottom -= inset;

                HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi;
                memset(&mi, 0, sizeof(mi));
                mi.cbSize = sizeof(mi);
                if (GetMonitorInfoW(mon, &mi)) {
                    if (ncp->rgrc[0].left < mi.rcWork.left) ncp->rgrc[0].left = mi.rcWork.left;
                    if (ncp->rgrc[0].top < mi.rcWork.top) ncp->rgrc[0].top = mi.rcWork.top;
                    if (ncp->rgrc[0].right > mi.rcWork.right) ncp->rgrc[0].right = mi.rcWork.right;
                    if (ncp->rgrc[0].bottom > mi.rcWork.bottom) ncp->rgrc[0].bottom = mi.rcWork.bottom;
                }
            }
            return 0;
        }
        break;

    case WM_NCPAINT:
        if (w->custom_titlebar) {
            return 0;
        }
        break;

    case WM_NCHITTEST:
        if (w->custom_titlebar) {
            RECT wr;
            GetWindowRect(hwnd, &wr);
            AronRect win_scr = {
                (float)wr.left, (float)wr.top,
                (float)(wr.right - wr.left), (float)(wr.bottom - wr.top)
            };
            float cx = (float)GET_X_LPARAM(lp);
            float cy = (float)GET_Y_LPARAM(lp);
            int resize_px = MulDiv(6, (int)w->dpi, 96);
            bool zoomed = IsZoomed(hwnd) != FALSE;
            float scale = (float)(w->dpi ? w->dpi : 96u) / 96.0f;
            float tb_h_px = w->titlebar_h_dip * scale;

            AronRect min_scr = aron__dip_rect_to_screen(hwnd, w->dpi, w->min_btn_dip);
            AronRect max_scr = aron__dip_rect_to_screen(hwnd, w->dpi, w->max_btn_dip);
            AronRect close_scr = aron__dip_rect_to_screen(hwnd, w->dpi, w->close_btn_dip);

            bool over_ctrl = false;
            if (w->has_callbacks && w->callbacks.query_titlebar_hit != NULL &&
                cy >= win_scr.y && cy < win_scr.y + tb_h_px) {
                POINT cl = {(LONG)cx, (LONG)cy};
                ScreenToClient(hwnd, &cl);
                AronVec2 lpos = {aron__px_to_dip(cl.x, w->dpi), aron__px_to_dip(cl.y, w->dpi)};
                w->callbacks.query_titlebar_hit(w->user_data, lpos, &over_ctrl);
            }

            return (LRESULT)aron_win32_calc_nchittest(
                win_scr, cx, cy, resize_px, zoomed, w->custom_titlebar,
                tb_h_px, min_scr, max_scr, close_scr, over_ctrl);
        }
        break;

    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lp;
        if (w->min_width > 0) {
            mmi->ptMinTrackSize.x = MulDiv(w->min_width, (int)w->dpi, 96);
        }
        if (w->min_height > 0) {
            mmi->ptMinTrackSize.y = MulDiv(w->min_height, (int)w->dpi, 96);
        }
        return 0;
    }

    case WM_SIZE: {
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_RESIZE;
        ev.width = (int)LOWORD(lp);
        ev.height = (int)HIWORD(lp);
        ev.dpi = w->dpi;
        aron__emit_event(w, &ev);
        if (wp != SIZE_MINIMIZED && ev.width > 0 && ev.height > 0) {
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }

    case WM_DPICHANGED: {
        w->dpi = (uint32_t)HIWORD(wp);
        RECT *suggested = (RECT *)lp;
        SetWindowPos(hwnd, NULL, suggested->left, suggested->top,
                     suggested->right - suggested->left,
                     suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_DPI_CHANGED;
        ev.dpi = w->dpi;
        RECT cr;
        GetClientRect(hwnd, &cr);
        ev.width = cr.right - cr.left;
        ev.height = cr.bottom - cr.top;
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        ValidateRect(hwnd, NULL);
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_PAINT;
        RECT cr;
        GetClientRect(hwnd, &cr);
        ev.width = cr.right - cr.left;
        ev.height = cr.bottom - cr.top;
        ev.dpi = w->dpi;
        aron__emit_event(w, &ev);
        return 0;
    }

    case ARON_WM_APP_INVALIDATE: {
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_INVALIDATE;
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_TIMER: {
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_TIMER;
        ev.timer_id = (uint32_t)wp;
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_MOUSEMOVE: {
        if (!w->tracking_mouse_leave) {
            TRACKMOUSEEVENT tme;
            memset(&tme, 0, sizeof(tme));
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hwnd;
            TrackMouseEvent(&tme);
            w->tracking_mouse_leave = true;
        }
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_MOUSE_MOVE;
        ev.x = aron__px_to_dip(GET_X_LPARAM(lp), w->dpi);
        ev.y = aron__px_to_dip(GET_Y_LPARAM(lp), w->dpi);
        ev.mods = aron__current_mods();
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_MOUSELEAVE: {
        w->tracking_mouse_leave = false;
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(hwnd, &pt);
        float dx = aron__px_to_dip(pt.x, w->dpi);
        float dy = aron__px_to_dip(pt.y, w->dpi);
        /* Only clear hover if cursor actually exited window or caption */
        RECT wr;
        GetWindowRect(hwnd, &wr);
        POINT spt = {pt.x, pt.y};
        ClientToScreen(hwnd, &spt);
        if (!PtInRect(&wr, spt)) {
            dx = -10000.0f;
            dy = -10000.0f;
        }
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_MOUSE_MOVE;
        ev.x = dx;
        ev.y = dy;
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_NCMOUSEMOVE:
        if (w->custom_titlebar && (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE || wp == HTCAPTION)) {
            if (!w->tracking_nc_leave) {
                TRACKMOUSEEVENT tme;
                memset(&tme, 0, sizeof(tme));
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE | TME_NONCLIENT;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                w->tracking_nc_leave = true;
            }
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            AronPlatformEvent ev;
            memset(&ev, 0, sizeof(ev));
            ev.type = ARON_PLAT_EVT_MOUSE_MOVE;
            ev.x = aron__px_to_dip(pt.x, w->dpi);
            ev.y = aron__px_to_dip(pt.y, w->dpi);
            ev.mods = aron__current_mods();
            aron__emit_event(w, &ev);
            if (wp != HTCAPTION) {
                return 0;
            }
        }
        break;

    case WM_NCMOUSELEAVE: {
        w->tracking_nc_leave = false;
        POINT spt;
        GetCursorPos(&spt);
        POINT cpt = spt;
        ScreenToClient(hwnd, &cpt);
        RECT cr;
        GetClientRect(hwnd, &cr);
        if (!PtInRect(&cr, cpt)) {
            AronPlatformEvent ev;
            memset(&ev, 0, sizeof(ev));
            ev.type = ARON_PLAT_EVT_MOUSE_MOVE;
            ev.x = -10000.0f;
            ev.y = -10000.0f;
            aron__emit_event(w, &ev);
        }
        return 0;
    }

    case WM_NCLBUTTONDOWN:
        if (w->custom_titlebar && (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE)) {
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            SetCapture(hwnd);
            AronPlatformEvent ev;
            memset(&ev, 0, sizeof(ev));
            ev.type = ARON_PLAT_EVT_MOUSE_BUTTON;
            ev.x = aron__px_to_dip(pt.x, w->dpi);
            ev.y = aron__px_to_dip(pt.y, w->dpi);
            ev.mods = aron__current_mods();
            ev.down = true;
            ev.button = 0;
            aron__emit_event(w, &ev);
            return 0;
        }
        break;

    case WM_NCLBUTTONUP:
        if (w->custom_titlebar && (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE)) {
            POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(hwnd, &pt);
            if (GetCapture() == hwnd) {
                ReleaseCapture();
            }
            AronPlatformEvent ev;
            memset(&ev, 0, sizeof(ev));
            ev.type = ARON_PLAT_EVT_MOUSE_BUTTON;
            ev.x = aron__px_to_dip(pt.x, w->dpi);
            ev.y = aron__px_to_dip(pt.y, w->dpi);
            ev.mods = aron__current_mods();
            ev.down = false;
            ev.button = 0;
            aron__emit_event(w, &ev);
            return 0;
        }
        break;

    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP: {
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_MOUSE_BUTTON;
        ev.x = aron__px_to_dip(GET_X_LPARAM(lp), w->dpi);
        ev.y = aron__px_to_dip(GET_Y_LPARAM(lp), w->dpi);
        ev.mods = aron__current_mods();
        if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK ||
            msg == WM_RBUTTONDOWN || msg == WM_MBUTTONDOWN) {
            ev.down = true;
            SetCapture(hwnd);
        } else {
            ev.down = false;
            if (GetCapture() == hwnd) {
                ReleaseCapture();
            }
        }
        if (msg == WM_LBUTTONDBLCLK) ev.double_click = true;
        if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP) ev.button = 1;
        else if (msg == WM_MBUTTONDOWN || msg == WM_MBUTTONUP) ev.button = 2;
        else ev.button = 0;
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_MOUSEWHEEL: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hwnd, &pt);
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_MOUSE_WHEEL;
        ev.x = aron__px_to_dip(pt.x, w->dpi);
        ev.y = aron__px_to_dip(pt.y, w->dpi);
        ev.delta_y = (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
        ev.mods = aron__current_mods();
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_MOUSEHWHEEL: {
        POINT pt = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hwnd, &pt);
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_MOUSE_WHEEL;
        ev.x = aron__px_to_dip(pt.x, w->dpi);
        ev.y = aron__px_to_dip(pt.y, w->dpi);
        ev.delta_x = (float)GET_WHEEL_DELTA_WPARAM(wp) / (float)WHEEL_DELTA;
        ev.mods = aron__current_mods();
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        AronKey k = aron__map_vk(wp);
        if (k != ARON_KEY_NONE) {
            AronPlatformEvent ev;
            memset(&ev, 0, sizeof(ev));
            ev.type = ARON_PLAT_EVT_KEY;
            ev.key = k;
            ev.mods = aron__current_mods();
            ev.down = (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN);
            ev.repeat = ((lp & 0x40000000L) != 0);
            aron__emit_event(w, &ev);
        }
        if (msg == WM_SYSKEYDOWN && wp == VK_F4 && (GetKeyState(VK_MENU) & 0x8000) != 0) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            return 0;
        }
        if (msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) {
            break;
        }
        return 0;
    }

    case WM_CHAR:
    case WM_IME_CHAR: {
        wchar_t ch = (wchar_t)wp;
        if (ch >= 0xD800u && ch <= 0xDBFFu) {
            w->high_surrogate = ch;
            return 0;
        }
        wchar_t pair[3];
        int wlen = 0;
        if (ch >= 0xDC00u && ch <= 0xDFFFu && w->high_surrogate != 0) {
            pair[0] = w->high_surrogate;
            pair[1] = ch;
            pair[2] = L'\0';
            w->high_surrogate = 0;
            wlen = 2;
        } else {
            w->high_surrogate = 0;
            /* Ignore ASCII control codes < 0x20 (handled via WM_KEYDOWN) */
            if (ch < 0x20u && ch != L'\n' && ch != L'\r' && ch != L'\t') {
                return 0;
            }
            if (ch == L'\r' || ch == L'\t' || ch == L'\n') {
                return 0;
            }
            pair[0] = ch;
            pair[1] = L'\0';
            wlen = 1;
        }
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_TEXT;
        int bytes = WideCharToMultiByte(CP_UTF8, 0, pair, wlen, ev.utf8,
                                        (int)sizeof(ev.utf8) - 1, NULL, NULL);
        if (bytes > 0) {
            ev.utf8[bytes] = '\0';
            aron__emit_event(w, &ev);
        }
        return 0;
    }

    case WM_SETFOCUS:
    case WM_KILLFOCUS: {
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_FOCUS;
        ev.focused = (msg == WM_SETFOCUS);
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_SETTINGCHANGE:
    case WM_DWMCOLORIZATIONCOLORCHANGED: {
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_THEME_CHANGED;
        ev.system_dark = aron__win32_query_system_dark();
        ev.system_accent = aron__win32_query_system_accent();
        aron__emit_event(w, &ev);
        return 0;
    }

    case WM_SETCURSOR:
        if (LOWORD(lp) == HTMINBUTTON || LOWORD(lp) == HTMAXBUTTON || LOWORD(lp) == HTCLOSE) {
            if (w->cur_arrow != NULL) {
                SetCursor(w->cur_arrow);
                return TRUE;
            }
        } else if (LOWORD(lp) == HTCLIENT) {
            HCURSOR hc = w->cur_arrow;
            switch (w->active_cursor) {
            case ARON_CURSOR_HAND:    hc = w->cur_hand; break;
            case ARON_CURSOR_IBEAM:   hc = w->cur_ibeam; break;
            case ARON_CURSOR_SIZE_WE: hc = w->cur_size_we; break;
            case ARON_CURSOR_SIZE_NS: hc = w->cur_size_ns; break;
            case ARON_CURSOR_ARROW:
            default:                  hc = w->cur_arrow; break;
            }
            if (hc != NULL) {
                SetCursor(hc);
                return TRUE;
            }
        }
        break;

    case WM_CLOSE: {
        AronPlatformEvent ev;
        memset(&ev, 0, sizeof(ev));
        ev.type = ARON_PLAT_EVT_CLOSE;
        aron__emit_event(w, &ev);
        w->should_quit = true;
        DestroyWindow(hwnd);
        return 0;
    }

    case WM_DESTROY:
        w->should_quit = true;
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---- PlatformOps methods ---- */

static AronPlatformWindow *aron__win32_create_window(const AronPlatformWindowCfg *cfg) {
    if (cfg == NULL) {
        return NULL;
    }
    aron__ensure_dpi_awareness();

    HINSTANCE hinst = GetModuleHandleW(NULL);
    WNDCLASSEXW existing;
    memset(&existing, 0, sizeof(existing));
    existing.cbSize = sizeof(existing);
    if (!GetClassInfoExW(hinst, ARON_WND_CLASS, &existing)) {
        WNDCLASSEXW wc;
        memset(&wc, 0, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = aron__win32_wnd_proc;
        wc.hInstance = hinst;
        wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.lpszClassName = ARON_WND_CLASS;
        if (RegisterClassExW(&wc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return NULL;
        }
    }

    AronPlatformWindow *w = (AronPlatformWindow *)calloc(1u, sizeof(AronPlatformWindow));
    if (w == NULL) {
        return NULL;
    }

    w->min_width = cfg->min_width;
    w->min_height = cfg->min_height;
    w->custom_titlebar = cfg->custom_titlebar;
    w->dark = cfg->dark;
    w->backdrop = cfg->backdrop;
    w->user_data = cfg->user_data;
    if (cfg->callbacks != NULL) {
        w->callbacks = *cfg->callbacks;
        w->has_callbacks = true;
    }
    w->cur_arrow = LoadCursorW(NULL, IDC_ARROW);
    w->cur_hand = LoadCursorW(NULL, IDC_HAND);
    w->cur_ibeam = LoadCursorW(NULL, IDC_IBEAM);
    w->cur_size_we = LoadCursorW(NULL, IDC_SIZEWE);
    w->cur_size_ns = LoadCursorW(NULL, IDC_SIZENS);
    w->active_cursor = ARON_CURSOR_ARROW;

    DWORD ex_style = WS_EX_NOREDIRECTIONBITMAP;
    w->has_noredirection = true;
    /* Keep caption/thickframe/min/max for Snap & DWM corners, strip WS_SYSMENU so OS never paints ghost caption buttons behind translucent titlebar */
    DWORD style = cfg->custom_titlebar
        ? (WS_OVERLAPPED | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)
        : WS_OVERLAPPEDWINDOW;

    uint32_t sys_dpi = aron__query_hwnd_dpi(NULL);
    int req_w = (cfg->width > 0) ? MulDiv(cfg->width, (int)sys_dpi, 96) : 960;
    int req_h = (cfg->height > 0) ? MulDiv(cfg->height, (int)sys_dpi, 96) : 640;

    RECT wr = {0, 0, req_w, req_h};
    if (!cfg->custom_titlebar) {
        AdjustWindowRectEx(&wr, style, FALSE, ex_style);
    }

    int win_w = wr.right - wr.left;
    int win_h = wr.bottom - wr.top;
    RECT wa = {0, 0, 1280, 800};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - win_w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - win_h) / 2;

    wchar_t *wtitle = aron__utf8_to_wide(cfg->title ? cfg->title : "AronUI");
    HWND hwnd = CreateWindowExW(
        ex_style, ARON_WND_CLASS, wtitle ? wtitle : L"AronUI", style,
        x, y, win_w, win_h, NULL, NULL, hinst, w);
    free(wtitle);

    if (hwnd == NULL) {
        free(w);
        return NULL;
    }
    w->hwnd = hwnd;
    w->dpi = aron__query_hwnd_dpi(hwnd);
    (void)aron__win32_sync_dwm_chrome(w, w->dark, cfg->backdrop);

    if (cfg->custom_titlebar) {
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    if (!cfg->hidden) {
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
    }
    return w;
}

static void aron__win32_destroy_window(AronPlatformWindow *win) {
    if (win == NULL) {
        return;
    }
    if (win->hwnd != NULL && IsWindow(win->hwnd)) {
        SetWindowLongPtrW(win->hwnd, GWLP_USERDATA, 0);
        DestroyWindow(win->hwnd);
        win->hwnd = NULL;
    }
    free(win);
}

static void aron__win32_show_window(AronPlatformWindow *win, bool show) {
    if (win != NULL && win->hwnd != NULL) {
        ShowWindow(win->hwnd, show ? SW_SHOW : SW_HIDE);
        if (show) {
            UpdateWindow(win->hwnd);
        }
    }
}

static void *aron__win32_get_native_handle(AronPlatformWindow *win) {
    return (win != NULL) ? (void *)win->hwnd : NULL;
}

static void aron__win32_get_client_size(AronPlatformWindow *win, int *out_w, int *out_h) {
    int w = 0, h = 0;
    if (win != NULL && win->hwnd != NULL) {
        RECT cr;
        if (GetClientRect(win->hwnd, &cr)) {
            w = cr.right - cr.left;
            h = cr.bottom - cr.top;
        }
    }
    if (out_w != NULL) *out_w = w;
    if (out_h != NULL) *out_h = h;
}

static uint32_t aron__win32_get_dpi(AronPlatformWindow *win) {
    if (win == NULL) {
        return 96u;
    }
    return (win->dpi >= 96u) ? win->dpi : 96u;
}

static bool aron__win32_pump_events(AronPlatformWindow *win, bool *out_should_quit) {
    if (out_should_quit != NULL) {
        *out_should_quit = false;
    }
    if (win == NULL) {
        return false;
    }
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            win->should_quit = true;
            if (out_should_quit != NULL) {
                *out_should_quit = true;
            }
            return true;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (win->should_quit && out_should_quit != NULL) {
        *out_should_quit = true;
    }
    return true;
}

static void aron__win32_wait_message(AronPlatformWindow *win) {
    (void)win;
    WaitMessage();
}

static void aron__win32_set_timer(AronPlatformWindow *win, uint32_t interval_ms, bool enable) {
    if (win == NULL || win->hwnd == NULL) {
        return;
    }
    if (enable) {
        SetTimer(win->hwnd, ARON_TIMER_ID, interval_ms ? interval_ms : 16u, NULL);
    } else {
        KillTimer(win->hwnd, ARON_TIMER_ID);
    }
}

static void aron__win32_post_invalidate(AronPlatformWindow *win) {
    if (win != NULL && win->hwnd != NULL) {
        PostMessageW(win->hwnd, ARON_WM_APP_INVALIDATE, 0, 0);
    }
}

static void aron__win32_invalidate_now(AronPlatformWindow *win) {
    if (win != NULL && win->hwnd != NULL) {
        InvalidateRect(win->hwnd, NULL, FALSE);
    }
}

static uint64_t aron__win32_now_ms(void) {
    static LARGE_INTEGER freq = {0};
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (uint64_t)((now.QuadPart * 1000LL) / freq.QuadPart);
}

static bool aron__win32_clipboard_set_utf8(AronPlatformWindow *win, const char *utf8) {
    HWND owner = (win != NULL) ? win->hwnd : NULL;
    wchar_t *w = aron__utf8_to_wide(utf8 ? utf8 : "");
    if (w == NULL) {
        return false;
    }
    size_t bytes = (wcslen(w) + 1u) * sizeof(wchar_t);
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hmem == NULL) {
        free(w);
        return false;
    }
    void *dst = GlobalLock(hmem);
    if (dst == NULL) {
        GlobalFree(hmem);
        free(w);
        return false;
    }
    memcpy(dst, w, bytes);
    GlobalUnlock(hmem);
    free(w);

    if (!OpenClipboard(owner)) {
        GlobalFree(hmem);
        return false;
    }
    EmptyClipboard();
    if (SetClipboardData(CF_UNICODETEXT, hmem) == NULL) {
        CloseClipboard();
        GlobalFree(hmem);
        return false;
    }
    CloseClipboard();
    return true;
}

static bool aron__win32_clipboard_get_utf8(AronPlatformWindow *win, char *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) {
        return false;
    }
    out_utf8[0] = '\0';
    HWND owner = (win != NULL) ? win->hwnd : NULL;
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(owner)) {
        return false;
    }
    HANDLE hdata = GetClipboardData(CF_UNICODETEXT);
    bool ok = false;
    if (hdata != NULL) {
        const wchar_t *src = (const wchar_t *)GlobalLock(hdata);
        if (src != NULL) {
            ok = aron__wide_to_utf8(src, out_utf8, cap);
            GlobalUnlock(hdata);
        }
    }
    CloseClipboard();
    return ok;
}

static wchar_t *aron__build_filter_pair(const char *desc, const char *pat) {
    wchar_t *wd = aron__utf8_to_wide(desc ? desc : "All Files");
    wchar_t *wp = aron__utf8_to_wide(pat ? pat : "*.*");
    if (wd == NULL || wp == NULL) {
        free(wd);
        free(wp);
        return NULL;
    }
    size_t ld = wcslen(wd);
    size_t lp = wcslen(wp);
    wchar_t *buf = (wchar_t *)calloc(ld + 1u + lp + 2u, sizeof(wchar_t));
    if (buf != NULL) {
        memcpy(buf, wd, ld * sizeof(wchar_t));
        memcpy(buf + ld + 1u, wp, lp * sizeof(wchar_t));
    }
    free(wd);
    free(wp);
    return buf;
}

static bool aron__win32_dialog_open_file(AronPlatformWindow *win, const char *filter_desc,
                                         const char *filter_pat, char *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) {
        return false;
    }
    out_utf8[0] = '\0';
    wchar_t path_w[1024] = {0};
    wchar_t *flt = aron__build_filter_pair(filter_desc, filter_pat);

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = (win != NULL) ? win->hwnd : NULL;
    ofn.lpstrFilter = flt;
    ofn.lpstrFile = path_w;
    ofn.nMaxFile = (DWORD)(sizeof(path_w) / sizeof(path_w[0]));
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    bool ok = (GetOpenFileNameW(&ofn) != FALSE) && aron__wide_to_utf8(path_w, out_utf8, cap);
    free(flt);
    return ok;
}

static bool aron__win32_dialog_save_file(AronPlatformWindow *win, const char *filter_desc,
                                         const char *filter_pat, const char *def_ext,
                                         char *out_utf8, size_t cap) {
    if (out_utf8 == NULL || cap == 0u) {
        return false;
    }
    out_utf8[0] = '\0';
    wchar_t path_w[1024] = {0};
    wchar_t *flt = aron__build_filter_pair(filter_desc, filter_pat);
    wchar_t *ext_w = def_ext ? aron__utf8_to_wide(def_ext) : NULL;

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = (win != NULL) ? win->hwnd : NULL;
    ofn.lpstrFilter = flt;
    ofn.lpstrDefExt = ext_w;
    ofn.lpstrFile = path_w;
    ofn.nMaxFile = (DWORD)(sizeof(path_w) / sizeof(path_w[0]));
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    bool ok = (GetSaveFileNameW(&ofn) != FALSE) && aron__wide_to_utf8(path_w, out_utf8, cap);
    free(ext_w);
    free(flt);
    return ok;
}

static void aron__win32_set_cursor(AronPlatformWindow *win, AronCursor cursor) {
    if (win != NULL) {
        win->active_cursor = cursor;
    }
}

static void aron__win32_set_titlebar_rects(AronPlatformWindow *win, bool custom_titlebar,
                                           float titlebar_h, AronRect min_btn,
                                           AronRect max_btn, AronRect close_btn) {
    if (win == NULL) {
        return;
    }
    win->custom_titlebar = custom_titlebar;
    win->titlebar_h_dip = titlebar_h;
    win->min_btn_dip = min_btn;
    win->max_btn_dip = max_btn;
    win->close_btn_dip = close_btn;
}

static void aron__win32_minimize(AronPlatformWindow *win) {
    if (win != NULL && win->hwnd != NULL) {
        ShowWindow(win->hwnd, SW_MINIMIZE);
    }
}

static void aron__win32_toggle_maximize(AronPlatformWindow *win) {
    if (win != NULL && win->hwnd != NULL) {
        ShowWindow(win->hwnd, IsZoomed(win->hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    }
}

static void aron__win32_close(AronPlatformWindow *win) {
    if (win != NULL && win->hwnd != NULL) {
        PostMessageW(win->hwnd, WM_CLOSE, 0, 0);
    }
}

static bool aron__win32_is_maximized(AronPlatformWindow *win) {
    return (win != NULL && win->hwnd != NULL && IsZoomed(win->hwnd) != FALSE);
}

static const AronPlatformOps ARON_PLATFORM_WIN32_OPS = {
    .create_window = aron__win32_create_window,
    .destroy_window = aron__win32_destroy_window,
    .show_window = aron__win32_show_window,
    .get_native_handle = aron__win32_get_native_handle,
    .get_client_size = aron__win32_get_client_size,
    .get_dpi = aron__win32_get_dpi,
    .pump_events = aron__win32_pump_events,
    .wait_message = aron__win32_wait_message,
    .set_timer = aron__win32_set_timer,
    .post_invalidate = aron__win32_post_invalidate,
    .invalidate_now = aron__win32_invalidate_now,
    .now_ms = aron__win32_now_ms,
    .query_system_dark = aron__win32_query_system_dark,
    .query_system_accent = aron__win32_query_system_accent,
    .sync_dwm_chrome = aron__win32_sync_dwm_chrome,
    .clipboard_set_utf8 = aron__win32_clipboard_set_utf8,
    .clipboard_get_utf8 = aron__win32_clipboard_get_utf8,
    .dialog_open_file = aron__win32_dialog_open_file,
    .dialog_save_file = aron__win32_dialog_save_file,
    .set_cursor = aron__win32_set_cursor,
    .set_titlebar_rects = aron__win32_set_titlebar_rects,
    .minimize_window = aron__win32_minimize,
    .toggle_maximize_window = aron__win32_toggle_maximize,
    .close_window = aron__win32_close,
    .is_maximized = aron__win32_is_maximized
};

const AronPlatformOps *aron_platform_win32_ops(void) {
    return &ARON_PLATFORM_WIN32_OPS;
}
