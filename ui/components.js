// DreamWave UI Design System — Reusable Component Primitives

export function el(tag, attrs = {}, children = []) {
  const node = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (v === undefined || v === null || v === false) continue;
    if (k === 'class') node.className = v;
    else if (k === 'style' && typeof v === 'object') Object.assign(node.style, v);
    else if (k.startsWith('on') && typeof v === 'function') node.addEventListener(k.slice(2).toLowerCase(), v);
    else if (k === 'dataset' && typeof v === 'object') Object.assign(node.dataset, v);
    else node.setAttribute(k, v === true ? '' : String(v));
  }
  for (const child of [].concat(children)) {
    if (child === null || child === undefined || child === false) continue;
    node.appendChild(typeof child === 'string' || typeof child === 'number' ? document.createTextNode(String(child)) : child);
  }
  return node;
}

export function Button({ label, variant = 'default', size = 'md', onClick, ariaLabel }) {
  const cls = ['dw-btn'];
  if (variant === 'primary') cls.push('dw-btn--primary');
  if (variant === 'ghost') cls.push('dw-btn--ghost');
  if (size === 'sm') cls.push('dw-btn--sm');
  return el('button', { type: 'button', class: cls.join(' '), 'aria-label': ariaLabel, onClick }, label);
}

export function StatusIndicator({ fps, paused }) {
  return el('span', { class: 'dw-status dw-mono' }, [
    el('span', { class: 'dw-dot', dataset: { paused: String(paused) } }),
    `${fps} fps \u00b7 D3D11`,
  ]);
}

export function SegmentedControl({ options, value, onChange, ariaLabel }) {
  return el('div', { class: 'dw-segmented', role: 'radiogroup', 'aria-label': ariaLabel },
    options.map((opt) =>
      el('button', {
        type: 'button',
        class: 'dw-segmented__item dw-mono',
        'aria-selected': String(opt.value === value),
        onClick: () => onChange(opt.value),
      }, opt.label)
    )
  );
}

export function SliderControl({ label, value, min, max, step, format, onInput }) {
  const valEl = el('span', { class: 'dw-slider__value dw-mono' }, format(value));
  const input = el('input', {
    class: 'dw-slider__input',
    type: 'range', 'aria-label': label,
    min, max, step, value,
    onInput: (e) => {
      const next = parseFloat(e.target.value);
      valEl.textContent = format(next);
      onInput(next);
    },
  });
  return el('div', { class: 'dw-slider' }, [
    el('div', { class: 'dw-slider__head' }, [
      el('span', { class: 'dw-slider__label' }, label),
      valEl,
    ]),
    input,
  ]);
}

export function SwitchRow({ title, description, checked, onToggle }) {
  const toggleBtn = el('button', {
    type: 'button',
    class: 'dw-switch',
    role: 'switch',
    'aria-checked': String(checked),
    'aria-label': title,
  });
  return el('div', { class: 'dw-switch-row', onClick: () => onToggle(!checked) }, [
    el('div', { class: 'dw-switch-row__text' }, [
      el('span', { class: 'dw-switch-row__title' }, title),
      el('span', { class: 'dw-switch-row__desc' }, description),
    ]),
    toggleBtn,
  ]);
}

export function ColorSwatch({ label, value, onInput }) {
  const chip = el('span', { class: 'dw-swatch__chip', style: { background: value } });
  const input = el('input', {
    class: 'dw-swatch__input',
    type: 'color',
    value,
    onInput: (e) => {
      chip.style.background = e.target.value;
      onInput(e.target.value);
    },
  });
  return el('label', { class: 'dw-swatch', title: `${label} (${value})` }, [
    chip,
    el('span', { class: 'dw-swatch__label' }, label),
    input,
  ]);
}

export function ThemeChip({ theme, active, onClick }) {
  const bar = el('span', {
    class: 'dw-theme-chip__bar',
    style: { background: `linear-gradient(135deg, ${theme.bgTop}, ${theme.bgBottom})` },
  });
  bar.style.setProperty('--wave-c', theme.wave1);
  return el('button', {
    type: 'button',
    class: 'dw-theme-chip',
    dataset: { active: String(active) },
    onClick,
  }, [bar, el('span', { class: 'dw-theme-chip__name' }, theme.name)]);
}

export function WallpaperCard({ pack, active, onClick }) {
  const thumb = el('span', {
    class: 'dw-wp-card__thumb',
    style: { background: `linear-gradient(135deg, ${pack.bgTop}, ${pack.bgBottom})` },
  });
  thumb.style.setProperty('--wave-c', pack.wave1);
  return el('button', {
    type: 'button',
    class: 'dw-wp-card',
    dataset: { active: String(active) },
    onClick,
  }, [
    thumb,
    el('span', { class: 'dw-wp-card__meta' }, [
      el('span', { class: 'dw-wp-card__name' }, pack.name),
      el('span', { class: 'dw-wp-card__sub' }, pack.sub),
    ]),
  ]);
}

export function Section({ title, action, children }) {
  return el('section', { class: 'dw-section' }, [
    el('div', { class: 'dw-section__head' }, [
      el('h2', { class: 'dw-section__title' }, title),
      action || null,
    ]),
    ...[].concat(children),
  ]);
}
