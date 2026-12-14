import {
  el, Button, StatusIndicator, SegmentedControl,
  SliderControl, SwitchRow, ColorSwatch, ThemeChip,
  WallpaperCard, Section
} from './components.js';
import { createPreviewLoop } from './preview.js';

const THEMES = [
  { name: 'PS3 Classic',  bgTop: '#051438', bgBottom: '#12458F', wave1: '#6BC0FF', wave2: '#2973E0', particle: '#DCF2FF' },
  { name: 'Midnight',     bgTop: '#030512', bgBottom: '#0D1A3D', wave1: '#5785EB', wave2: '#1F388A', particle: '#D1E0FF' },
  { name: 'Ruby',         bgTop: '#29050A', bgBottom: '#750F1F', wave1: '#FF6B7A', wave2: '#C22438', particle: '#FFE0E5' },
  { name: 'Emerald',      bgTop: '#032114', bgBottom: '#0A5C38', wave1: '#5CF2AD', wave2: '#1A9E61', particle: '#DBFFED' },
  { name: 'Amethyst',     bgTop: '#17082E', bgBottom: '#421A7A', wave1: '#C285FF', wave2: '#7033C7', particle: '#F2E0FF' },
  { name: 'Amber',        bgTop: '#291403', bgBottom: '#703D0A', wave1: '#FFC75C', wave2: '#CC751A', particle: '#FFF2D1' },
  { name: 'Ocean Teal',   bgTop: '#031C29', bgBottom: '#085770', wave1: '#5CE6FA', wave2: '#1A94B8', particle: '#DBFAFF' },
  { name: 'Obsidian',     bgTop: '#0A0A0D', bgBottom: '#242630', wave1: '#BDC7DB', wave2: '#5C6375', particle: '#F2F5FF' },
  { name: 'Cyberpunk',    bgTop: '#0F0529', bgBottom: '#300A57', wave1: '#FF389E', wave2: '#00E0FF', particle: '#FFE0FA' },
  { name: 'Sakura',       bgTop: '#290D24', bgBottom: '#752947', wave1: '#FF9EC2', wave2: '#6B2961', particle: '#FFEDF5' },
  { name: 'Solar Flare',  bgTop: '#240803', bgBottom: '#6B1F08', wave1: '#FFA329', wave2: '#EB3D1A', particle: '#FFF0C7' },
  { name: 'Arctic Frost', bgTop: '#0A1A2E', bgBottom: '#244770', wave1: '#C7F0FF', wave2: '#61ADEB', particle: '#F5FCFF' },
];

const COLOR_FIELDS = [
  { key: 'bgTop', label: 'Bg top' },
  { key: 'bgBottom', label: 'Bg low' },
  { key: 'wave1', label: 'Wave 1' },
  { key: 'wave2', label: 'Wave 2' },
  { key: 'particle', label: 'Dust' },
];

const SLIDER_FIELDS = [
  { key: 'speed',     label: 'Wave speed',       min: 0.05, max: 2.5, step: 0.05, format: v => `${v.toFixed(2)}\u00d7` },
  { key: 'intensity', label: 'Wave glow',        min: 0.20, max: 2.2, step: 0.05, format: v => `${v.toFixed(2)}\u00d7` },
  { key: 'angle',     label: 'Wave angle',       min: -45,  max: 45,  step: 1,    format: v => `${v > 0 ? '+' : ''}${Math.round(v)}\u00b0` },
  { key: 'scale',     label: 'Wave zoom',        min: 0.50, max: 2.2, step: 0.05, format: v => `${v.toFixed(2)}\u00d7` },
  { key: 'thickness', label: 'Ribbon thickness', min: 0.40, max: 2.2, step: 0.05, format: v => `${v.toFixed(2)}\u00d7` },
  { key: 'particles', label: 'Sparkle density',  min: 0.00, max: 2.0, step: 0.05, format: v => `${v.toFixed(2)}\u00d7` },
];

const STUDIES = new Set([
  'frutiger_aero', 'frutiger_metro', 'windows_7', 'windows_vista',
  'aurora_silk', 'cosmic_nebula', 'neon_horizon', 'contour_drift',
]);
const SCENES = [
  'Glass Garden', 'Sunflower Sky', 'Lakeside', 'Reef Portal', 'Sailing District',
  'Butterfly Lane', 'Balloon Meadow', 'Ocean Time', 'Island Drive', 'Living Planet', 'Lily Breeze',
];
const STUDY_SLIDERS = [
  ['speed', 'Speed', 0.05, 2.5],
  ['intensity', 'Brightness', 0.2, 2.2],
  ['particles', 'Saturation', 0, 2],
  ['thickness', 'Contrast', 0.4, 2.2],
  ['scale', 'Zoom', 1, 2.2],
].map(([key, label, min, max]) => ({
  key, label, min, max, step: 0.05, format: value => Math.round(value * 100) + '%',
}));

function aeroControls() {
  const interval = el('input', {
    type: 'number', min: 1, max: 1440, step: 1, value: state.aeroMinutes || 15,
    'aria-label': 'Minutes between scenes',
    onChange: e => {
      if (!e.target.value || !e.target.validity.valid) {
        e.target.value = state.aeroMinutes;
        return;
      }
      state.aeroMinutes = Number(e.target.value);
      pushUpdate({ aeroMinutes: state.aeroMinutes }, true);
    },
  });
  return Section({
    title: 'Frutiger Aero',
    children: [
      el('select', {
        id: 'aero-scene', 'aria-label': 'Scene',
        onChange: e => {
          state.aeroScene = Number(e.target.value);
          pushUpdate({ aeroScene: state.aeroScene }, true);
        },
      }, SCENES.map((name, value) => el('option', { value, selected: value === state.aeroScene }, name))),
      SwitchRow({
        title: 'Rotate scenes',
        description: 'Cycle through all 11 scenes in order',
        checked: state.aeroMinutes > 0,
        onToggle: enabled => {
          state.aeroMinutes = enabled ? Number(interval.value) : 0;
          pushUpdate({ aeroMinutes: state.aeroMinutes }, true);
          render();
        },
      }),
      state.aeroMinutes > 0 && el('label', { class: 'dw-row dw-interval' }, ['Change every', interval, 'minutes']),
    ],
  });
}

const SYSTEM_TOGGLES = [
  { key: 'autoPause',    title: 'Auto-pause when covered', description: 'Drops to 0% GPU behind maximized apps' },
  { key: 'pauseBattery', title: 'Pause on battery',        description: 'Suspends rendering when unplugged' },
  { key: 'startup',      title: 'Start with Windows',      description: 'Launch quietly in the system tray' },
];

const FPS_OPTIONS = [
  { value: 30, label: '30' },
  { value: 60, label: '60' },
  { value: 120, label: '120' },
];

const state = {
  packs: [],
  activeIndex: 0,
  themeIndex: -1,
  bgTop: '#051438', bgBottom: '#12458F', wave1: '#6BC0FF', wave2: '#2973E0', particle: '#DCF2FF',
  speed: 1.0, intensity: 1.0, angle: 0, scale: 1.0, thickness: 1.0, particles: 0.75,
  fps: 60, autoPause: true, pauseBattery: false, startup: true, paused: false,
};

let pushTimer = null;
let pending = {};
let requests = Promise.resolve();
function pushUpdate(payload, immediate = false) {
  const send = () => {
    const update = pending;
    const body = new URLSearchParams(update).toString();
    pending = {};
    requests = requests.then(() => fetch('/api/update', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body,
    })
      .then((r) => r.json())
      .then((data) => {
        if (update.action === 'reset' || update.action === 'rescan' || update.wp !== undefined) {
          Object.assign(state, data);
          render();
        }
      })
      .catch(console.error));
  };
  if (payload.wp !== undefined && Object.keys(pending).length) send();
  Object.assign(pending, payload);
  clearTimeout(pushTimer);
  if (immediate) send();
  else pushTimer = setTimeout(send, 25);
}

const previewCanvas = el('canvas');
const previewFrame = el('div', { class: 'dw-preview' }, previewCanvas);

function render() {
  const root = document.getElementById('app');
  const activePack = state.packs[state.activeIndex] || { name: 'PS3 XMB Wave', sub: '' };

  state.nativePreview = STUDIES.has(activePack.id);
  previewFrame.classList.toggle('dw-preview--study', state.nativePreview);
  const leftCol = el('div', { class: 'dw-editorial__left' }, [
    el('div', { class: 'dw-row--between' }, [
      el('div', {}, [
        el('h1', { class: 'dw-heading' }, activePack.name),
        el('p', { class: 'dw-subheading' }, activePack.sub),
      ]),
      el('div', { class: 'dw-row' }, [
        StatusIndicator({ fps: state.fps, paused: state.paused }),
        Button({
          label: state.paused ? 'Resume' : 'Pause',
          onClick: () => {
            state.paused = !state.paused;
            render();
            pushUpdate({ paused: state.paused ? 1 : 0 }, true);
          },
        }),
      ]),
    ]),
    previewFrame,
    Section({
      title: 'Wallpapers',
      action: el('div', { class: 'dw-row' }, [
        Button({ label: 'Folder', variant: 'ghost', size: 'sm', onClick: () => pushUpdate({ action: 'folder' }, true) }),
        Button({ label: 'Rescan', variant: 'ghost', size: 'sm', onClick: () => pushUpdate({ action: 'rescan' }, true) }),
        Button({ label: 'Reload shader', variant: 'ghost', size: 'sm', onClick: () => pushUpdate({ action: 'reload' }, true) }),
      ]),
      children: el('div', { class: 'dw-grid-2' },
        state.packs.map((pack, idx) =>
          WallpaperCard({
            pack,
            active: state.activeIndex === idx,
            onClick: () => {
              state.themeIndex = -1;
              pushUpdate({ wp: idx }, true);
            },
          })
        )
      ),
    }),
  ]);

  const rightCol = el('div', { class: 'dw-editorial__right' }, [
    activePack.id === 'frutiger_aero' && aeroControls(),
    !state.nativePreview && Section({
      title: 'Palette',
      action: Button({ label: 'Reset', variant: 'ghost', size: 'sm', onClick: () => pushUpdate({ action: 'reset' }, true) }),
      children: [
        el('div', { class: 'dw-grid-5' },
          COLOR_FIELDS.map((f) =>
            ColorSwatch({
              label: f.label,
              value: state[f.key],
              onInput: (hex) => {
                state[f.key] = hex;
                state.themeIndex = -1;
                pushUpdate({ [f.key]: hex });
              },
            })
          )
        ),
        el('div', { class: 'dw-grid-3' },
          THEMES.map((theme, idx) =>
            ThemeChip({
              theme,
              active: state.themeIndex === idx,
              onClick: () => {
                state.themeIndex = idx;
                state.bgTop = theme.bgTop;
                state.bgBottom = theme.bgBottom;
                state.wave1 = theme.wave1;
                state.wave2 = theme.wave2;
                state.particle = theme.particle;
                render();
                pushUpdate({
                  bgTop: theme.bgTop,
                  bgBottom: theme.bgBottom,
                  wave1: theme.wave1,
                  wave2: theme.wave2,
                  particle: theme.particle,
                }, true);
              },
            })
          )
        ),
      ],
    }),

    Section({
      title: state.nativePreview ? 'Motion and appearance' : 'Motion and geometry',
      action: state.nativePreview && Button({
        label: 'Reset', variant: 'ghost', size: 'sm', onClick: () => pushUpdate({ action: 'reset' }, true),
      }),
      children: el('div', { class: 'dw-grid-2--sliders' },
        (state.nativePreview ? STUDY_SLIDERS : SLIDER_FIELDS).map((s) =>
          SliderControl({
            label: s.label,
            value: state[s.key],
            min: s.min,
            max: s.max,
            step: s.step,
            format: s.format,
            onInput: (val) => {
              state[s.key] = val;
              pushUpdate({ [s.key]: val });
            },
          })
        )
      ),
    }),

    Section({
      title: 'System',
      action: SegmentedControl({
        options: FPS_OPTIONS,
        value: state.fps,
        ariaLabel: 'Frame rate cap',
        onChange: (fps) => {
          state.fps = fps;
          render();
          pushUpdate({ fps }, true);
        },
      }),
      children: el('div', {},
        SYSTEM_TOGGLES.map((t) =>
          SwitchRow({
            title: t.title,
            description: t.description,
            checked: state[t.key],
            onToggle: (next) => {
              state[t.key] = next;
              render();
              pushUpdate({ [t.key]: next ? 1 : 0 }, true);
            },
          })
        )
      ),
    }),
  ]);

  root.replaceChildren(el('div', { class: 'dw-editorial' }, [leftCol, rightCol]));
}

async function boot() {
  try {
    const res = await fetch('/api/state');
    Object.assign(state, await res.json());
  } catch (_) {}
  render();
  createPreviewLoop(() => state, () => previewCanvas);
}

boot();
