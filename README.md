<p align="center">
  <img src="assets/logo.png" alt="DreamWave Logo" width="112" height="112" />
</p>

<h1 align="center">DreamWave</h1>

<p align="center">
  PS3 XMB-inspired live wallpaper engine for Windows. Pure C++20, Win32, and Direct3D 11.<br/>
  <strong>5 built-in wallpapers and 14 optional scenes</strong> &bull; <strong>Auto-pause on fullscreen &amp; battery</strong> &bull; <strong>Drop-in HLSL shaders</strong>
</p>

<p align="center">
  <a href="https://github.com/mvcordeiro/dream-wave/releases/latest"><img src="https://img.shields.io/github/v/release/mvcordeiro/dream-wave?style=flat-square&color=18181b" alt="Latest Release" /></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-18181b?style=flat-square" alt="MIT License" /></a>
  <img src="https://img.shields.io/badge/platform-Windows%2010%20%2F%2011-18181b?style=flat-square" alt="Windows 10 / 11" />
  <img src="https://img.shields.io/badge/renderer-Direct3D%2011%20%2F%20HLSL-18181b?style=flat-square" alt="Direct3D 11" />
</p>

---

## Wallpapers in v1.1.0

![DreamWave Studio showing PS3 XMB Wave](assets/screenshots/studio-ps3-wave.png)

**Play immediately** with PS3 XMB Wave, Contour Drift, Aurora Borealis, Cosmic Nebula and Synthwave Horizon. The three redesigned wallpapers and Contour Drift use the desktop Direct3D shader for their Studio previews. PS3 XMB Wave retains its original controls. Liquid Silk Plasma and Ocean Caustics have been retired.

**Add your own JPEGs** to unlock Frutiger Metro, Windows 7, Windows Vista and Frutiger Aero. The app reads artwork locally. See the [file names and setup instructions](assets/scenes/README.md).

**Frutiger Aero** groups 11 scenes under one card. Pick a scene or enable **Rotate scenes** and choose an interval of 1–1,440 minutes. The scenes share speed, brightness, saturation, contrast and zoom settings.

---

## For Users — Install & Use

### Install (Recommended)
1. Download **`DreamWaveSetup.exe`** from [Releases](https://github.com/mvcordeiro/dream-wave/releases/latest).
2. Run the wizard. No administrator rights are required; it installs to `%LOCALAPPDATA%\Programs\DreamWave`, adds Start Menu/Desktop shortcuts, and registers in **Windows Settings → Apps → Installed Apps**.
3. Left-click the wave icon in your **System Tray** anytime to open **DreamWave Studio**. Right-click for quick actions.

### Portable
Download **`DreamWave.exe`** and run it from any folder. Default shaders extract automatically on first launch.

### Footprint & Power
- **Rendering:** Direct3D 11 renders the selected scene. Image-based packs load one background texture at a time.
- **On-demand Studio UI:** Opens in a lightweight guest app window and exits completely on close (`0 MB` background overhead).
- **Auto-pause:** Pauses desktop rendering when a maximized/fullscreen app covers the desktop, when Windows locks, or when running on battery (optional).

> **Note on Windows SmartScreen:** Release binaries are currently unsigned open-source builds. If Windows shows *"Windows protected your PC"*, click **More info → Run anyway**, verify against `SHA256SUMS.txt`, or build locally with `build.bat`.

---

## For Builders — Extend & Build on Top

### 1. Drop-In HLSL Wallpaper Packs (No Rebuild Needed)
Every folder inside `wallpapers/` containing `shader.hlsl` is discovered automatically:

```text
wallpapers/
└── my_shader/
    ├── wallpaper.ini   # Display name, subtitle, default colors & sliders
    └── shader.hlsl     # HLSL ps_5_0 pixel shader exporting PSMain
```

The built-in image packs extend the buffer with crop and scene data in `wallpapers/study.hlsli`. Every pixel shader receives the shared 16-byte-aligned constant buffer:

```hlsl
cbuffer WallpaperParams : register(b0) {
    float2 uResolution;
    float  uTime;
    float  uSpeed;
    float4 uBgTop;        // rgb = bgTop,         a = intensity
    float4 uBgBottom;     // rgb = bgBottom,      a = particleDensity
    float4 uWavePrimary;  // rgb = wavePrimary,   a = angle (radians)
    float4 uWaveSecondary;// rgb = waveSecondary, a = zoom/scale
    float4 uParticleColor;// rgb = particleColor, a = thickness
};
```

Edit `shader.hlsl` and click **Reload shader** in DreamWave Studio for instant live hot-reload.

### 2. Project Architecture
```text
src/
  main.cpp             # Message loop, frame pacing, auto-pause & session lock
  desktop_host.cpp     # Win10 WorkerW & Win11 24H2/25H2 Progman attachment
  renderer.cpp         # Direct3D 11 device, fullscreen triangle VS, runtime HLSL compile
  wallpaper.cpp        # Pack discovery, INI persistence, v2 schema upgrades, startup key
  studio_server.cpp    # Loopback 127.0.0.1 HTTP + JSON sync API
ui/
  tokens.css           # Design tokens (graphite ramp, 4px spacing, radii, typography)
  components.css       # Reusable responsive component styles
  components.js        # Zero-dependency UI primitives (Button, Slider, Switch, Swatch, etc.)
  preview.js           # Native shader frames and PS3 Canvas2D preview
  app.js               # Editorial Studio screen composed from primitives
installer/
  setup.cpp            # Native Win32 Install & Uninstall Wizard (embeds DreamWave.exe)
scripts/
  bundle_ui.py         # Bundles ui/* and favicon.ico into build/studio_assets.h
```

### 3. Build from Source (Windows x64)
Requires **Visual Studio 2022** (or **Build Tools** with the C++ Desktop workload) and **Python 3**:

```bat
build.bat
```

Outputs `DreamWave.exe` (portable) and `DreamWaveSetup.exe` (standalone installer + uninstaller).

---

## Contributing & License

Contributions—especially new HLSL wallpaper packs, shader optimizations, and UI improvements—are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md), [SECURITY.md](SECURITY.md), and [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md).

Released under the [MIT License](LICENSE).
