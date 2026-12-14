#include <windows.h>
#include <wtsapi32.h>
#include <filesystem>
#include <string>

#include "desktop_host.h"
#include "renderer.h"
#include "resource.h"
#include "studio_server.h"
#include "tray_ui.h"
#include "wallpaper.h"

namespace {

AppState g_app;

LRESULT CALLBACK WallpaperWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_SIZE:
        if (g_app.windowedPreview && wParam != SIZE_MINIMIZED) {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            if (w > 0 && h > 0) g_app.renderer.Resize(w, h);
        }
        return 0;
    case WM_CLOSE:
        if (g_app.windowedPreview) {
            PostQuitMessage(0);
            return 0;
        }
        break;
    case WM_PAINT:
        ValidateRect(hwnd, nullptr);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK ControlWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == g_app.taskbarCreatedMsg && g_app.taskbarCreatedMsg != 0) {
        InitTrayIcon(g_app, false);
        return 0;
    }
    if (msg == g_app.openSettingsMsg && g_app.openSettingsMsg != 0) {
        OpenSettingsWindow(g_app);
        return 0;
    }

    switch (msg) {
    case WM_STUDIO_SYNC:
        HandleStudioSyncOnMainThread(g_app, reinterpret_cast<StudioSyncRequest*>(lParam));
        return 0;

    case WM_TRAYICON:
        if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
            ShowTrayContextMenu(g_app);
        } else if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
            OpenSettingsWindow(g_app);
        }
        return 0;

    case WM_COMMAND:
        if (HandleTrayCommand(g_app, wParam)) return 0;
        break;

    case WM_DISPLAYCHANGE:
        if (!g_app.windowedPreview && g_app.wallpaperHwnd) {
            int w = 0, h = 0;
            ResizeToDesktop(g_app.wallpaperHwnd, g_app.hostInsertAfter, w, h);
            g_app.renderer.Resize(w, h);
        }
        return 0;

    case WM_WTSSESSION_CHANGE:
        if (wParam == WTS_SESSION_LOCK) {
            g_app.sessionLocked = true;
        } else if (wParam == WTS_SESSION_UNLOCK) {
            g_app.sessionLocked = false;
        }
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool HasCommandLineFlag(const wchar_t* flag) {
    const wchar_t* cmd = GetCommandLineW();
    return cmd && wcsstr(cmd, flag) != nullptr;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_app.openSettingsMsg = RegisterWindowMessageW(L"DreamWave_OpenSettings");
    g_app.windowedPreview = HasCommandLineFlag(L"--preview");
    bool openSettingsOnLaunch = HasCommandLineFlag(L"--settings");

    // Single-instance guard: if already running, pop open the Options UI!
    HANDLE hMutex = nullptr;
    if (!g_app.windowedPreview) {
        hMutex = CreateMutexW(nullptr, TRUE, L"Local\\DreamWaveSingleInstanceMutex");
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            if (hMutex) CloseHandle(hMutex);
            HWND existing = FindWindowW(L"DreamWaveControlWnd", L"DreamWaveControl");
            if (existing && g_app.openSettingsMsg) {
                PostMessageW(existing, g_app.openSettingsMsg, 0, 0);
            }
            return 0;
        }
    }

    g_app.exeDir = GetExeDir();
    g_app.dataDir = GetDataDir(g_app.exeDir);
    bool isFirstRun = !std::filesystem::exists(std::filesystem::path(g_app.dataDir) / L"settings.ini");

    EnsureDefaultWallpapers(g_app.dataDir);
    g_app.packs = DiscoverWallpapers(g_app.exeDir, g_app.dataDir);
    if (g_app.packs.empty()) {
        MessageBoxW(nullptr, L"No wallpaper packs found in the 'wallpapers' folder.", L"DreamWave", MB_OK | MB_ICONERROR);
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    LoadUserSettings(g_app.dataDir, g_app.settings, g_app.packs);
    g_app.activeIndex = 0;
    for (size_t i = 0; i < g_app.packs.size(); ++i) {
        if (g_app.packs[i].id == g_app.settings.activeWallpaperId) {
            g_app.activeIndex = i;
            break;
        }
    }

    g_app.settings.activeWallpaperId = g_app.packs[g_app.activeIndex].id;

    WNDCLASSEXW wcCtrl = {};
    wcCtrl.cbSize = sizeof(wcCtrl);
    wcCtrl.lpfnWndProc = ControlWndProc;
    wcCtrl.hInstance = hInstance;
    wcCtrl.lpszClassName = L"DreamWaveControlWnd";
    RegisterClassExW(&wcCtrl);

    WNDCLASSEXW wcWp = {};
    wcWp.cbSize = sizeof(wcWp);
    wcWp.lpfnWndProc = WallpaperWndProc;
    wcWp.hInstance = hInstance;
    wcWp.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcWp.hIcon = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
    wcWp.hIconSm = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    wcWp.lpszClassName = L"DreamWaveCanvasWnd";
    RegisterClassExW(&wcWp);

    g_app.taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");
    g_app.controlHwnd = CreateWindowExW(
        0, L"DreamWaveControlWnd", L"DreamWaveControl",
        0, 0, 0, 0, 0, nullptr, nullptr, hInstance, nullptr
    );
    WTSRegisterSessionNotification(g_app.controlHwnd, NOTIFY_FOR_THIS_SESSION);

    int width = 1280;
    int height = 720;
    if (g_app.windowedPreview) {
        g_app.wallpaperHwnd = CreateWindowExW(
            0, L"DreamWaveCanvasWnd", L"DreamWave (Preview Mode)",
            WS_OVERLAPPEDWINDOW | WS_VISIBLE,
            CW_USEDEFAULT, CW_USEDEFAULT, width, height,
            nullptr, nullptr, hInstance, nullptr
        );
        RECT rc = {};
        GetClientRect(g_app.wallpaperHwnd, &rc);
        width = rc.right - rc.left;
        height = rc.bottom - rc.top;
    } else {
        g_app.wallpaperHwnd = CreateWindowExW(
            WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT,
            L"DreamWaveCanvasWnd", L"DreamWaveCanvas",
            WS_POPUP,
            0, 0, 100, 100,
            nullptr, nullptr, hInstance, nullptr
        );
        DesktopAttachResult attach = AttachToDesktop(g_app.wallpaperHwnd);
        g_app.hostInsertAfter = attach.insertAfter;
        width = attach.width;
        height = attach.height;
    }

    std::wstring err;
    if (!g_app.renderer.Initialize(g_app.wallpaperHwnd, width, height, err)) {
        MessageBoxW(nullptr, err.c_str(), L"DreamWave - Direct3D Error", MB_OK | MB_ICONERROR);
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    if (!g_app.renderer.LoadPixelShader(g_app.packs[g_app.activeIndex], g_app.settings.aeroScene, err)) {
        MessageBoxW(nullptr, err.c_str(), L"DreamWave - Shader Error", MB_OK | MB_ICONERROR);
        g_app.renderer.Shutdown();
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    InitTrayIcon(g_app, isFirstRun && !g_app.windowedPreview);
    if (openSettingsOnLaunch) {
        OpenSettingsWindow(g_app);
    }

    // Trim one-time startup & shader compiler pages from working set
    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));

    HANDLE frameTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!frameTimer) {
        frameTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }

    LARGE_INTEGER freq = {}, prevCounter = {}, nowCounter = {};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prevCounter);

    g_app.aeroStart = GetTickCount64();
    ULONGLONG lastStatusCheck = 0;

    MSG msg = {};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        ULONGLONG nowTick = GetTickCount64();
        if (nowTick - lastStatusCheck >= 250) {
            lastStatusCheck = nowTick;
            const auto& settings = g_app.settings;
            if (settings.aeroMinutes && g_app.ActivePack() && g_app.ActivePack()->id == L"frutiger_aero" &&
                nowTick - g_app.aeroStart >= settings.aeroMinutes * 60000ULL) {
                g_app.aeroStart = nowTick;
                if (SelectAeroScene(g_app, (settings.aeroScene + 1) % kAeroCount)) {
                    SaveUserSettings(g_app.dataDir, settings, g_app.packs);
                }
            }
            if (!g_app.windowedPreview && g_app.settings.autoPause) {
                g_app.autoPaused = IsDesktopOccluded(g_app.wallpaperHwnd, g_app.settingsHwnd);
            } else {
                g_app.autoPaused = false;
            }
            g_app.batteryPaused = g_app.settings.pauseOnBattery && IsRunningOnBattery();
        }

        bool desktopPaused = g_app.manualPaused || g_app.autoPaused || g_app.batteryPaused || g_app.sessionLocked;
        bool previewActive = (g_app.settingsHwnd != nullptr && IsWindowVisible(g_app.settingsHwnd) && !IsIconic(g_app.settingsHwnd) && !g_app.manualPaused);

        QueryPerformanceCounter(&nowCounter);
        double dt = static_cast<double>(nowCounter.QuadPart - prevCounter.QuadPart) / static_cast<double>(freq.QuadPart);
        prevCounter = nowCounter;
        if (dt > 0.1) dt = 0.1;

        // Keep Studio moving if its own window covers the desktop.
        if (g_app.autoPaused && !g_app.manualPaused && !g_app.sessionLocked && !g_app.batteryPaused &&
            nowTick - g_app.lastStudioFrame < 500 && g_app.ActivePack()) {
            g_app.animationTime += static_cast<float>(dt) * g_app.ActivePack()->current.speed;
        }
        if (desktopPaused && !previewActive) {
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 250, QS_ALLINPUT);
            continue;
        }

        WallpaperPack* pack = g_app.ActivePack();
        if (pack) {
            g_app.animationTime += static_cast<float>(dt) * pack->current.speed;
            if (!desktopPaused) {
                g_app.renderer.Render(g_app.animationTime, pack->current);
            }
            if (previewActive) {
                g_app.renderer.RenderPreview(g_app.animationTime, pack->current);
            }
        }

        int fps = (g_app.settings.targetFps == 30) ? 30 : (g_app.settings.targetFps == 120 ? 120 : 60);
        double frameSeconds = 1.0 / static_cast<double>(fps);

        LARGE_INTEGER afterRender = {};
        QueryPerformanceCounter(&afterRender);
        double renderSeconds = static_cast<double>(afterRender.QuadPart - nowCounter.QuadPart) / static_cast<double>(freq.QuadPart);
        double waitSeconds = frameSeconds - renderSeconds;

        if (waitSeconds > 0.0005 && frameTimer) {
            LARGE_INTEGER due = {};
            due.QuadPart = -static_cast<LONGLONG>(waitSeconds * 10000000.0);
            SetWaitableTimer(frameTimer, &due, 0, nullptr, nullptr, FALSE);
            MsgWaitForMultipleObjects(1, &frameTimer, FALSE, 50, QS_ALLINPUT);
        } else {
            Sleep(1);
        }
    }

    if (frameTimer) CloseHandle(frameTimer);
    CloseSettingsWindow(g_app);
    RemoveTrayIcon(g_app);
    WTSUnRegisterSessionNotification(g_app.controlHwnd);
    g_app.renderer.Shutdown();
    if (g_app.wallpaperHwnd) DestroyWindow(g_app.wallpaperHwnd);
    if (g_app.controlHwnd) DestroyWindow(g_app.controlHwnd);
    if (hMutex) CloseHandle(hMutex);
    CoUninitialize();

    return 0;
}
