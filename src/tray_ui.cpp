#include "tray_ui.h"
#include "resource.h"
#include "studio_server.h"

#include <shellapi.h>

namespace {

constexpr UINT ID_TRAY_OPEN_SETTINGS   = 1001;
constexpr UINT ID_TRAY_RELOAD_SHADER   = 1002;
constexpr UINT ID_TRAY_RESCAN_PACKS    = 1003;
constexpr UINT ID_TRAY_FPS_30          = 1004;
constexpr UINT ID_TRAY_FPS_60          = 1005;
constexpr UINT ID_TRAY_FPS_120         = 1006;
constexpr UINT ID_TRAY_AUTOPAUSE       = 1007;
constexpr UINT ID_TRAY_BATTERY_PAUSE   = 1008;
constexpr UINT ID_TRAY_STARTUP         = 1009;
constexpr UINT ID_TRAY_PAUSE_TOGGLE    = 1010;
constexpr UINT ID_TRAY_OPEN_FOLDER     = 1011;
constexpr UINT ID_TRAY_EXIT            = 1012;
constexpr UINT ID_TRAY_WALLPAPER_BASE  = 2000;

} // namespace

bool SelectAeroScene(AppState& app, int index) {
    if (index < 0 || index >= kAeroCount) return false;
    if (!app.renderer.SetScene(AeroSceneId(index))) return false;
    app.settings.aeroScene = index;
    app.aeroStart = GetTickCount64();
    return true;
}

bool SwitchWallpaper(AppState& app, size_t newIndex) {
    if (newIndex >= app.packs.size()) return false;
    std::wstring err;
    if (!app.renderer.LoadPixelShader(app.packs[newIndex], app.settings.aeroScene, err)) {
        MessageBoxW(nullptr, err.c_str(), L"DreamWave - Shader Error", MB_OK | MB_ICONERROR);
        return false;
    }
    app.aeroStart = GetTickCount64();
    app.activeIndex = newIndex;
    app.settings.activeWallpaperId = app.packs[newIndex].id;
    SaveUserSettings(app.dataDir, app.settings, app.packs);
    return true;
}

bool ReloadCurrentShader(AppState& app, bool showErrors) {
    WallpaperPack* pack = app.ActivePack();
    if (!pack) return false;
    std::wstring err;
    if (!app.renderer.LoadPixelShader(*pack, app.settings.aeroScene, err)) {
        if (showErrors) {
            MessageBoxW(nullptr, err.c_str(), L"DreamWave - Shader Compile Error", MB_OK | MB_ICONERROR);
        }
        return false;
    }
    return true;
}

void RescanWallpapers(AppState& app) {
    std::wstring currentId = app.ActivePack() ? app.ActivePack()->id : app.settings.activeWallpaperId;
    app.packs = DiscoverWallpapers(app.exeDir, app.dataDir);
    LoadUserSettings(app.dataDir, app.settings, app.packs);

    app.activeIndex = 0;
    for (size_t i = 0; i < app.packs.size(); ++i) {
        if (app.packs[i].id == currentId) {
            app.activeIndex = i;
            break;
        }
    }
    if (!app.packs.empty()) {
        app.settings.activeWallpaperId = app.ActivePack()->id;
        ReloadCurrentShader(app, false);
    }
}

bool InitTrayIcon(AppState& app, bool showFirstRunTip) {
    HINSTANCE hInst = GetModuleHandleW(nullptr);
    if (!app.trayIcon) {
        app.trayIcon = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    }
    if (!app.appIconLarge) {
        app.appIconLarge = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
    }

    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = app.controlHwnd;
    nid.uID = 1;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon = app.trayIcon ? app.trayIcon : LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(nid.szTip, L"DreamWave - Live Wallpaper (Click for Studio)");

    if (showFirstRunTip) {
        nid.uFlags |= NIF_INFO;
        nid.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
        wcscpy_s(nid.szInfoTitle, L"DreamWave is running");
        wcscpy_s(nid.szInfo, L"Click the wave tray icon anytime to open DreamWave Studio.");
    }

    return Shell_NotifyIconW(NIM_ADD, &nid) == TRUE;
}

void RemoveTrayIcon(AppState& app) {
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = app.controlHwnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    if (app.trayIcon) {
        DestroyIcon(app.trayIcon);
        app.trayIcon = nullptr;
    }
    if (app.appIconLarge) {
        DestroyIcon(app.appIconLarge);
        app.appIconLarge = nullptr;
    }
}

void ShowTrayContextMenu(AppState& app) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING, ID_TRAY_OPEN_SETTINGS, L"Open DreamWave Studio");
    SetMenuDefaultItem(menu, ID_TRAY_OPEN_SETTINGS, FALSE);

    HMENU wpMenu = CreatePopupMenu();
    for (size_t i = 0; i < app.packs.size(); ++i) {
        UINT flags = MF_STRING | (i == app.activeIndex ? MF_CHECKED : 0);
        AppendMenuW(wpMenu, flags, ID_TRAY_WALLPAPER_BASE + static_cast<UINT>(i), app.packs[i].name.c_str());
    }
    AppendMenuW(wpMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(wpMenu, MF_STRING, ID_TRAY_RESCAN_PACKS, L"Rescan wallpapers folder");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(wpMenu), L"Wallpapers");

    AppendMenuW(menu, MF_STRING, ID_TRAY_RELOAD_SHADER, L"Reload shader");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    HMENU fpsMenu = CreatePopupMenu();
    AppendMenuW(fpsMenu, MF_STRING | (app.settings.targetFps == 30 ? MF_CHECKED : 0), ID_TRAY_FPS_30, L"30 fps");
    AppendMenuW(fpsMenu, MF_STRING | (app.settings.targetFps == 60 ? MF_CHECKED : 0), ID_TRAY_FPS_60, L"60 fps");
    AppendMenuW(fpsMenu, MF_STRING | (app.settings.targetFps == 120 ? MF_CHECKED : 0), ID_TRAY_FPS_120, L"120 fps");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(fpsMenu), L"Frame rate");

    AppendMenuW(menu, MF_STRING | (app.settings.autoPause ? MF_CHECKED : 0), ID_TRAY_AUTOPAUSE, L"Auto-pause when covered");
    AppendMenuW(menu, MF_STRING | (app.settings.pauseOnBattery ? MF_CHECKED : 0), ID_TRAY_BATTERY_PAUSE, L"Pause on battery");
    AppendMenuW(menu, MF_STRING | (IsStartupEnabled() ? MF_CHECKED : 0), ID_TRAY_STARTUP, L"Start with Windows");
    AppendMenuW(menu, MF_STRING | (app.manualPaused ? MF_CHECKED : 0), ID_TRAY_PAUSE_TOGGLE, app.manualPaused ? L"Resume" : L"Pause");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TRAY_OPEN_FOLDER, L"Open wallpapers folder");
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Exit DreamWave");

    POINT pt = {};
    GetCursorPos(&pt);
    SetForegroundWindow(app.controlHwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, app.controlHwnd, nullptr);
    PostMessageW(app.controlHwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

bool HandleTrayCommand(AppState& app, WPARAM wParam) {
    UINT id = LOWORD(wParam);
    if (id >= ID_TRAY_WALLPAPER_BASE && id < ID_TRAY_WALLPAPER_BASE + app.packs.size()) {
        SwitchWallpaper(app, id - ID_TRAY_WALLPAPER_BASE);
        return true;
    }

    switch (id) {
    case ID_TRAY_OPEN_SETTINGS:
        OpenSettingsWindow(app);
        return true;
    case ID_TRAY_RELOAD_SHADER:
        ReloadCurrentShader(app, true);
        return true;
    case ID_TRAY_RESCAN_PACKS:
        RescanWallpapers(app);
        return true;
    case ID_TRAY_FPS_30:
        app.settings.targetFps = 30;
        SaveUserSettings(app.dataDir, app.settings, app.packs);
        return true;
    case ID_TRAY_FPS_60:
        app.settings.targetFps = 60;
        SaveUserSettings(app.dataDir, app.settings, app.packs);
        return true;
    case ID_TRAY_FPS_120:
        app.settings.targetFps = 120;
        SaveUserSettings(app.dataDir, app.settings, app.packs);
        return true;
    case ID_TRAY_AUTOPAUSE:
        app.settings.autoPause = !app.settings.autoPause;
        if (!app.settings.autoPause) app.autoPaused = false;
        SaveUserSettings(app.dataDir, app.settings, app.packs);
        return true;
    case ID_TRAY_BATTERY_PAUSE:
        app.settings.pauseOnBattery = !app.settings.pauseOnBattery;
        if (!app.settings.pauseOnBattery) app.batteryPaused = false;
        SaveUserSettings(app.dataDir, app.settings, app.packs);
        return true;
    case ID_TRAY_STARTUP:
        SetStartupEnabled(!IsStartupEnabled());
        return true;
    case ID_TRAY_PAUSE_TOGGLE:
        app.manualPaused = !app.manualPaused;
        return true;
    case ID_TRAY_OPEN_FOLDER: {
        std::wstring folder = app.dataDir + L"\\wallpapers";
        ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return true;
    }
    case ID_TRAY_EXIT:
        PostQuitMessage(0);
        return true;
    default:
        return false;
    }
}

void OpenSettingsWindow(AppState& app) {
    LaunchStudioUI(app);
}

void CloseSettingsWindow(AppState&) {
    StopStudioServer();
}
