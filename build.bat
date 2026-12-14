@echo off
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo ERROR: Visual Studio Build Tools not found.
    exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    set "VSINSTALL=%%i"
)

if "%VSINSTALL%"=="" (
    echo ERROR: Could not locate MSVC C++ tools.
    exit /b 1
)

call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
    echo ERROR: Failed to initialize MSVC environment.
    exit /b 1
)

if not exist "build" mkdir "build"

echo [0/4] Bundling UI design system...
python scripts\bundle_wallpapers.py
if errorlevel 1 exit /b 1
python scripts\bundle_ui.py
if errorlevel 1 exit /b 1

echo [1/4] Compiling app resources...
rc /nologo /fo "build\app.res" src\resources.rc
if errorlevel 1 exit /b 1

echo [2/4] Building DreamWave.exe (Release, x64, Minimal Footprint)...
cl /nologo /std:c++20 /O2 /GL /Gy /EHsc /W4 /I"build" /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
    /Fo"build\\" ^
    src\main.cpp ^
    src\desktop_host.cpp ^
    src\renderer.cpp ^
    src\wallpaper.cpp ^
    src\tray_ui.cpp ^
    src\studio_server.cpp ^
    build\app.res ^
    /Fe"DreamWave.exe" ^
    /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS ^
    user32.lib gdi32.lib shell32.lib d3d11.lib dxgi.lib d3dcompiler.lib dwmapi.lib wtsapi32.lib advapi32.lib ole32.lib ws2_32.lib windowscodecs.lib
if errorlevel 1 exit /b 1

echo [3/4] Compiling installer resources (embedding DreamWave.exe)...
rc /nologo /fo "build\setup.res" installer\setup.rc
if errorlevel 1 exit /b 1

echo [4/4] Building DreamWaveSetup.exe (Standalone Windows Install Wizard)...
cl /nologo /std:c++20 /O2 /GL /Gy /EHsc /W4 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
    /Fo"build\\" ^
    installer\setup.cpp ^
    build\setup.res ^
    /Fe"DreamWaveSetup.exe" ^
    /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS ^
    user32.lib gdi32.lib shell32.lib comctl32.lib dwmapi.lib advapi32.lib ole32.lib uuid.lib
if errorlevel 1 exit /b 1

echo.
echo Build SUCCEEDED:
echo   - DreamWave.exe       (Portable App)
echo   - DreamWaveSetup.exe  (Windows Install Wizard)
endlocal
