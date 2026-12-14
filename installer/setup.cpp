#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <tlhelp32.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "..\src\resource.h"

namespace fs = std::filesystem;

namespace {

constexpr int IDC_EDIT_DIR      = 4001;
constexpr int IDC_BTN_BROWSE    = 4002;
constexpr int IDC_CHK_STARTMENU = 4003;
constexpr int IDC_CHK_DESKTOP   = 4004;
constexpr int IDC_CHK_STARTUP   = 4005;
constexpr int IDC_CHK_LAUNCH    = 4006;
constexpr int IDC_BTN_PRIMARY   = 4007;
constexpr int IDC_BTN_CANCEL    = 4008;
constexpr int IDC_CHK_WIPE_DATA = 4009;

constexpr COLORREF COL_BG        = RGB(15, 15, 17);    // #0f0f11
constexpr COLORREF COL_CARD      = RGB(20, 20, 22);    // #141416
constexpr COLORREF COL_INPUT     = RGB(9, 9, 11);      // #09090b
constexpr COLORREF COL_BORDER    = RGB(38, 38, 42);    // 8% hairline
constexpr COLORREF COL_BORDER_HI = RGB(76, 76, 84);
constexpr COLORREF COL_TEXT      = RGB(237, 237, 237); // #ededed
constexpr COLORREF COL_MUTED     = RGB(161, 161, 166); // #a1a1a6
constexpr COLORREF COL_ACCENT    = RGB(250, 250, 250); // #fafafa off-white primary
constexpr COLORREF COL_ACCENT_HI = RGB(228, 228, 231);
constexpr COLORREF COL_PRIMARY_FG= RGB(9, 9, 11);
constexpr COLORREF COL_DANGER    = RGB(229, 72, 77);   // #e5484d toned semantic red
constexpr COLORREF COL_DANGER_HI = RGB(208, 58, 64);
constexpr COLORREF COL_BTN       = RGB(28, 28, 31);    // #1c1c1f
constexpr COLORREF COL_BTN_HI    = RGB(36, 36, 40);    // #242428

HFONT g_fontBody = nullptr;
HFONT g_fontBold = nullptr;
HFONT g_fontTitle = nullptr;
HFONT g_fontSmall = nullptr;
HBRUSH g_brushBg = nullptr;
HBRUSH g_brushCard = nullptr;
HBRUSH g_brushInput = nullptr;
HICON g_iconLarge = nullptr;

bool g_uninstallMode = false;
bool g_stepDone = false;
std::wstring g_installedExePath;
std::wstring g_detectedInstallDir;

bool g_optStartMenu = true;
bool g_optDesktop = true;
bool g_optStartup = true;
bool g_launchAfter = true;
bool g_wipeUserData = false;

std::wstring GetKnownFolder(REFKNOWNFOLDERID id) {
    wchar_t* path = nullptr;
    std::wstring out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &path)) && path) {
        out = path;
        CoTaskMemFree(path);
    }
    return out;
}

std::wstring ReadInstallDirFromRegistry() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DreamWave", 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return L"";
    }
    wchar_t buf[MAX_PATH] = {};
    DWORD size = sizeof(buf);
    std::wstring out;
    if (RegQueryValueExW(hKey, L"InstallLocation", nullptr, nullptr, reinterpret_cast<LPBYTE>(buf), &size) == ERROR_SUCCESS) {
        out = buf;
    }
    RegCloseKey(hKey);
    return out;
}

void StopRunningDreamWave() {
    HWND existing = FindWindowW(L"DreamWaveControlWnd", L"DreamWaveControl");
    if (existing) {
        PostMessageW(existing, WM_DESTROY, 0, 0);
        Sleep(350);
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"DreamWave.exe") == 0) {
                HANDLE hp = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
                if (hp) {
                    TerminateProcess(hp, 0);
                    WaitForSingleObject(hp, 1500);
                    CloseHandle(hp);
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

bool CreateShortcut(const fs::path& linkPath, const fs::path& targetPath, const std::wstring& args, const std::wstring& desc) {
    IShellLinkW* psl = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&psl));
    if (FAILED(hr) || !psl) return false;

    psl->SetPath(targetPath.c_str());
    if (!args.empty()) psl->SetArguments(args.c_str());
    psl->SetDescription(desc.c_str());
    psl->SetWorkingDirectory(targetPath.parent_path().c_str());
    psl->SetIconLocation(targetPath.c_str(), 0);

    IPersistFile* ppf = nullptr;
    hr = psl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&ppf));
    bool ok = false;
    if (SUCCEEDED(hr) && ppf) {
        std::error_code ec;
        fs::create_directories(linkPath.parent_path(), ec);
        ok = SUCCEEDED(ppf->Save(linkPath.c_str(), TRUE));
        ppf->Release();
    }
    psl->Release();
    return ok;
}

bool ExtractEmbeddedExe(const fs::path& destPath, DWORD& outSizeBytes, std::wstring& outErr) {
    HMODULE hMod = GetModuleHandleW(nullptr);
    HRSRC hRes = FindResourceW(hMod, MAKEINTRESOURCEW(IDR_EMBEDDED_EXE), RT_RCDATA);
    if (!hRes) {
        outErr = L"Embedded DreamWave binary not found in installer.";
        return false;
    }
    HGLOBAL hMem = LoadResource(hMod, hRes);
    DWORD size = SizeofResource(hMod, hRes);
    const void* data = hMem ? LockResource(hMem) : nullptr;
    if (!data || size == 0) {
        outErr = L"Failed to read embedded DreamWave binary.";
        return false;
    }

    std::error_code ec;
    fs::create_directories(destPath.parent_path(), ec);
    std::ofstream out(destPath, std::ios::binary | std::ios::trunc);
    if (!out) {
        outErr = L"Could not write to: " + destPath.wstring();
        return false;
    }
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    out.close();
    outSizeBytes = size;
    return out.good();
}

void RegisterInstalledApp(const fs::path& installDir, const fs::path& exePath, const fs::path& uninstallPath, DWORD exeBytes) {
    auto writeStr = [](HKEY hKey, const wchar_t* name, const std::wstring& val) {
        RegSetValueExW(hKey, name, 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(val.c_str()),
                       static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
    };

    // 1. Windows Settings -> Installed Apps / Programs & Features
    HKEY hUninst = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DreamWave",
                        0, nullptr, 0, KEY_WRITE, nullptr, &hUninst, nullptr) == ERROR_SUCCESS) {
        SYSTEMTIME st = {};
        GetLocalTime(&st);
        wchar_t dateBuf[16] = {};
        swprintf_s(dateBuf, L"%04d%02d%02d", st.wYear, st.wMonth, st.wDay);

        writeStr(hUninst, L"DisplayName", L"DreamWave");
        writeStr(hUninst, L"DisplayVersion", L"1.0.0");
        writeStr(hUninst, L"Publisher", L"DreamWave Open Source");
        writeStr(hUninst, L"InstallLocation", installDir.wstring());
        writeStr(hUninst, L"DisplayIcon", exePath.wstring() + L",0");
        writeStr(hUninst, L"InstallDate", dateBuf);
        writeStr(hUninst, L"UninstallString", L"\"" + uninstallPath.wstring() + L"\" --uninstall");
        writeStr(hUninst, L"QuietUninstallString", L"\"" + uninstallPath.wstring() + L"\" --uninstall --quiet");

        DWORD noModify = 1;
        DWORD estSizeKb = std::max<DWORD>(1200, (exeBytes * 2) / 1024 + 512);
        RegSetValueExW(hUninst, L"NoModify", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&noModify), sizeof(noModify));
        RegSetValueExW(hUninst, L"NoRepair", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&noModify), sizeof(noModify));
        RegSetValueExW(hUninst, L"EstimatedSize", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&estSizeKb), sizeof(estSizeKb));
        RegCloseKey(hUninst);
    }

    // 2. App Paths registration (enables Win+R -> "DreamWave" and Windows Search)
    HKEY hAppPath = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\DreamWave.exe",
                        0, nullptr, 0, KEY_WRITE, nullptr, &hAppPath, nullptr) == ERROR_SUCCESS) {
        writeStr(hAppPath, nullptr, exePath.wstring());
        writeStr(hAppPath, L"Path", installDir.wstring());
        RegCloseKey(hAppPath);
    }
}

void SetStartupRegistry(const fs::path& exePath, bool enable) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) != ERROR_SUCCESS) {
        return;
    }
    if (enable) {
        std::wstring val = L"\"" + exePath.wstring() + L"\"";
        RegSetValueExW(hKey, L"DreamWave", 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(val.c_str()),
                       static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(hKey, L"DreamWave");
    }
    RegCloseKey(hKey);
}

void PerformUninstall(const fs::path& installDir, bool wipeUserData) {
    StopRunningDreamWave();

    SetStartupRegistry(L"", false);
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DreamWave");
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\DreamWave.exe");

    std::error_code ec;
    fs::path desktop = GetKnownFolder(FOLDERID_Desktop);
    if (!desktop.empty()) fs::remove(desktop / L"DreamWave.lnk", ec);

    fs::path programs = GetKnownFolder(FOLDERID_Programs);
    if (!programs.empty()) fs::remove_all(programs / L"DreamWave", ec);

    if (!installDir.empty() && fs::exists(installDir, ec)) {
        fs::remove(installDir / L"DreamWave.exe", ec);
        if (wipeUserData) {
            fs::remove(installDir / L"settings.ini", ec);
            fs::remove_all(installDir / L"wallpapers", ec);
            fs::path localData = fs::path(GetKnownFolder(FOLDERID_LocalAppData)) / L"DreamWave";
            fs::remove_all(localData, ec);
        }

        // Schedule removal of Uninstall.exe (and folder if empty/wiped) after wizard closes
        wchar_t selfBuf[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, selfBuf, MAX_PATH);
        fs::path selfPath(selfBuf);
        if (wipeUserData) {
            std::wstring cmd = L"/c timeout /t 2 /nobreak >nul & rmdir /s /q \"" + installDir.wstring() + L"\"";
            ShellExecuteW(nullptr, L"open", L"cmd.exe", cmd.c_str(), nullptr, SW_HIDE);
        } else {
            std::wstring cmd = L"/c timeout /t 2 /nobreak >nul & del /f /q \"" + selfPath.wstring() + L"\" & rmdir \"" + installDir.wstring() + L"\" 2>nul";
            ShellExecuteW(nullptr, L"open", L"cmd.exe", cmd.c_str(), nullptr, SW_HIDE);
        }
    }
}

void DrawRoundedRect(HDC hdc, const RECT& rc, int radius, COLORREF fillCol, COLORREF borderCol) {
    HBRUSH br = CreateSolidBrush(fillCol);
    HPEN pen = CreatePen(PS_SOLID, 1, borderCol);
    HGDIOBJ oldBr = SelectObject(hdc, br);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);
}

std::wstring BrowseForFolder(HWND owner, const std::wstring& initialDir) {
    IFileDialog* pfd = nullptr;
    std::wstring result;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pfd))) && pfd) {
        DWORD opts = 0;
        pfd->GetOptions(&opts);
        pfd->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        pfd->SetTitle(L"Choose DreamWave Installation Folder");

        IShellItem* psi = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(initialDir.c_str(), nullptr, IID_PPV_ARGS(&psi))) && psi) {
            pfd->SetFolder(psi);
            psi->Release();
        }
        if (SUCCEEDED(pfd->Show(owner))) {
            IShellItem* chosen = nullptr;
            if (SUCCEEDED(pfd->GetResult(&chosen)) && chosen) {
                wchar_t* psz = nullptr;
                if (SUCCEEDED(chosen->GetDisplayName(SIGDN_FILESYSPATH, &psz)) && psz) {
                    result = psz;
                    CoTaskMemFree(psz);
                }
                chosen->Release();
            }
        }
        pfd->Release();
    }
    return result;
}

LRESULT CALLBACK SetupWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));

        g_brushBg = CreateSolidBrush(COL_BG);
        g_brushCard = CreateSolidBrush(COL_CARD);
        g_brushInput = CreateSolidBrush(COL_INPUT);
        g_fontBody = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_fontBold = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_fontTitle = CreateFontW(-22, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        g_fontSmall = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

        auto makeCtrl = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, HFONT font = nullptr) -> HWND {
            HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font ? font : g_fontBody), TRUE);
            return c;
        };

        if (g_uninstallMode) {
            makeCtrl(L"BUTTON", L"Also delete saved color settings & custom wallpapers", BS_OWNERDRAW | WS_TABSTOP, 32, 266, 430, 26, IDC_CHK_WIPE_DATA);
            makeCtrl(L"BUTTON", L"Cancel",    BS_OWNERDRAW | WS_TABSTOP, 246, 342, 108, 32, IDC_BTN_CANCEL, g_fontBold);
            makeCtrl(L"BUTTON", L"Uninstall", BS_OWNERDRAW | WS_TABSTOP, 364, 342, 114, 32, IDC_BTN_PRIMARY, g_fontBold);
        } else {
            std::wstring defaultDir = ReadInstallDirFromRegistry();
            if (defaultDir.empty()) {
                defaultDir = GetKnownFolder(FOLDERID_LocalAppData) + L"\\Programs\\DreamWave";
            }
            makeCtrl(L"EDIT", defaultDir.c_str(), WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, 32, 132, 344, 26, IDC_EDIT_DIR);
            makeCtrl(L"BUTTON", L"Browse...", BS_OWNERDRAW | WS_TABSTOP, 384, 132, 80, 26, IDC_BTN_BROWSE, g_fontSmall);

            makeCtrl(L"BUTTON", L"Create Start Menu app folder & shortcuts",     BS_OWNERDRAW | WS_TABSTOP, 32, 208, 432, 24, IDC_CHK_STARTMENU);
            makeCtrl(L"BUTTON", L"Create Desktop shortcut",                      BS_OWNERDRAW | WS_TABSTOP, 32, 236, 432, 24, IDC_CHK_DESKTOP);
            makeCtrl(L"BUTTON", L"Start DreamWave automatically with Windows",   BS_OWNERDRAW | WS_TABSTOP, 32, 264, 432, 24, IDC_CHK_STARTUP);
            makeCtrl(L"BUTTON", L"Launch DreamWave Studio after installation",   BS_OWNERDRAW | WS_TABSTOP, 32, 292, 432, 24, IDC_CHK_LAUNCH);

            makeCtrl(L"BUTTON", L"Cancel",  BS_OWNERDRAW | WS_TABSTOP, 256, 342, 102, 32, IDC_BTN_CANCEL, g_fontBold);
            makeCtrl(L"BUTTON", L"Install", BS_OWNERDRAW | WS_TABSTOP, 368, 342, 110, 32, IDC_BTN_PRIMARY, g_fontBold);
        }
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps = {};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc = {};
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_brushBg);

        if (g_iconLarge) {
            DrawIconEx(hdc, 22, 20, g_iconLarge, 48, 48, 0, nullptr, DI_NORMAL);
        }
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_fontTitle);
        SetTextColor(hdc, COL_TEXT);
        RECT titleRc = { 82, 20, 476, 48 };
        if (g_uninstallMode) {
            DrawTextW(hdc, g_stepDone ? L"DreamWave uninstalled" : L"Uninstall DreamWave", -1, &titleRc, DT_LEFT | DT_SINGLELINE);
        } else {
            DrawTextW(hdc, g_stepDone ? L"DreamWave installed" : L"DreamWave setup", -1, &titleRc, DT_LEFT | DT_SINGLELINE);
        }

        SelectObject(hdc, g_fontSmall);
        SetTextColor(hdc, COL_MUTED);
        RECT subRc = { 82, 48, 476, 68 };
        if (g_uninstallMode) {
            DrawTextW(hdc, g_stepDone
                ? L"DreamWave has been cleanly removed from your PC."
                : L"v1.0.0  \x2022  Remove application, shortcuts, and Windows integration", -1, &subRc, DT_LEFT | DT_SINGLELINE);
        } else {
            DrawTextW(hdc, g_stepDone
                ? L"v1.0.0 is installed as a Windows app. Click Finish to launch."
                : L"v1.0.0  \x2022  Ultra-Lean PS3 XMB Live Wallpaper Engine (Direct3D 11)", -1, &subRc, DT_LEFT | DT_SINGLELINE);
        }

        if (g_uninstallMode) {
            RECT card = { 18, 92, 478, 324 };
            DrawRoundedRect(hdc, card, 10, COL_CARD, COL_BORDER);
            if (!g_stepDone) {
                SelectObject(hdc, g_fontBold);
                SetTextColor(hdc, COL_TEXT);
                RECT l1 = { 32, 104, 450, 124 };
                DrawTextW(hdc, L"Uninstall summary", -1, &l1, DT_LEFT | DT_SINGLELINE);

                SelectObject(hdc, g_fontBody);
                SetTextColor(hdc, COL_TEXT);
                std::wstring msgText =
                    L"This wizard will stop DreamWave and remove it from:\r\n" +
                    g_detectedInstallDir + L"\r\n\r\n"
                    L"\x2022  Removes Start Menu folder, Desktop shortcut, and Startup entry\r\n"
                    L"\x2022  Removes DreamWave from Windows Settings \x2192 Installed Apps";
                RECT bodyRc = { 32, 132, 460, 254 };
                DrawTextW(hdc, msgText.c_str(), -1, &bodyRc, DT_LEFT | DT_WORDBREAK);
            } else {
                SelectObject(hdc, g_fontBody);
                SetTextColor(hdc, COL_TEXT);
                RECT msgRc = { 36, 126, 460, 290 };
                DrawTextW(hdc,
                    L"DreamWave has been successfully uninstalled.\r\n\r\n"
                    L"\x2022  Live wallpaper stopped and unregistered\r\n"
                    L"\x2022  Start Menu, Desktop, and Startup entries removed\r\n"
                    L"\x2022  Windows Installed Apps entry removed\r\n\r\n"
                    L"Click Finish to close this wizard.",
                    -1, &msgRc, DT_LEFT | DT_WORDBREAK);
            }
        } else if (!g_stepDone) {
            RECT card1 = { 18, 92, 478, 174 };
            DrawRoundedRect(hdc, card1, 10, COL_CARD, COL_BORDER);
            SelectObject(hdc, g_fontBold);
            SetTextColor(hdc, COL_TEXT);
            RECT l1 = { 32, 102, 420, 122 };
            DrawTextW(hdc, L"Install location", -1, &l1, DT_LEFT | DT_SINGLELINE);

            RECT card2 = { 18, 184, 478, 328 };
            DrawRoundedRect(hdc, card2, 10, COL_CARD, COL_BORDER);
            RECT l2 = { 32, 191, 350, 207 };
            DrawTextW(hdc, L"Options", -1, &l2, DT_LEFT | DT_SINGLELINE);
        } else {
            RECT card = { 18, 96, 478, 324 };
            DrawRoundedRect(hdc, card, 10, COL_CARD, COL_BORDER);
            SelectObject(hdc, g_fontBody);
            SetTextColor(hdc, COL_TEXT);
            RECT msgRc = { 36, 118, 460, 306 };
            DrawTextW(hdc,
                L"DreamWave has been installed as a Windows application!\r\n\r\n"
                L"\x2022  Find it in Start Menu, Windows Search, or the System Tray.\r\n"
                L"\x2022  Double-click the tray icon anytime for DreamWave Studio.\r\n"
                L"\x2022  6 animated shaders & 12 themes are ready out of the box.\r\n"
                L"\x2022  Uninstall anytime via Start Menu or Windows Installed Apps.",
                -1, &msgRc, DT_LEFT | DT_WORDBREAK);
        }

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CTLCOLOREDIT: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetTextColor(hdc, COL_TEXT);
        SetBkColor(hdc, COL_INPUT);
        return reinterpret_cast<INT_PTR>(g_brushInput);
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetTextColor(hdc, COL_TEXT);
        SetBkColor(hdc, COL_CARD);
        return reinterpret_cast<INT_PTR>(g_brushCard);
    }

    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        int id = static_cast<int>(dis->CtlID);
        RECT rc = dis->rcItem;

        // Custom high-contrast dark toggle switches
        if ((id >= IDC_CHK_STARTMENU && id <= IDC_CHK_LAUNCH) || id == IDC_CHK_WIPE_DATA) {
            bool on = (id == IDC_CHK_STARTMENU) ? g_optStartMenu
                    : (id == IDC_CHK_DESKTOP    ? g_optDesktop
                    : (id == IDC_CHK_STARTUP    ? g_optStartup
                    : (id == IDC_CHK_LAUNCH     ? g_launchAfter : g_wipeUserData)));

            COLORREF activeFill = (id == IDC_CHK_WIPE_DATA) ? COL_DANGER : COL_ACCENT;

            FillRect(dis->hDC, &rc, g_brushCard);
            int cy = (rc.top + rc.bottom) / 2;
            RECT track = { rc.left, cy - 9, rc.left + 34, cy + 9 };
            DrawRoundedRect(dis->hDC, track, 18, on ? activeFill : COL_INPUT, on ? activeFill : COL_BORDER_HI);

            int knobX = on ? (track.right - 9) : (track.left + 9);
            COLORREF knobCol = on ? (id == IDC_CHK_WIPE_DATA ? COL_TEXT : COL_PRIMARY_FG) : COL_MUTED;
            HBRUSH kb = CreateSolidBrush(knobCol);
            HPEN kp = CreatePen(PS_SOLID, 1, knobCol);
            HGDIOBJ ob = SelectObject(dis->hDC, kb);
            HGDIOBJ op = SelectObject(dis->hDC, kp);
            Ellipse(dis->hDC, knobX - 6, cy - 6, knobX + 6, cy + 6);
            SelectObject(dis->hDC, ob);
            SelectObject(dis->hDC, op);
            DeleteObject(kb);
            DeleteObject(kp);

            wchar_t txt[128] = {};
            GetWindowTextW(dis->hwndItem, txt, 128);
            SetBkMode(dis->hDC, TRANSPARENT);
            SelectObject(dis->hDC, g_fontBody);
            SetTextColor(dis->hDC, COL_TEXT);
            RECT tr = { rc.left + 44, rc.top, rc.right, rc.bottom };
            DrawTextW(dis->hDC, txt, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            return TRUE;
        }

        bool isPrimary = (id == IDC_BTN_PRIMARY);
        bool isDanger = isPrimary && g_uninstallMode && !g_stepDone;
        bool pressed = (dis->itemState & ODS_SELECTED) != 0;
        COLORREF fill = isDanger ? (pressed ? COL_DANGER_HI : COL_DANGER)
                      : (isPrimary ? (pressed ? COL_ACCENT_HI : COL_ACCENT) : (pressed ? COL_BTN_HI : COL_BTN));
        COLORREF border = isDanger ? COL_DANGER : (isPrimary ? COL_ACCENT : COL_BORDER);
        DrawRoundedRect(dis->hDC, rc, 8, fill, border);

        wchar_t text[64] = {};
        GetWindowTextW(dis->hwndItem, text, 64);
        SetBkMode(dis->hDC, TRANSPARENT);
        SetTextColor(dis->hDC, (isPrimary && !isDanger) ? COL_PRIMARY_FG : COL_TEXT);
        SelectObject(dis->hDC, id == IDC_BTN_BROWSE ? g_fontSmall : g_fontBold);
        DrawTextW(dis->hDC, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return TRUE;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if ((id >= IDC_CHK_STARTMENU && id <= IDC_CHK_LAUNCH) || id == IDC_CHK_WIPE_DATA) {
            if (id == IDC_CHK_STARTMENU) g_optStartMenu = !g_optStartMenu;
            else if (id == IDC_CHK_DESKTOP) g_optDesktop = !g_optDesktop;
            else if (id == IDC_CHK_STARTUP) g_optStartup = !g_optStartup;
            else if (id == IDC_CHK_LAUNCH)  g_launchAfter = !g_launchAfter;
            else if (id == IDC_CHK_WIPE_DATA) g_wipeUserData = !g_wipeUserData;
            InvalidateRect(GetDlgItem(hwnd, id), nullptr, FALSE);
            return 0;
        }

        if (id == IDC_BTN_BROWSE) {
            wchar_t cur[MAX_PATH] = {};
            GetDlgItemTextW(hwnd, IDC_EDIT_DIR, cur, MAX_PATH);
            std::wstring picked = BrowseForFolder(hwnd, cur);
            if (!picked.empty()) {
                fs::path p(picked);
                if (_wcsicmp(p.filename().c_str(), L"DreamWave") != 0) p /= L"DreamWave";
                SetDlgItemTextW(hwnd, IDC_EDIT_DIR, p.c_str());
            }
            return 0;
        }

        if (id == IDC_BTN_CANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }

        if (id == IDC_BTN_PRIMARY) {
            if (g_stepDone) {
                if (!g_uninstallMode && g_launchAfter && !g_installedExePath.empty()) {
                    ShellExecuteW(nullptr, L"open", g_installedExePath.c_str(), L"--settings", nullptr, SW_SHOWNORMAL);
                }
                DestroyWindow(hwnd);
                return 0;
            }

            if (g_uninstallMode) {
                PerformUninstall(g_detectedInstallDir, g_wipeUserData);
                g_stepDone = true;
                ShowWindow(GetDlgItem(hwnd, IDC_CHK_WIPE_DATA), SW_HIDE);
                ShowWindow(GetDlgItem(hwnd, IDC_BTN_CANCEL), SW_HIDE);
                SetDlgItemTextW(hwnd, IDC_BTN_PRIMARY, L"Finish");
                InvalidateRect(hwnd, nullptr, TRUE);
                return 0;
            }

            // Install flow
            wchar_t dirBuf[MAX_PATH] = {};
            GetDlgItemTextW(hwnd, IDC_EDIT_DIR, dirBuf, MAX_PATH);
            fs::path installDir = dirBuf;
            if (installDir.empty()) {
                MessageBoxW(hwnd, L"Please enter a valid installation folder.", L"DreamWave Setup", MB_OK | MB_ICONWARNING);
                return 0;
            }

            StopRunningDreamWave();

            fs::path exePath = installDir / L"DreamWave.exe";
            DWORD exeBytes = 0;
            std::wstring err;
            if (!ExtractEmbeddedExe(exePath, exeBytes, err)) {
                MessageBoxW(hwnd, err.c_str(), L"DreamWave Setup - Error", MB_OK | MB_ICONERROR);
                return 0;
            }

            wchar_t selfPath[MAX_PATH] = {};
            GetModuleFileNameW(nullptr, selfPath, MAX_PATH);
            fs::path uninstallPath = installDir / L"Uninstall.exe";
            std::error_code ec;
            fs::copy_file(selfPath, uninstallPath, fs::copy_options::overwrite_existing, ec);

            if (g_optStartMenu) {
                fs::path programs = GetKnownFolder(FOLDERID_Programs);
                if (!programs.empty()) {
                    CreateShortcut(programs / L"DreamWave" / L"DreamWave.lnk", exePath, L"", L"DreamWave Live Wallpaper");
                    CreateShortcut(programs / L"DreamWave" / L"DreamWave Studio.lnk", exePath, L"--settings", L"Customize DreamWave Wallpapers");
                    CreateShortcut(programs / L"DreamWave" / L"Uninstall DreamWave.lnk", uninstallPath, L"--uninstall", L"Uninstall DreamWave");
                }
            }
            if (g_optDesktop) {
                fs::path desktop = GetKnownFolder(FOLDERID_Desktop);
                if (!desktop.empty()) {
                    CreateShortcut(desktop / L"DreamWave.lnk", exePath, L"", L"DreamWave Live Wallpaper");
                }
            }

            SetStartupRegistry(exePath, g_optStartup);
            RegisterInstalledApp(installDir, exePath, uninstallPath, exeBytes);

            g_stepDone = true;
            g_installedExePath = exePath.wstring();

            int hideIds[] = { IDC_EDIT_DIR, IDC_BTN_BROWSE, IDC_CHK_STARTMENU, IDC_CHK_DESKTOP, IDC_CHK_STARTUP, IDC_CHK_LAUNCH, IDC_BTN_CANCEL };
            for (int cid : hideIds) ShowWindow(GetDlgItem(hwnd, cid), SW_HIDE);
            SetDlgItemTextW(hwnd, IDC_BTN_PRIMARY, L"Finish");
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
        }
        break;
    }

    case WM_DESTROY:
        if (g_fontBody) DeleteObject(g_fontBody);
        if (g_fontBold) DeleteObject(g_fontBold);
        if (g_fontTitle) DeleteObject(g_fontTitle);
        if (g_fontSmall) DeleteObject(g_fontSmall);
        if (g_brushBg) DeleteObject(g_brushBg);
        if (g_brushCard) DeleteObject(g_brushCard);
        if (g_brushInput) DeleteObject(g_brushInput);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    wchar_t selfBuf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, selfBuf, MAX_PATH);
    fs::path selfPath(selfBuf);

    const wchar_t* cmd = GetCommandLineW();
    bool hasUninstallFlag = (cmd && wcsstr(cmd, L"--uninstall") != nullptr);
    bool hasQuietFlag = (cmd && wcsstr(cmd, L"--quiet") != nullptr);
    bool isUninstallExe = (_wcsicmp(selfPath.filename().c_str(), L"Uninstall.exe") == 0);
    g_uninstallMode = hasUninstallFlag || isUninstallExe;

    if (g_uninstallMode) {
        g_detectedInstallDir = ReadInstallDirFromRegistry();
        if (g_detectedInstallDir.empty()) {
            g_detectedInstallDir = selfPath.parent_path().wstring();
        }
        if (hasQuietFlag) {
            PerformUninstall(g_detectedInstallDir, true);
            CoUninitialize();
            return 0;
        }
    }

    g_iconLarge = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
    HICON iconSm = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = SetupWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = g_iconLarge;
    wc.hIconSm = iconSm;
    wc.lpszClassName = L"DreamWaveSetupWnd";
    RegisterClassExW(&wc);

    RECT rc = { 0, 0, 496, 390 };
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&rc, style, FALSE, 0);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;

    HWND hwnd = CreateWindowExW(
        0, L"DreamWaveSetupWnd",
        g_uninstallMode ? L"Uninstall DreamWave" : L"DreamWave Setup",
        style, x, y, w, h, nullptr, nullptr, hInstance, nullptr
    );
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (g_iconLarge) DestroyIcon(g_iconLarge);
    if (iconSm) DestroyIcon(iconSm);
    CoUninitialize();
    return 0;
}
