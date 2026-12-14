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

    if (wp === 'ps3_xmb_wave') {
      const layers = 4;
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

  // Native previews use the desktop shader, including its current texture and playback time.
  let fetching = false;
  let nextFrame = 0;
  async function drawNative(canvas, state) {
    if (fetching || document.hidden || performance.now() < nextFrame) return;
    fetching = true;
    nextFrame = performance.now() + (state.paused ? 250 : 50);
    const index = state.activeIndex;
    const scene = state.aeroScene;
    try {
      const response = await fetch('/api/frame');
      const data = await response.arrayBuffer();
      const size = 640 * 360 * 4;
      if (data.byteLength !== size + 1 || state.activeIndex !== index || state.aeroScene !== scene) return;
      const pixels = new Uint8ClampedArray(data, 0, size);
      if (canvas.width !== 640 || canvas.height !== 360) {
        canvas.width = 640;
        canvas.height = 360;
      }
      canvas.getContext('2d').putImageData(new ImageData(pixels, 640, 360), 0, 0);
      const selector = document.getElementById('aero-scene');
      if (selector && state.aeroMinutes) {
        state.aeroScene = new DataView(data).getUint8(size);
        selector.value = String(state.aeroScene);
      }
    } catch (error) {
      nextFrame = performance.now() + 1000;
    } finally {
      fetching = false;
    }
  }

  function syncAndDraw() {
    const canvas = getCanvas();
    if (!canvas) return;
    if (getState().nativePreview) return drawNative(canvas, getState());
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
