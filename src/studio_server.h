#pragma once

#include <windows.h>
#include <string>

struct AppState;

constexpr UINT WM_STUDIO_SYNC = WM_APP + 2;

struct StudioSyncRequest {
    bool frame = false;
    std::string body;     // empty for GET /api/state
    std::string response; // filled by main thread
};

bool StartStudioServer(AppState& app);
void StopStudioServer();
void LaunchStudioUI(AppState& app);
void HandleStudioSyncOnMainThread(AppState& app, StudioSyncRequest* req);
