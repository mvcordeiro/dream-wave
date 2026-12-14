# Changelog

All notable changes to DreamWave are documented in this file.

## [1.0.0] - 2026-12-14
### Added
- Pure C++20 + Win32 + Direct3D 11 live wallpaper engine (~8 MB idle RAM, < 1% CPU).
- Windows 10 (`WorkerW`) and Windows 11 24H2/25H2 (`Progman` + `WS_EX_LAYERED`) desktop attachment.
- 6 built-in procedural HLSL shaders: **PS3 XMB Wave**, **Ocean Caustics**, **Aurora Borealis**, **Liquid Silk Plasma**, **Synthwave Horizon**, and **Cosmic Nebula**.
- 12 curated color themes, 5 live RGB swatches, and 6 motion/geometry sliders (*Speed*, *Glow*, *Angle*, *Zoom*, *Thickness*, *Sparkles*).
- Modular zero-dependency UI design system (`ui/`) served on-demand in a guest app window with zero background RAM overhead when closed.
- Auto-pause when covered by maximized/fullscreen apps, when Windows is locked, or when running on battery.
- Standalone native Windows Install & Uninstall Wizard (`DreamWaveSetup.exe`) with Windows Installed Apps registration and no UAC prompt required.
