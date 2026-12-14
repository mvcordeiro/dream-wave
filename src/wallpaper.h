#pragma once

#include <windows.h>
#include <string>
#include <vector>

struct Color3 {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

struct WallpaperParams {
    Color3 bgTop         = { 0.02f, 0.07f, 0.19f };
    Color3 bgBottom      = { 0.07f, 0.24f, 0.52f };
    Color3 wavePrimary   = { 0.35f, 0.68f, 1.00f };
    Color3 waveSecondary = { 0.14f, 0.42f, 0.85f };
    Color3 particleColor = { 0.85f, 0.94f, 1.00f };
    float speed          = 1.0f;
    float intensity      = 1.0f;
    float particles      = 0.75f;
    float angle          = 0.0f;   // degrees (-45..+45)
    float scale          = 1.0f;   // zoom (0.50..2.20)
    float thickness      = 1.0f;   // ribbon/pattern thickness (0.40..2.20)
};

struct WallpaperPack {
    std::wstring id;
    std::wstring name;
    std::wstring subtitle;
    std::wstring shaderPath;
    std::wstring configPath;
    WallpaperParams defaults;
    WallpaperParams current;
};

struct ColorPreset {
    std::wstring name;
    Color3 bgTop;
    Color3 bgBottom;
    Color3 wavePrimary;
    Color3 waveSecondary;
    Color3 particleColor;
};

inline constexpr int kAeroCount = 11;

struct AppSettings {
    int aeroScene = 0;
    int aeroMinutes = 0; // zero holds the selected scene
    std::wstring activeWallpaperId;
    int targetFps = 60;
    bool autoPause = true;
    bool pauseOnBattery = false;
};

std::wstring GetExeDir();
std::wstring ScenePath(int scene);
inline int AeroSceneId(int index) { return index == 0 ? 0 : index + 7; }
std::wstring GetDataDir(const std::wstring& exeDir);
void EnsureDefaultWallpapers(const std::wstring& dataDir);

bool IsStartupEnabled();
bool SetStartupEnabled(bool enable);
bool IsRunningOnBattery();

Color3 Color3FromHex(const std::wstring& hex, Color3 fallback);
std::wstring Color3ToHex(Color3 c);
COLORREF Color3ToCOLORREF(Color3 c);
Color3 Color3FromCOLORREF(COLORREF cr);

std::vector<WallpaperPack> DiscoverWallpapers(const std::wstring& exeDir, const std::wstring& dataDir);
void LoadUserSettings(const std::wstring& dataDir, AppSettings& app, std::vector<WallpaperPack>& packs);
void SaveUserSettings(const std::wstring& dataDir, const AppSettings& app, const std::vector<WallpaperPack>& packs);
const std::vector<ColorPreset>& GetPS3Presets();
