#include "wallpaper.h"
#include "default_wallpapers.h"

#include <shlobj.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <unordered_set>

namespace fs = std::filesystem;

static float Clamp01(float v) {
    return std::max(0.0f, std::min(1.0f, v));
}

std::wstring GetExeDir() {
    wchar_t buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len == 0) return L".";
    fs::path p(buf);
    return p.parent_path().wstring();
}

static bool IsDirWritable(const fs::path& dir) {
    std::error_code ec;
    fs::path probe = dir / L".dreamwave_write_test";
    std::ofstream f(probe, std::ios::binary);
    if (!f.good()) return false;
    f.close();
    fs::remove(probe, ec);
    return true;
}

std::wstring GetDataDir(const std::wstring& exeDir) {
    if (IsDirWritable(exeDir)) {
        return exeDir;
    }
    wchar_t* localAppData = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData)) && localAppData) {
        fs::path dir = fs::path(localAppData) / L"DreamWave";
        CoTaskMemFree(localAppData);
        std::error_code ec;
        fs::create_directories(dir, ec);
        return dir.wstring();
    }
    return exeDir;
}

bool IsStartupEnabled() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD size = 0;
    bool exists = (RegQueryValueExW(hKey, L"DreamWave", nullptr, &type, nullptr, &size) == ERROR_SUCCESS);
    RegCloseKey(hKey);
    return exists;
}

bool SetStartupEnabled(bool enable) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    bool ok = false;
    if (enable) {
        wchar_t exePath[MAX_PATH] = {};
        if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) > 0) {
            std::wstring val = L"\"" + std::wstring(exePath) + L"\"";
            ok = (RegSetValueExW(
                hKey, L"DreamWave", 0, REG_SZ,
                reinterpret_cast<const BYTE*>(val.c_str()),
                static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t))
            ) == ERROR_SUCCESS);
        }
    } else {
        LONG res = RegDeleteValueW(hKey, L"DreamWave");
        ok = (res == ERROR_SUCCESS || res == ERROR_FILE_NOT_FOUND);
    }
    RegCloseKey(hKey);
    return ok;
}

bool IsRunningOnBattery() {
    SYSTEM_POWER_STATUS sps = {};
    if (!GetSystemPowerStatus(&sps)) return false;
    return sps.ACLineStatus == 0;
}

static void WriteFileForced(const fs::path& path, const char* content) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (f) f << content;
}

void EnsureDefaultWallpapers(const std::wstring& dataDir) {
    fs::path root = fs::path(dataDir) / L"wallpapers";
    std::error_code ec;
    if (!fs::exists(root / L"study.hlsli", ec))
        WriteFileForced(root / L"study.hlsli", BuiltinWallpapers::kStudy);
    for (const auto& def : BuiltinWallpapers::kAllPacks) {
        fs::path packDir = root / def.id;
        fs::path iniPath = packDir / L"wallpaper.ini";
        fs::path hlslPath = packDir / L"shader.hlsl";

        bool needsWrite = !fs::exists(iniPath, ec) || !fs::exists(hlslPath, ec);
        if (!needsWrite) {
            int ver = GetPrivateProfileIntW(L"Wallpaper", L"schema_version", 1, iniPath.c_str());
            if (ver < def.version) needsWrite = true;
        }
        if (needsWrite) {
            WriteFileForced(iniPath, def.ini);
            WriteFileForced(hlslPath, def.hlsl);
        }
    }
}

Color3 Color3FromHex(const std::wstring& hex, Color3 fallback) {
    std::wstring s = hex;
    if (!s.empty() && s[0] == L'#') s.erase(0, 1);
    if (s.size() != 6) return fallback;
    unsigned int val = 0;
    if (swscanf_s(s.c_str(), L"%x", &val) != 1) return fallback;
    Color3 c;
    c.r = ((val >> 16) & 0xFF) / 255.0f;
    c.g = ((val >> 8) & 0xFF) / 255.0f;
    c.b = (val & 0xFF) / 255.0f;
    return c;
}

std::wstring Color3ToHex(Color3 c) {
    unsigned int r = static_cast<unsigned int>(std::round(Clamp01(c.r) * 255.0f));
    unsigned int g = static_cast<unsigned int>(std::round(Clamp01(c.g) * 255.0f));
    unsigned int b = static_cast<unsigned int>(std::round(Clamp01(c.b) * 255.0f));
    wchar_t buf[16] = {};
    swprintf_s(buf, L"#%02X%02X%02X", r, g, b);
    return buf;
}

COLORREF Color3ToCOLORREF(Color3 c) {
    BYTE r = static_cast<BYTE>(std::round(Clamp01(c.r) * 255.0f));
    BYTE g = static_cast<BYTE>(std::round(Clamp01(c.g) * 255.0f));
    BYTE b = static_cast<BYTE>(std::round(Clamp01(c.b) * 255.0f));
    return RGB(r, g, b);
}

Color3 Color3FromCOLORREF(COLORREF cr) {
    return {
        GetRValue(cr) / 255.0f,
        GetGValue(cr) / 255.0f,
        GetBValue(cr) / 255.0f
    };
}

static std::wstring ReadIniStr(const std::wstring& file, const std::wstring& section, const std::wstring& key, const std::wstring& def) {
    wchar_t buf[256] = {};
    GetPrivateProfileStringW(section.c_str(), key.c_str(), def.c_str(), buf, 256, file.c_str());
    return buf;
}

static float ReadIniFloat(const std::wstring& file, const std::wstring& section, const std::wstring& key, float def) {
    std::wstring s = ReadIniStr(file, section, key, L"");
    if (s.empty()) return def;
    try {
        return std::stof(s);
    } catch (...) {
        return def;
    }
}

static void WriteChangedValue(const wchar_t* section, const wchar_t* key, const wchar_t* value, const wchar_t* file) {
    wchar_t previous[256] = {};
    GetPrivateProfileStringW(section, key, L"", previous, 256, file);
    if (wcscmp(previous, value) != 0) WritePrivateProfileStringW(section, key, value, file);
}

static void WriteIniFloat(const std::wstring& file, const std::wstring& section, const std::wstring& key, float val) {
    wchar_t buf[32] = {};
    swprintf_s(buf, L"%.3f", val);
    WriteChangedValue(section.c_str(), key.c_str(), buf, file.c_str());
}

static void LoadParamsFromIni(const std::wstring& file, const std::wstring& section, WallpaperParams& p) {
    p.bgTop         = Color3FromHex(ReadIniStr(file, section, L"bg_top", L""), p.bgTop);
    p.bgBottom      = Color3FromHex(ReadIniStr(file, section, L"bg_bottom", L""), p.bgBottom);
    p.wavePrimary   = Color3FromHex(ReadIniStr(file, section, L"wave_primary", L""), p.wavePrimary);
    p.waveSecondary = Color3FromHex(ReadIniStr(file, section, L"wave_secondary", L""), p.waveSecondary);
    p.particleColor = Color3FromHex(ReadIniStr(file, section, L"particle_color", L""), p.particleColor);
    p.speed         = std::max(0.05f, std::min(2.5f, ReadIniFloat(file, section, L"speed", p.speed)));
    p.intensity     = std::max(0.20f, std::min(2.2f, ReadIniFloat(file, section, L"intensity", p.intensity)));
    p.particles     = std::max(0.00f, std::min(2.0f, ReadIniFloat(file, section, L"particles", p.particles)));
    p.angle         = std::max(-45.0f, std::min(45.0f, ReadIniFloat(file, section, L"angle", p.angle)));
    p.scale         = std::max(0.50f, std::min(2.2f, ReadIniFloat(file, section, L"scale", p.scale)));
    p.thickness     = std::max(0.40f, std::min(2.2f, ReadIniFloat(file, section, L"thickness", p.thickness)));
}

std::wstring ScenePath(int scene) {
    // Scene numbers match the shader constants. Slots 4-7 are procedural.
    static constexpr const wchar_t* names[] = {
        L"glass_garden.jpg",
        L"frutiger_metro.jpg",
        L"windows_7.jpg",
        L"windows_vista.jpg",
        L"",
        L"",
        L"",
        L"",
        L"sunflower_sky.jpg",
        L"lakeside.jpg",
        L"reef_portal.jpg",
        L"sailing_district.jpg",
        L"butterfly_lane.jpg",
        L"balloon_meadow.jpg",
        L"ocean_time.jpg",
        L"island_drive.jpg",
        L"living_planet.jpg",
        L"lily_breeze.jpg",
    };
    if (scene < 0 || static_cast<size_t>(scene) >= std::size(names) || !names[scene][0]) return {};
    return (fs::path(GetExeDir()) / L"assets" / L"scenes" / names[scene]).wstring();
}

static bool HasSceneImages(const std::wstring& id) {
    std::error_code ec;
    if (id == L"frutiger_aero") {
        for (int i = 0; i < kAeroCount; ++i) {
            if (!fs::is_regular_file(ScenePath(AeroSceneId(i)), ec)) return false;
        }
    }
    if (id == L"frutiger_metro") return fs::is_regular_file(ScenePath(1), ec);
    if (id == L"windows_7") return fs::is_regular_file(ScenePath(2), ec);
    if (id == L"windows_vista") return fs::is_regular_file(ScenePath(3), ec);
    return true;
}

static void ScanWallpaperRoot(const fs::path& root, std::unordered_set<std::wstring>& seenIds, std::vector<WallpaperPack>& packs) {
    std::error_code ec;
    if (!fs::exists(root, ec) || !fs::is_directory(root, ec)) return;

    for (const auto& entry : fs::directory_iterator(root, ec)) {
        if (!entry.is_directory()) continue;
        fs::path shader = entry.path() / L"shader.hlsl";
        if (!fs::exists(shader, ec)) continue;

        std::wstring id = entry.path().filename().wstring();
        // Ignore retired built-ins left behind by earlier installs.
        if (id == L"liquid_plasma" || id == L"ocean_caustics") continue;
        if (!HasSceneImages(id) || seenIds.count(id)) continue;
        seenIds.insert(id);

        WallpaperPack pack;
        pack.id = id;
        pack.shaderPath = shader.wstring();
        pack.configPath = (entry.path() / L"wallpaper.ini").wstring();

        if (fs::exists(pack.configPath, ec)) {
            pack.name = ReadIniStr(pack.configPath, L"Wallpaper", L"name", pack.id);
            pack.subtitle = ReadIniStr(pack.configPath, L"Wallpaper", L"subtitle", L"Custom HLSL Shader");
            LoadParamsFromIni(pack.configPath, L"Defaults", pack.defaults);
        } else {
            pack.name = pack.id;
            pack.subtitle = L"Custom HLSL Shader";
        }
        pack.current = pack.defaults;
        packs.push_back(std::move(pack));
    }
}

std::vector<WallpaperPack> DiscoverWallpapers(const std::wstring& exeDir, const std::wstring& dataDir) {
    std::vector<WallpaperPack> packs;
    std::unordered_set<std::wstring> seenIds;

    ScanWallpaperRoot(fs::path(dataDir) / L"wallpapers", seenIds, packs);
    if (exeDir != dataDir) {
        ScanWallpaperRoot(fs::path(exeDir) / L"wallpapers", seenIds, packs);
    }

    auto orderRank = [](const std::wstring& id) -> int {
        if (id == L"ps3_xmb_wave")   return 0;
        if (id == L"frutiger_aero") return 1;
        if (id == L"aurora_silk")    return 2;
        if (id == L"contour_drift") return 3;
        if (id == L"neon_horizon")   return 4;
        if (id == L"cosmic_nebula")  return 5;
        return 100;
    };

    std::sort(packs.begin(), packs.end(), [&](const WallpaperPack& a, const WallpaperPack& b) {
        int ra = orderRank(a.id), rb = orderRank(b.id);
        if (ra != rb) return ra < rb;
        return a.name < b.name;
    });

    return packs;
}

static std::wstring SettingsSection(const std::wstring& id) {
    // The redesigned packs use different slider meanings. Preserve the legacy values for older builds.
    const bool redesigned = id == L"aurora_silk" || id == L"cosmic_nebula" || id == L"neon_horizon";
    return (redesigned ? L"Pack_v3_" : L"Pack_") + id;
}

void LoadUserSettings(const std::wstring& dataDir, AppSettings& app, std::vector<WallpaperPack>& packs) {
    std::wstring ini = (fs::path(dataDir) / L"settings.ini").wstring();
    app.activeWallpaperId = ReadIniStr(ini, L"App", L"active_wallpaper", L"ps3_xmb_wave");
    app.aeroScene = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"App", L"aero_scene", 0, ini.c_str())), 0, kAeroCount - 1);
    app.aeroMinutes = std::clamp(static_cast<int>(GetPrivateProfileIntW(L"App", L"aero_minutes", 0, ini.c_str())), 0, 1440);
    app.targetFps = GetPrivateProfileIntW(L"App", L"target_fps", 60, ini.c_str());
    if (app.targetFps != 30 && app.targetFps != 60 && app.targetFps != 120) app.targetFps = 60;
    app.autoPause = GetPrivateProfileIntW(L"App", L"auto_pause", 1, ini.c_str()) != 0;
    app.pauseOnBattery = GetPrivateProfileIntW(L"App", L"pause_on_battery", 0, ini.c_str()) != 0;

    for (auto& pack : packs) {
        std::wstring section = SettingsSection(pack.id);
        LoadParamsFromIni(ini, section, pack.current);
    }
}

void SaveUserSettings(const std::wstring& dataDir, const AppSettings& app, const std::vector<WallpaperPack>& packs) {
    std::wstring ini = (fs::path(dataDir) / L"settings.ini").wstring();
    WriteChangedValue(L"App", L"active_wallpaper", app.activeWallpaperId.c_str(), ini.c_str());
    WriteChangedValue(L"App", L"aero_scene", std::to_wstring(app.aeroScene).c_str(), ini.c_str());
    WriteChangedValue(L"App", L"aero_minutes", std::to_wstring(app.aeroMinutes).c_str(), ini.c_str());
    WriteChangedValue(L"App", L"target_fps", std::to_wstring(app.targetFps).c_str(), ini.c_str());
    WriteChangedValue(L"App", L"auto_pause", app.autoPause ? L"1" : L"0", ini.c_str());
    WriteChangedValue(L"App", L"pause_on_battery", app.pauseOnBattery ? L"1" : L"0", ini.c_str());

    for (const auto& pack : packs) {
        if (pack.id != app.activeWallpaperId) continue;
        std::wstring section = SettingsSection(pack.id);
        WriteChangedValue(section.c_str(), L"bg_top", Color3ToHex(pack.current.bgTop).c_str(), ini.c_str());
        WriteChangedValue(section.c_str(), L"bg_bottom", Color3ToHex(pack.current.bgBottom).c_str(), ini.c_str());
        WriteChangedValue(section.c_str(), L"wave_primary", Color3ToHex(pack.current.wavePrimary).c_str(), ini.c_str());
        WriteChangedValue(section.c_str(), L"wave_secondary", Color3ToHex(pack.current.waveSecondary).c_str(), ini.c_str());
        WriteChangedValue(section.c_str(), L"particle_color", Color3ToHex(pack.current.particleColor).c_str(), ini.c_str());
        WriteIniFloat(ini, section, L"speed", pack.current.speed);
        WriteIniFloat(ini, section, L"intensity", pack.current.intensity);
        WriteIniFloat(ini, section, L"particles", pack.current.particles);
        WriteIniFloat(ini, section, L"angle", pack.current.angle);
        WriteIniFloat(ini, section, L"scale", pack.current.scale);
        WriteIniFloat(ini, section, L"thickness", pack.current.thickness);
    }
}

const std::vector<ColorPreset>& GetPS3Presets() {
    static const std::vector<ColorPreset> presets = {
        { L"PS3 Classic Blue",   {0.02f, 0.08f, 0.22f}, {0.07f, 0.27f, 0.56f}, {0.42f, 0.74f, 1.00f}, {0.16f, 0.45f, 0.88f}, {0.86f, 0.95f, 1.00f} },
        { L"PS3 Midnight",       {0.01f, 0.02f, 0.07f}, {0.05f, 0.10f, 0.24f}, {0.34f, 0.52f, 0.92f}, {0.12f, 0.22f, 0.54f}, {0.82f, 0.90f, 1.00f} },
        { L"PS3 Ruby Red",       {0.16f, 0.02f, 0.04f}, {0.46f, 0.06f, 0.12f}, {1.00f, 0.42f, 0.48f}, {0.76f, 0.14f, 0.22f}, {1.00f, 0.88f, 0.90f} },
        { L"PS3 Emerald",        {0.01f, 0.13f, 0.08f}, {0.04f, 0.36f, 0.22f}, {0.36f, 0.95f, 0.68f}, {0.10f, 0.62f, 0.38f}, {0.86f, 1.00f, 0.93f} },
        { L"PS3 Amethyst",       {0.09f, 0.03f, 0.18f}, {0.26f, 0.10f, 0.48f}, {0.76f, 0.52f, 1.00f}, {0.44f, 0.20f, 0.78f}, {0.95f, 0.88f, 1.00f} },
        { L"PS3 Golden Amber",   {0.16f, 0.08f, 0.01f}, {0.44f, 0.24f, 0.04f}, {1.00f, 0.78f, 0.36f}, {0.80f, 0.46f, 0.10f}, {1.00f, 0.95f, 0.82f} },
        { L"PS3 Ocean Teal",     {0.01f, 0.11f, 0.16f}, {0.03f, 0.34f, 0.44f}, {0.36f, 0.90f, 0.98f}, {0.10f, 0.58f, 0.72f}, {0.86f, 0.98f, 1.00f} },
        { L"PS3 Obsidian",       {0.04f, 0.04f, 0.05f}, {0.14f, 0.15f, 0.19f}, {0.74f, 0.78f, 0.86f}, {0.36f, 0.39f, 0.46f}, {0.95f, 0.97f, 1.00f} },
        { L"Cyberpunk Neon",     {0.06f, 0.02f, 0.16f}, {0.19f, 0.04f, 0.34f}, {1.00f, 0.22f, 0.62f}, {0.00f, 0.88f, 1.00f}, {1.00f, 0.88f, 0.98f} },
        { L"Sakura Sunset",      {0.16f, 0.05f, 0.14f}, {0.46f, 0.16f, 0.28f}, {1.00f, 0.62f, 0.76f}, {1.00f, 0.42f, 0.38f}, {1.00f, 0.93f, 0.96f} },
        { L"Solar Flare",        {0.14f, 0.03f, 0.01f}, {0.42f, 0.12f, 0.03f}, {1.00f, 0.64f, 0.16f}, {0.92f, 0.24f, 0.10f}, {1.00f, 0.94f, 0.78f} },
        { L"Arctic Frost",       {0.04f, 0.10f, 0.18f}, {0.14f, 0.28f, 0.44f}, {0.78f, 0.94f, 1.00f}, {0.38f, 0.68f, 0.92f}, {0.96f, 0.99f, 1.00f} },
    };
    return presets;
}
