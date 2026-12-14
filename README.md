<p align="center">
  <img src="assets/logo.png" alt="DreamWave Logo" width="112" height="112" />
</p>

<h1 align="center">DreamWave</h1>

<p align="center">
  PS3 XMB-inspired live wallpaper engine for Windows. Pure C++20, Win32, and Direct3D 11.<br/>
  <strong>~8 MB RAM</strong> &bull; <strong>&lt; 1% CPU</strong> &bull; <strong>Auto-pause on fullscreen &amp; battery</strong> &bull; <strong>Drop-in HLSL shaders</strong>
</p>

<p align="center">
  <a href="https://github.com/mvcordeiro/dream-wave/releases/latest"><img src="https://img.shields.io/github/v/release/mvcordeiro/dream-wave?style=flat-square&color=18181b" alt="Latest Release" /></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-18181b?style=flat-square" alt="MIT License" /></a>
  <img src="https://img.shields.io/badge/platform-Windows%2010%20%2F%2011-18181b?style=flat-square" alt="Windows 10 / 11" />
  <img src="https://img.shields.io/badge/renderer-Direct3D%2011%20%2F%20HLSL-18181b?style=flat-square" alt="Direct3D 11" />
</p>

---

## Visuals

<table>
  <tr>
    <td width="50%">
      <img src="assets/screenshots/studio-ps3-wave.png" alt="PS3 XMB Wave in DreamWave Studio" />
      <p align="center"><sub><b>PS3 XMB Wave</b> — flowing silk ribbons &amp; bokeh dust</sub></p>
    </td>
    <td width="50%">
      <img src="assets/screenshots/studio-aurora.png" alt="Aurora Borealis in DreamWave Studio" />
      <p align="center"><sub><b>Aurora Borealis</b> — polar curtains &amp; starry night sky</sub></p>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <img src="assets/screenshots/studio-synthwave.png" alt="Synthwave Horizon in DreamWave Studio" />
      <p align="center"><sub><b>Synthwave Horizon</b> — glowing perspective grid &amp; retro sun</sub></p>
    </td>
    <td width="50%">
      <img src="assets/screenshots/studio-caustics.png" alt="Ocean Caustics in DreamWave Studio" />
      <p align="center"><sub><b>Ocean Caustics</b> — sunlit underwater rays &amp; rising bubbles</sub></p>
    </td>
  </tr>
</table>

---

## For Users — Install & Use

### Install (Recommended)
1. Download **`DreamWaveSetup.exe`** from [Releases](https://github.com/mvcordeiro/dream-wave/releases/latest).
2. Run the wizard. No administrator rights are required; it installs to `%LOCALAPPDATA%\Programs\DreamWave`, adds Start Menu/Desktop shortcuts, and registers in **Windows Settings → Apps → Installed Apps**.
3. Left-click the wave icon in your **System Tray** anytime to open **DreamWave Studio** (customize colors, 12 themes, 6 motion/geometry sliders, FPS cap, and startup). Right-click for quick actions.

### Portable
Download **`DreamWave.exe`** and run it from any folder. Default shaders extract automatically on first launch.

### Footprint & Power
- **Idle wallpaper engine:** `~8 MB` RAM, `< 1%` CPU (pure Win32 + Direct3D 11).
- **On-demand Studio UI:** Opens in a lightweight guest app window and exits completely on close (`0 MB` background overhead).
- **Auto-pause:** Drops to `0%` GPU when a maximized/fullscreen app covers the desktop, when Windows locks, or when running on battery (optional).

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

Every pixel shader receives the shared 16-byte-aligned constant buffer:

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
  preview.js           # Real-time Canvas2D shader preview loop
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
