#include "desktop_host.h"
#include <dwmapi.h>
#include <string>

namespace {

struct WorkerSearchState {
    HWND defViewParent = nullptr;
    HWND defView = nullptr;
    HWND workerBehindIcons = nullptr;
};

BOOL CALLBACK EnumWindowsForWorker(HWND hwnd, LPARAM lParam) {
    auto* state = reinterpret_cast<WorkerSearchState*>(lParam);
    HWND defView = FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr);
    if (defView != nullptr) {
        state->defViewParent = hwnd;
        state->defView = defView;
        state->workerBehindIcons = FindWindowExW(nullptr, hwnd, L"WorkerW", nullptr);
        return FALSE;
    }
    return TRUE;
}

bool IsShellOrSystemWindow(HWND hwnd) {
    wchar_t cls[128] = {};
    if (GetClassNameW(hwnd, cls, 128) == 0) return true;
    std::wstring c(cls);
    return c == L"Progman" ||
           c == L"WorkerW" ||
           c == L"Shell_TrayWnd" ||
           c == L"Shell_SecondaryTrayWnd" ||
           c == L"Windows.UI.Core.CoreWindow" ||
           c == L"TaskListThumbnailWnd";
}

} // namespace

DesktopAttachResult AttachToDesktop(HWND wallpaperHwnd) {
    DesktopAttachResult res;
    res.width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    res.height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (res.width <= 0) res.width = GetSystemMetrics(SM_CXSCREEN);
    if (res.height <= 0) res.height = GetSystemMetrics(SM_CYSCREEN);

    HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman) {
        return res;
    }

    // Ask Explorer to create/ensure the WorkerW wallpaper layer
    DWORD_PTR msgResult = 0;
    SendMessageTimeoutW(progman, 0x052C, 0xD, 0x1, SMTO_NORMAL, 1000, &msgResult);

    // Check for Windows 11 24H2 / 25H2 (Build 26100/26200+) raised desktop:
    // SHELLDLL_DefView remains a direct child of Progman, with WorkerW beneath it.
    HWND progmanDefView = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
    bool isRaisedDesktop = (progmanDefView != nullptr);

    if (isRaisedDesktop) {
        // Inject directly into Progman between SHELLDLL_DefView (icons) and WorkerW (static wallpaper)
        res.hostParent = progman;
        res.insertAfter = progmanDefView;
    } else {
        // Classic Windows 10 / Windows 11 23H2: sibling top-level WorkerW behind icons
        WorkerSearchState search;
        EnumWindows(EnumWindowsForWorker, reinterpret_cast<LPARAM>(&search));
        if (search.workerBehindIcons != nullptr) {
            res.hostParent = search.workerBehindIcons;
            res.insertAfter = HWND_TOP;
        } else {
            res.hostParent = progman;
            res.insertAfter = HWND_BOTTOM;
        }
    }

    LONG_PTR style = GetWindowLongPtrW(wallpaperHwnd, GWL_STYLE);
    style &= ~WS_POPUP;
    style |= WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS;
    SetWindowLongPtrW(wallpaperHwnd, GWL_STYLE, style);

    LONG_PTR exStyle = GetWindowLongPtrW(wallpaperHwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT;
    if (isRaisedDesktop) {
        // Required on Windows 11 24H2/25H2 for DWM to composite DXGI child windows inside Progman
        exStyle |= WS_EX_LAYERED;
    }
    SetWindowLongPtrW(wallpaperHwnd, GWL_EXSTYLE, exStyle);

    if (isRaisedDesktop) {
        SetLayeredWindowAttributes(wallpaperHwnd, 0, 255, LWA_ALPHA);
    }

    SetParent(wallpaperHwnd, res.hostParent);
    SetWindowPos(
        wallpaperHwnd,
        res.insertAfter,
        0, 0,
        res.width, res.height,
        SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_SHOWWINDOW
    );
    ShowWindow(wallpaperHwnd, SW_SHOWNOACTIVATE);

    res.attached = true;
    return res;
}

void ResizeToDesktop(HWND wallpaperHwnd, HWND insertAfter, int& outWidth, int& outHeight) {
    outWidth = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    outHeight = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (outWidth <= 0) outWidth = GetSystemMetrics(SM_CXSCREEN);
    if (outHeight <= 0) outHeight = GetSystemMetrics(SM_CYSCREEN);

    SetWindowPos(
        wallpaperHwnd,
        insertAfter ? insertAfter : HWND_TOP,
        0, 0,
        outWidth, outHeight,
        SWP_NOACTIVATE | SWP_SHOWWINDOW
    );
}

bool IsDesktopOccluded(HWND ignoreHwnd1, HWND ignoreHwnd2) {
    HWND fg = GetForegroundWindow();
    if (!fg || fg == ignoreHwnd1 || fg == ignoreHwnd2) return false;
    if (!IsWindowVisible(fg) || IsIconic(fg)) return false;
    if (IsShellOrSystemWindow(fg)) return false;

    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(fg, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
        return false;
    }

    if (IsZoomed(fg)) {
        return true;
    }

    HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(mon, &mi)) return false;

    RECT rc = {};
    if (!GetWindowRect(fg, &rc)) return false;

    int monW = mi.rcMonitor.right - mi.rcMonitor.left;
    int monH = mi.rcMonitor.bottom - mi.rcMonitor.top;
    int winW = rc.right - rc.left;
    int winH = rc.bottom - rc.top;

    return (winW >= monW - 4) && (winH >= monH - 4) &&
           (rc.left <= mi.rcMonitor.left + 4) && (rc.top <= mi.rcMonitor.top + 4);
}
