#pragma once

#include <windows.h>

struct DesktopAttachResult {
    HWND hostParent = nullptr;
    HWND insertAfter = nullptr;
    int width = 1920;
    int height = 1080;
    bool attached = false;
};

// Attaches the given borderless window behind desktop icons on Win10 & Win11 (including 24H2+).
DesktopAttachResult AttachToDesktop(HWND wallpaperHwnd);

// Updates window bounds to match the virtual desktop (all monitors).
void ResizeToDesktop(HWND wallpaperHwnd, HWND insertAfter, int& outWidth, int& outHeight);

// Returns true if a maximized or fullscreen app covers the primary desktop.
bool IsDesktopOccluded(HWND ignoreHwnd1, HWND ignoreHwnd2);
