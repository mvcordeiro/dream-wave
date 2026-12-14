#include "studio_server.h"
#include "studio_assets.h"
#include "tray_ui.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <shellapi.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>

namespace fs = std::filesystem;

namespace {

std::atomic<bool> g_running{ false };
SOCKET g_listenSock = INVALID_SOCKET;
unsigned short g_port = 0;
std::thread g_serverThread;
AppState* g_serverApp = nullptr;

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

std::string JsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') continue;
        else out += c;
    }
    return out;
}

std::string UrlDecode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') {
            out += ' ';
        } else if (s[i] == '%' && i + 2 < s.size()) {
            unsigned int val = 0;
            if (sscanf_s(s.c_str() + i + 1, "%2x", &val) == 1) {
                out += static_cast<char>(val);
                i += 2;
            }
        } else {
            out += s[i];
        }
    }
    return out;
}

std::unordered_map<std::string, std::string> ParseForm(const std::string& body) {
    std::unordered_map<std::string, std::string> kv;
    size_t start = 0;
    while (start < body.size()) {
        size_t amp = body.find('&', start);
        if (amp == std::string::npos) amp = body.size();
        size_t eq = body.find('=', start);
        if (eq != std::string::npos && eq < amp) {
            kv[UrlDecode(body.substr(start, eq - start))] = UrlDecode(body.substr(eq + 1, amp - eq - 1));
        }
        start = amp + 1;
    }
    return kv;
}

std::string BuildStateJson(AppState& app) {
    std::ostringstream os;
    WallpaperPack* active = app.ActivePack();
    WallpaperParams p = active ? active->current : WallpaperParams{};

    os << "{";
    os << "\"aeroScene\":" << app.settings.aeroScene << ",";
    os << "\"aeroMinutes\":" << app.settings.aeroMinutes << ",";
    os << "\"activeIndex\":" << app.activeIndex << ",";
    os << "\"bgTop\":\"" << WideToUtf8(Color3ToHex(p.bgTop)) << "\",";
    os << "\"bgBottom\":\"" << WideToUtf8(Color3ToHex(p.bgBottom)) << "\",";
    os << "\"wave1\":\"" << WideToUtf8(Color3ToHex(p.wavePrimary)) << "\",";
    os << "\"wave2\":\"" << WideToUtf8(Color3ToHex(p.waveSecondary)) << "\",";
    os << "\"particle\":\"" << WideToUtf8(Color3ToHex(p.particleColor)) << "\",";
    os << "\"speed\":" << p.speed << ",";
    os << "\"intensity\":" << p.intensity << ",";
    os << "\"angle\":" << p.angle << ",";
    os << "\"scale\":" << p.scale << ",";
    os << "\"thickness\":" << p.thickness << ",";
    os << "\"particles\":" << p.particles << ",";
    os << "\"fps\":" << app.settings.targetFps << ",";
    os << "\"autoPause\":" << (app.settings.autoPause ? "true" : "false") << ",";
    os << "\"pauseBattery\":" << (app.settings.pauseOnBattery ? "true" : "false") << ",";
    os << "\"startup\":" << (IsStartupEnabled() ? "true" : "false") << ",";
    os << "\"paused\":" << (app.manualPaused ? "true" : "false") << ",";
    os << "\"packs\":[";
    for (size_t i = 0; i < app.packs.size(); ++i) {
        if (i > 0) os << ",";
        const auto& pk = app.packs[i];
        os << "{";
        os << "\"id\":\"" << JsonEscape(WideToUtf8(pk.id)) << "\",";
        os << "\"name\":\"" << JsonEscape(WideToUtf8(pk.name)) << "\",";
        os << "\"sub\":\"" << JsonEscape(WideToUtf8(pk.subtitle)) << "\",";
        os << "\"bgTop\":\"" << WideToUtf8(Color3ToHex(pk.defaults.bgTop)) << "\",";
        os << "\"bgBottom\":\"" << WideToUtf8(Color3ToHex(pk.defaults.bgBottom)) << "\",";
        os << "\"wave1\":\"" << WideToUtf8(Color3ToHex(pk.defaults.wavePrimary)) << "\"";
        os << "}";
    }
    os << "]}";
    return os.str();
}

void SendHttpResponse(SOCKET client, const char* status, const char* contentType, const std::string& body) {
    std::ostringstream hdr;
    hdr << "HTTP/1.1 " << status << "\r\n"
        << "Content-Type: " << contentType << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Cache-Control: no-store\r\n"
        << "Connection: close\r\n\r\n";
    std::string h = hdr.str();
    send(client, h.data(), static_cast<int>(h.size()), 0);
    size_t offset = 0;
    while (offset < body.size()) {
        int sent = send(client, body.data() + offset, static_cast<int>(body.size() - offset), 0);
        if (sent <= 0) break;
        offset += sent;
    }
}

void HandleClient(SOCKET client) {
    DWORD timeout = 2000;
    setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));

    setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    std::string req;
    char buf[4096];
    int n = recv(client, buf, sizeof(buf), 0);
    if (n <= 0) { closesocket(client); return; }
    req.append(buf, n);

    size_t hdrEnd = req.find("\r\n\r\n");
    if (hdrEnd == std::string::npos) { closesocket(client); return; }

    size_t clPos = req.find("Content-Length:");
    if (clPos == std::string::npos) clPos = req.find("content-length:");
    size_t contentLen = 0;
    if (clPos != std::string::npos && clPos < hdrEnd) {
        contentLen = static_cast<size_t>(std::strtoul(req.c_str() + clPos + 15, nullptr, 10));
    }
    while (req.size() < hdrEnd + 4 + contentLen) {
        n = recv(client, buf, sizeof(buf), 0);
        if (n <= 0) break;
        req.append(buf, n);
    }

    std::string firstLine = req.substr(0, req.find("\r\n"));
    std::string body = (req.size() > hdrEnd + 4) ? req.substr(hdrEnd + 4, contentLen) : "";

    // Extract request path from "METHOD /path HTTP/1.1"
    std::string reqPath;
    size_t sp1 = firstLine.find(' ');
    if (sp1 != std::string::npos) {
        size_t sp2 = firstLine.find(' ', sp1 + 1);
        reqPath = (sp2 != std::string::npos) ? firstLine.substr(sp1 + 1, sp2 - sp1 - 1) : firstLine.substr(sp1 + 1);
        size_t q = reqPath.find('?');
        if (q != std::string::npos) reqPath.resize(q);
    }

    if (firstLine.rfind("GET ", 0) == 0) {
        if ((reqPath == "/api/state" || reqPath == "/api/frame") && g_serverApp && g_serverApp->controlHwnd) {
            StudioSyncRequest sr;
            sr.frame = reqPath == "/api/frame";
            SendMessageW(g_serverApp->controlHwnd, WM_STUDIO_SYNC, 0, reinterpret_cast<LPARAM>(&sr));
            SendHttpResponse(client, "200 OK", sr.frame ? "application/octet-stream" : "application/json", sr.response);
            closesocket(client);
            return;
        }
        for (const auto& route : StudioAssets::kRoutes) {
            if (reqPath == route.path) {
                SendHttpResponse(client, "200 OK", route.contentType, std::string(route.data, route.size));
                closesocket(client);
                return;
            }
        }
        SendHttpResponse(client, "404 Not Found", "text/plain", "Not found");
    } else if (firstLine.rfind("POST ", 0) == 0 && reqPath == "/api/update" && g_serverApp && g_serverApp->controlHwnd) {
        StudioSyncRequest sr;
        sr.body = body;
        SendMessageW(g_serverApp->controlHwnd, WM_STUDIO_SYNC, 1, reinterpret_cast<LPARAM>(&sr));
        SendHttpResponse(client, "200 OK", "application/json", sr.response);
    } else {
        SendHttpResponse(client, "404 Not Found", "text/plain", "Not found");
    }

    closesocket(client);
}

void ServerLoop() {
    while (g_running.load()) {
        SOCKET client = accept(g_listenSock, nullptr, nullptr);
        if (client == INVALID_SOCKET) {
            if (!g_running.load()) break;
            continue;
        }
        HandleClient(client);
    }
}

std::wstring FindEdgeExe() {
    const wchar_t* candidates[] = {
        L"C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe",
        L"C:\\Program Files\\Microsoft\\Edge\\Application\\msedge.exe",
    };
    for (const auto* path : candidates) {
        if (fs::exists(path)) return path;
    }
    return L"";
}

} // namespace

bool StartStudioServer(AppState& app) {
    if (g_running.load() && g_port != 0) return true;

    WSADATA wsa = {};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;

    g_listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_listenSock == INVALID_SOCKET) return false;

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0; // ephemeral localhost port

    if (bind(g_listenSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        closesocket(g_listenSock);
        g_listenSock = INVALID_SOCKET;
        return false;
    }

    int addrLen = sizeof(addr);
    getsockname(g_listenSock, reinterpret_cast<sockaddr*>(&addr), &addrLen);
    g_port = ntohs(addr.sin_port);

    if (listen(g_listenSock, 8) == SOCKET_ERROR) {
        closesocket(g_listenSock);
        g_listenSock = INVALID_SOCKET;
        g_port = 0;
        return false;
    }

    g_serverApp = &app;
    g_running.store(true);
    g_serverThread = std::thread(ServerLoop);
    return true;
}

void StopStudioServer() {
    if (!g_running.exchange(false)) return;
    if (g_listenSock != INVALID_SOCKET) {
        closesocket(g_listenSock);
        g_listenSock = INVALID_SOCKET;
    }
    if (g_serverThread.joinable()) {
        // A final frame request may be waiting on SendMessage while the UI thread exits.
        HANDLE thread = g_serverThread.native_handle();
        while (MsgWaitForMultipleObjects(1, &thread, FALSE, INFINITE, QS_SENDMESSAGE) == WAIT_OBJECT_0 + 1) {
            MSG msg{};
            PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
        }
        g_serverThread.join();
    }
    g_port = 0;
    WSACleanup();
}

void LaunchStudioUI(AppState& app) {
    if (!StartStudioServer(app) || g_port == 0) return;

    std::wstring url = L"http://127.0.0.1:" + std::to_wstring(g_port) + L"/";
    std::wstring edge = FindEdgeExe();

    if (!edge.empty()) {
        std::wstring args = L"--app=" + url +
                            L" --guest" +
                            L" --window-size=1180,740" +
                            L" --no-first-run --no-default-browser-check" +
                            L" --disable-features=Translate,msEdgeSidebarV2,msEdgeAccountConsistency,msEdgeSync";
        ShellExecuteW(nullptr, L"open", edge.c_str(), args.c_str(), nullptr, SW_SHOWNORMAL);
    } else {
        ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

void HandleStudioSyncOnMainThread(AppState& app, StudioSyncRequest* req) {
    if (!req) return;
    if (req->frame && app.ActivePack()) {
        app.lastStudioFrame = GetTickCount64();
        if (app.renderer.StudioFrame(app.animationTime, app.ActivePack()->current, req->response))
            req->response.push_back(static_cast<char>(app.settings.aeroScene));
        return;
    }
    if (!req->body.empty()) {
        auto kv = ParseForm(req->body);
        bool saveNeeded = false;

        if (kv.count("wp")) {
            int idx = std::atoi(kv["wp"].c_str());
            if (idx >= 0 && static_cast<size_t>(idx) < app.packs.size()) {
                SwitchWallpaper(app, static_cast<size_t>(idx));
            }
        }

        WallpaperPack* pack = app.ActivePack();
        if (pack && pack->id == L"frutiger_aero") {
            if (kv.count("aeroScene")) {
                saveNeeded = SelectAeroScene(app, std::atoi(kv["aeroScene"].c_str()));
            }
            if (kv.count("aeroMinutes")) {
                int minutes = std::atoi(kv["aeroMinutes"].c_str());
                if (minutes >= 0 && minutes <= 1440) {
                    app.settings.aeroMinutes = minutes;
                    app.aeroStart = GetTickCount64();
                    saveNeeded = true;
                }
            }
        }
        if (pack) {
            if (kv.count("bgTop"))    { pack->current.bgTop = Color3FromHex(Utf8ToWide(kv["bgTop"]), pack->current.bgTop); saveNeeded = true; }
            if (kv.count("bgBottom")) { pack->current.bgBottom = Color3FromHex(Utf8ToWide(kv["bgBottom"]), pack->current.bgBottom); saveNeeded = true; }
            if (kv.count("wave1"))    { pack->current.wavePrimary = Color3FromHex(Utf8ToWide(kv["wave1"]), pack->current.wavePrimary); saveNeeded = true; }
            if (kv.count("wave2"))    { pack->current.waveSecondary = Color3FromHex(Utf8ToWide(kv["wave2"]), pack->current.waveSecondary); saveNeeded = true; }
            if (kv.count("particle")) { pack->current.particleColor = Color3FromHex(Utf8ToWide(kv["particle"]), pack->current.particleColor); saveNeeded = true; }
            if (kv.count("speed"))     { pack->current.speed = std::stof(kv["speed"]); saveNeeded = true; }
            if (kv.count("intensity")) { pack->current.intensity = std::stof(kv["intensity"]); saveNeeded = true; }
            if (kv.count("angle"))     { pack->current.angle = std::stof(kv["angle"]); saveNeeded = true; }
            if (kv.count("scale"))     { pack->current.scale = std::stof(kv["scale"]); saveNeeded = true; }
            if (kv.count("thickness")) { pack->current.thickness = std::stof(kv["thickness"]); saveNeeded = true; }
            if (kv.count("particles")) { pack->current.particles = std::stof(kv["particles"]); saveNeeded = true; }
        }

        if (kv.count("fps")) {
            int f = std::atoi(kv["fps"].c_str());
            if (f == 30 || f == 60 || f == 120) { app.settings.targetFps = f; saveNeeded = true; }
        }
        if (kv.count("autoPause")) {
            app.settings.autoPause = (kv["autoPause"] == "1");
            if (!app.settings.autoPause) app.autoPaused = false;
            saveNeeded = true;
        }
        if (kv.count("pauseBattery")) {
            app.settings.pauseOnBattery = (kv["pauseBattery"] == "1");
            if (!app.settings.pauseOnBattery) app.batteryPaused = false;
            saveNeeded = true;
        }
        if (kv.count("startup")) {
            SetStartupEnabled(kv["startup"] == "1");
        }
        if (kv.count("paused")) {
            app.manualPaused = (kv["paused"] == "1");
        }

        if (kv.count("action")) {
            const std::string& a = kv["action"];
            if (a == "reset" && pack) {
                pack->current = pack->defaults;
                saveNeeded = true;
            } else if (a == "reload") {
                ReloadCurrentShader(app, true);
            } else if (a == "rescan") {
                RescanWallpapers(app);
            } else if (a == "folder") {
                std::wstring folder = app.dataDir + L"\\wallpapers";
                ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
        }

        if (saveNeeded) {
            SaveUserSettings(app.dataDir, app.settings, app.packs);
        }
    }

    req->response = BuildStateJson(app);
}
