#pragma once

#include <windows.h>
#include <string>
#include <vector>

#include "renderer.h"
#include "wallpaper.h"

struct AppState {
    std::wstring exeDir;
    std::wstring dataDir;
    AppSettings settings;
    std::vector<WallpaperPack> packs;
    size_t activeIndex = 0;

    float animationTime = 0;
    ULONGLONG lastStudioFrame = 0;
    ULONGLONG aeroStart = 0;

    bool manualPaused = false;
    bool autoPaused = false;
    bool batteryPaused = false;
    bool sessionLocked = false;
    bool windowedPreview = false;

    HWND wallpaperHwnd = nullptr;
    HWND hostInsertAfter = nullptr;
    HWND controlHwnd = nullptr;
    HWND settingsHwnd = nullptr;

    HICON trayIcon = nullptr;
    HICON appIconLarge = nullptr;
    UINT taskbarCreatedMsg = 0;
    UINT openSettingsMsg = 0;

    Renderer renderer;

    WallpaperPack* ActivePack() {
        if (packs.empty() || activeIndex >= packs.size()) return nullptr;
        return &packs[activeIndex];
    }
};

constexpr UINT WM_TRAYICON = WM_APP + 1;

bool SelectAeroScene(AppState& app, int index);
bool SwitchWallpaper(AppState& app, size_t newIndex);
bool ReloadCurrentShader(AppState& app, bool showErrors);
void RescanWallpapers(AppState& app);

bool InitTrayIcon(AppState& app, bool showFirstRunTip = false);
void RemoveTrayIcon(AppState& app);
void ShowTrayContextMenu(AppState& app);
bool HandleTrayCommand(AppState& app, WPARAM wParam);

void OpenSettingsWindow(AppState& app);
void CloseSettingsWindow(AppState& app);
