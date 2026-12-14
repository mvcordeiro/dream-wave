// Procedural Canvas2D preview mirroring all 6 DreamWave HLSL shaders

export function createPreviewLoop(getState, getCanvas) {
  let animTime = 0;
  let lastTs = performance.now();

  function draw(ctx, w, h, t, s) {
    const wp = (s.packs[s.activeIndex] || { id: 'ps3_xmb_wave' }).id;
    ctx.save();
    const g = ctx.createLinearGradient(0, 0, w * 0.2, h);
    g.addColorStop(0, s.bgTop);
    g.addColorStop(1, s.bgBottom);
    ctx.fillStyle = g;
    ctx.fillRect(0, 0, w, h);

    ctx.translate(w / 2, h / 2);
    ctx.rotate((s.angle * Math.PI) / 180);
    ctx.scale(s.scale, s.scale);
    ctx.translate(-w / 2, -h / 2);

    if (wp === 'ps3_xmb_wave' || wp === 'liquid_plasma') {
      const layers = wp === 'ps3_xmb_wave' ? 4 : 5;
      for (let l = 0; l < layers; l++) {
        ctx.beginPath();
        const baseY = h * (0.48 + (l - 1.5) * 0.055);
        const amp = h * (0.09 + l * 0.015);
        const thick = h * (0.055 * s.thickness) * (1 + l * 0.15);
        for (let x = -w * 0.2; x <= w * 1.2; x += w / 44) {
          const nx = x / w;
          const y = baseY
            + Math.sin(nx * (3.2 + l * 0.6) + t * (0.7 + l * 0.12) + l * 1.6) * amp
            + Math.cos(nx * (5.8 - l * 0.4) - t * 0.45 + l) * (amp * 0.35);
          if (x === -w * 0.2) ctx.moveTo(x, y); else ctx.lineTo(x, y);
        }
        ctx.lineWidth = Math.max(1.5, 2.4 * s.thickness);
        ctx.strokeStyle = l % 2 === 0 ? s.wave1 : s.wave2;
        ctx.globalAlpha = Math.min(1, (0.55 - l * 0.08) * s.intensity);
        ctx.stroke();

        ctx.lineTo(w * 1.2, baseY + thick + amp);
        ctx.lineTo(-w * 0.2, baseY + thick + amp);
        ctx.closePath();
        const vg = ctx.createLinearGradient(0, baseY - amp, 0, baseY + thick + amp);
        vg.addColorStop(0, l % 2 === 0 ? s.wave1 : s.wave2);
        vg.addColorStop(1, 'transparent');
        ctx.fillStyle = vg;
        ctx.globalAlpha = Math.min(0.45, 0.22 * s.intensity);
        ctx.fill();
      }
    } else if (wp === 'aurora_silk') {
      for (let i = 0; i < 4; i++) {
        const grad = ctx.createLinearGradient(0, h * 0.1, 0, h * 0.85);
        grad.addColorStop(0, 'transparent');
        grad.addColorStop(0.45, i % 2 === 0 ? s.wave1 : s.wave2);
        grad.addColorStop(1, 'transparent');
        ctx.fillStyle = grad;
        ctx.globalAlpha = Math.min(0.65, 0.26 * s.intensity);
        ctx.beginPath();
        for (let x = -w * 0.15; x <= w * 1.15; x += w / 36) {
          const nx = x / w;
          const y = h * (0.42 + i * 0.07) + Math.sin(nx * (4 + i) + t * (0.5 + i * 0.12) + i) * h * 0.12;
          if (x === -w * 0.15) ctx.moveTo(x, y); else ctx.lineTo(x, y);
        }
        ctx.lineTo(w * 1.15, h * 0.95);
        ctx.lineTo(-w * 0.15, h * 0.95);
        ctx.closePath();
        ctx.fill();
      }
    } else if (wp === 'neon_horizon') {
      const hor = h * 0.52;
      ctx.globalAlpha = Math.min(1, 0.85 * s.intensity);
      const sg = ctx.createLinearGradient(0, hor - h * 0.26, 0, hor);
      sg.addColorStop(0, s.particle);
      sg.addColorStop(1, s.wave1);
      ctx.fillStyle = sg;
      ctx.beginPath();
      ctx.arc(w * 0.5, hor - h * 0.06, h * 0.18, Math.PI, 0);
      ctx.fill();

      ctx.strokeStyle = s.wave2;
      ctx.lineWidth = Math.max(1, 1.3 * s.thickness);
      ctx.globalAlpha = Math.min(0.9, 0.55 * s.intensity);
      for (let i = -8; i <= 8; i++) {
        ctx.beginPath();
        ctx.moveTo(w * 0.5 + i * w * 0.03, hor);
        ctx.lineTo(w * 0.5 + i * w * 0.16, h * 1.15);
        ctx.stroke();
      }
      for (let r = 0; r < 10; r++) {
        const prog = r / 10 + ((t * 0.25) % 0.1);
        const y = hor + Math.pow(prog, 1.8) * (h * 0.55);
        ctx.beginPath();
        ctx.moveTo(-w * 0.2, y);
        ctx.lineTo(w * 1.2, y);
        ctx.stroke();
      }
    } else if (wp === 'cosmic_nebula') {
      for (let i = 0; i < 6; i++) {
        const cx = w * (0.25 + 0.5 * (0.5 + 0.5 * Math.sin(t * 0.2 + i * 1.7)));
        const cy = h * (0.3 + 0.4 * (0.5 + 0.5 * Math.cos(t * 0.16 + i * 2.1)));
        const rg = ctx.createRadialGradient(cx, cy, 0, cx, cy, h * 0.32 * s.thickness);
        rg.addColorStop(0, i % 2 === 0 ? s.wave1 : s.wave2);
        rg.addColorStop(1, 'transparent');
        ctx.fillStyle = rg;
        ctx.globalAlpha = Math.min(0.6, 0.28 * s.intensity);
        ctx.fillRect(0, 0, w, h);
      }
    } else if (wp === 'ocean_caustics') {
      ctx.globalCompositeOperation = 'screen';
      for (let i = 0; i < 7; i++) {
        const x = w * ((i + 0.5) / 7) + Math.sin(t * 0.5 + i) * w * 0.04;
        const rg = ctx.createLinearGradient(x, 0, x + w * 0.06, h * 0.85);
        rg.addColorStop(0, s.wave1);
        rg.addColorStop(1, 'transparent');
        ctx.fillStyle = rg;
        ctx.globalAlpha = Math.min(0.4, 0.14 * s.intensity);
        ctx.beginPath();
        ctx.moveTo(x - w * 0.02 * s.thickness, 0);
        ctx.lineTo(x + w * 0.04 * s.thickness, 0);
        ctx.lineTo(x + w * 0.12, h);
        ctx.lineTo(x - w * 0.04, h);
        ctx.closePath();
        ctx.fill();
      }
    }
    ctx.restore();

    if (s.particles > 0.01) {
      const count = Math.round(32 * s.particles);
      ctx.fillStyle = s.particle;
      for (let i = 0; i < count; i++) {
        const seed = i * 97.31;
        const x = ((Math.sin(seed) * 0.5 + 0.5) * w - t * (14 + (i % 5) * 6) + w * 10) % w;
        const y = ((Math.cos(seed * 1.3) * 0.5 + 0.5) * h - t * (6 + (i % 3) * 4) + h * 10) % h;
        const r = (1.2 + (i % 3) * 0.9) * (w / 400);
        ctx.globalAlpha = (0.25 + 0.45 * Math.abs(Math.sin(t * 1.4 + seed))) * Math.min(1, s.particles);
        ctx.beginPath();
        ctx.arc(x, y, r, 0, Math.PI * 2);
        ctx.fill();
      }
    }
    ctx.globalAlpha = 1;
  }

  function syncAndDraw() {
    const canvas = getCanvas();
    if (!canvas) return;
    const rect = canvas.getBoundingClientRect();
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.max(1, Math.round(rect.width * dpr));
    const h = Math.max(1, Math.round(rect.height * dpr));
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
    }
    draw(canvas.getContext('2d'), w, h, animTime, getState());
  }

  function tick(ts) {
    const dt = Math.min(0.05, (ts - lastTs) / 1000);
    lastTs = ts;
    const s = getState();
    if (!s.paused) animTime += dt * s.speed;
    syncAndDraw();
    requestAnimationFrame(tick);
  }

  const target = getCanvas();
  if (target && typeof ResizeObserver !== 'undefined') {
    new ResizeObserver(() => syncAndDraw()).observe(target);
  }

  requestAnimationFrame(tick);
}
