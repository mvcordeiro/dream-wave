# Contributing to DreamWave

Thanks for your interest in contributing to DreamWave!

## Ways to Contribute
- **New HLSL wallpaper packs:** Add a folder under `wallpapers/<pack_id>/` with `wallpaper.ini` and `shader.hlsl` following the shared `cbuffer WallpaperParams : register(b0)` contract.
- **Engine & Windows compatibility:** Improve Direct3D 11 efficiency, multi-monitor handling, or Windows desktop compositor support in `src/`.
- **UI design system:** Extend or refine tokens and primitives in `ui/` (`tokens.css`, `components.css`, `components.js`).

## Local Development
1. Install **Visual Studio 2022** (or Build Tools with the *Desktop development with C++* workload) and **Python 3**.
2. Clone the repo and run `build.bat` from the repository root.
3. Run `.\DreamWave.exe --preview --settings` to test changes in a resizable preview window without touching your desktop wallpaper.

## Pull Request Checklist
- `build.bat` completes with **0 errors and 0 warnings** under `/W4`.
- All `.hlsl` shaders compile cleanly with `ps_5_0` (`d3dcompiler_47.dll`).
- UI changes reuse `ui/tokens.css` and `ui/components.js` primitives rather than inline hardcoded styles.
- Keep commits focused and describe what changed and how you verified it.
