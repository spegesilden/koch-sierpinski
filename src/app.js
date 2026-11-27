// UI: canvas drawing, animation, controls. Needs model.js to be loaded first.
const $ = id => document.getElementById(id);
if (typeof document !== 'undefined' && $('c')) {
  const cv = $('c'), ctx = cv.getContext('2d');
  let model = null, ops = [], curN = 3, curRho = 0.5;
  const view = { cx: 0.5, cy: 0.3, scale: 300 };
  const anim = { tau: 0, playing: false, last: 0 };
  const ease = u => u * u * (3 - 2 * u);
  const hue = g => `hsl(${(200 + g * 47) % 360},75%,62%)`;

  function fit() {
    const { segs, S } = model.states[model.done], W = cv.clientWidth, H = cv.clientHeight;
    let x0 = Infinity, x1 = -Infinity, y0 = Infinity, y1 = -Infinity;
    for (let i = 0; i < S; i++) for (let e = 0; e < 4; e += 2) {
      const x = segs[i*4+e], y = segs[i*4+e+1];
      if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
    }
    view.cx = (x0 + x1) / 2; view.cy = (y0 + y1) / 2;
    view.scale = Math.min((W - 60) / (x1 - x0), (H - 60) / (y1 - y0));
  }

  function rebuild(keepView) {
    const iters = parseInt($('iter').value);
    curN = parseInt($('nsides').value); curRho = parseFloat($('rho').value);
    $('o_iter').textContent = iters; $('o_n').textContent = curN; $('o_rho').textContent = curRho.toFixed(3);
    const r = makeOps($('first').value, $('nth').value, iters);
    if (r.err) { $('err').textContent = r.err; return; }
    $('err').textContent = '';
    ops = r.ops;
    model = build(ops, $('solid').checked, curN, curRho);
    $('tau').max = model.done;
    setPlaying(false);
    anim.tau = model.done;
    if (!keepView) fit();
    syncUI(); draw();
  }

  function syncUI() {
    $('tau').value = anim.tau;
    $('o_tau').textContent = anim.tau.toFixed(2) + ' / ' + model.done;
    $('o_speed').textContent = parseFloat($('speed').value).toFixed(1);
    const name = t => t === 'S' ? 'Sierpinski (inner lines grow)' : 'Koch (bumps rise)';
    const near = Math.abs(anim.tau - Math.round(anim.tau)) < 1e-9, r = Math.round(anim.tau);
    let phase;
    if (near) phase = r === 0 ? `start: regular ${curN}-gon` : `after step ${r} of ${model.done} (iteration ${ops[r-1].iter}, ${ops[r-1].t})`;
    else { const o = ops[Math.floor(anim.tau)]; phase = `iteration ${o.iter}, step ${o.j}/${o.len}: ${name(o.t)}`; }
    $('phase').textContent = phase;

    const D = model.done, m = model;
    $('info').textContent =
      `start: regular ${curN}-gon, ρ = ${curRho.toFixed(3)} (non-overlapping max ${touchingRho(curN).toFixed(3)})\n` +
      `sequence: ${ops.map(o => o.t).join('')}\n` +
      `steps built: ${D} of ${ops.length}${m.capped ? ' (stopped: next step exceeds the size cap)' : ''}\n` +
      `final figure: ${m.states[D].S.toLocaleString()} segments, ${cellCount(m.states[D]).toLocaleString()} cells\n` +
      `per step (segments, cells):\n` +
      m.states.map((s, i) => `  ${i === 0 ? ' 0 start' : String(i).padStart(2) + ' ' + ops[i-1].t + ' (it ' + ops[i-1].iter + ')'}: ${s.S.toLocaleString()}, ${cellCount(s).toLocaleString()}`).join('\n');
  }

  // ---- drawing helpers ----
  function frame() {
    const dpr = window.devicePixelRatio || 1;
    const W = cv.clientWidth, H = cv.clientHeight;
    cv.width = W * dpr; cv.height = H * dpr;
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.fillStyle = '#111'; ctx.fillRect(0, 0, W, H);
    const sc = view.scale, hx = W / 2 / sc, hy = H / 2 / sc;
    return {
      W, H, sc,
      xmin: view.cx - hx, xmax: view.cx + hx, ymin: view.cy - hy, ymax: view.cy + hy,
      X: x => W / 2 + (x - view.cx) * sc, Y: y => H / 2 - (y - view.cy) * sc
    };
  }
  const outside = (f, ax, ay, bx, by, m) =>
    (ax < f.xmin - m && bx < f.xmin - m) || (ax > f.xmax + m && bx > f.xmax + m) ||
    (ay < f.ymin - m && by < f.ymin - m) || (ay > f.ymax + m && by > f.ymax + m);

  function drawSegs(f, segs, ages, S, maxAge) {
    const byAge = $('age').checked && S < 300000;
    ctx.lineWidth = 1;
    for (let g = 0; g <= (byAge ? maxAge : 0); g++) {
      ctx.beginPath(); let any = false;
      for (let i = 0; i < S; i++) {
        if (byAge && ages[i] !== g) continue;
        const k = i * 4, ax = segs[k], ay = segs[k+1], bx = segs[k+2], by = segs[k+3];
        if (outside(f, ax, ay, bx, by, 0)) continue;
        ctx.moveTo(f.X(ax), f.Y(ay)); ctx.lineTo(f.X(bx), f.Y(by)); any = true;
      }
      if (any) { ctx.strokeStyle = byAge ? hue(g) : '#8cf'; ctx.stroke(); }
    }
  }

  // S step in progress: new lines (S0..S-1 of the NEW state) grow outward from their midpoints
  function drawGrowing(f, st, gro, step) {
    ctx.lineWidth = 1; ctx.beginPath();
    for (let i = st.S0; i < st.S; i++) {
      const k = i * 4, ax = st.segs[k], ay = st.segs[k+1], bx = st.segs[k+2], by = st.segs[k+3];
      if (outside(f, ax, ay, bx, by, 0)) continue;
      const mx = (ax + bx) / 2, my = (ay + by) / 2, hx = (bx - ax) / 2 * gro, hy = (by - ay) / 2 * gro;
      ctx.moveTo(f.X(mx - hx), f.Y(my - hy)); ctx.lineTo(f.X(mx + hx), f.Y(my + hy));
    }
    ctx.strokeStyle = $('age').checked ? hue(step) : '#fc8'; ctx.stroke();
  }

  // K step in progress: segment -> a-P, P-V(t), V(t)-Q, Q-b
  function drawKoch(f, st, t, step) {
    const { segs, ages, S } = st;
    const byAge = $('age').checked && S < 300000;
    ctx.lineWidth = 1;
    for (let g = 0; g <= (byAge ? step : 0); g++) {
      ctx.beginPath(); let any = false;
      for (let i = 0; i < S; i++) {
        const k = i * 4, ax = segs[k], ay = segs[k+1], bx = segs[k+2], by = segs[k+3];
        const dx = bx - ax, dy = by - ay;
        if (outside(f, ax, ay, bx, by, 0.3 * (Math.abs(dx) + Math.abs(dy)))) continue;
        const a = ages[i];
        const px = ax + dx/3, py = ay + dy/3, qx = ax + 2*dx/3, qy = ay + 2*dy/3;
        const vx = (ax+bx)/2 - t * SQ * dy, vy = (ay+by)/2 + t * SQ * dx;
        if (!byAge || a === g) {
          ctx.moveTo(f.X(ax), f.Y(ay)); ctx.lineTo(f.X(px), f.Y(py));
          ctx.moveTo(f.X(qx), f.Y(qy)); ctx.lineTo(f.X(bx), f.Y(by)); any = true;
        }
        if (!byAge || step === g) {
          ctx.moveTo(f.X(px), f.Y(py)); ctx.lineTo(f.X(vx), f.Y(vy)); ctx.lineTo(f.X(qx), f.Y(qy)); any = true;
        }
      }
      if (any) { ctx.strokeStyle = byAge ? hue(g) : '#8cf'; ctx.stroke(); }
    }
  }

  function drawCells(f, st) {
    if (!$('cells').checked || cellCount(st) > 300000) return;
    ctx.beginPath();
    const poly = (c, N, m) => {
      for (let t = 0; t < N; t++) {
        const o = t * 2 * m;
        ctx.moveTo(f.X(c[o]), f.Y(c[o+1]));
        for (let j = 1; j < m; j++) ctx.lineTo(f.X(c[o + 2*j]), f.Y(c[o + 2*j + 1]));
        ctx.closePath();
      }
    };
    poly(st.P, st.NP, st.nv); poly(st.Tc, st.NT, 3);
    ctx.strokeStyle = 'rgba(255,255,255,0.18)'; ctx.lineWidth = 1; ctx.stroke();
  }

  function draw() {
    if (!model) return;
    const f = frame(), tau = anim.tau, r = Math.round(tau);
    if (Math.abs(tau - r) < 1e-9) {                   // still frame
      const st = model.states[r];
      drawCells(f, st);
      drawSegs(f, st.segs, st.ages, st.S, r);
      return;
    }
    const i = Math.floor(tau), u = tau - i, old = model.states[i], nxt = model.states[i + 1];
    if (ops[i].t === 'S') {
      drawSegs(f, old.segs, old.ages, old.S, i);
      drawGrowing(f, nxt, ease(u), i + 1);
    } else {
      drawKoch(f, old, ease(u), i + 1);
    }
  }

  // ---- animation ----
  function setPlaying(p) {
    anim.playing = p;
    $('play').textContent = p ? '❚❚ Pause' : '▶ Play';
    if (p) { anim.last = 0; requestAnimationFrame(tick); }
  }
  function tick(ts) {
    if (!anim.playing) return;
    if (!anim.last) anim.last = ts;
    const dt = Math.min((ts - anim.last) / 1000, 0.1); anim.last = ts;
    anim.tau += dt * parseFloat($('speed').value);
    const D = model.done;
    if (anim.tau >= D) {
      if ($('loop').checked) anim.tau = anim.tau % D;
      else { anim.tau = D; setPlaying(false); }
    }
    syncUI(); draw();
    if (anim.playing) requestAnimationFrame(tick);
  }
  $('play').onclick = () => {
    if (model.done === 0) return;
    if (!anim.playing && anim.tau >= model.done - 1e-9) anim.tau = 0;
    setPlaying(!anim.playing);
  };
  $('tau').addEventListener('input', () => {
    setPlaying(false); anim.tau = parseFloat($('tau').value); syncUI(); draw();
  });
  $('speed').addEventListener('input', syncUI);

  // ---- controls ----
  $('apply').onclick = () => rebuild(false);
  for (const id of ['first', 'nth']) {
    $(id).addEventListener('keydown', e => { if (e.key === 'Enter') rebuild(false); });
    $(id).addEventListener('change', () => rebuild(false));
  }
  document.querySelectorAll('button[data-f]').forEach(b => b.onclick = () => {
    $('first').value = b.dataset.f; $('nth').value = b.dataset.n; rebuild(true);
  });
  $('iter').addEventListener('input', () => rebuild(true));
  $('nsides').addEventListener('input', () => { $('rho').value = touchingRho(parseInt($('nsides').value)); rebuild(false); });
  $('rho').addEventListener('input', () => rebuild(true));
  $('touch').onclick = () => { $('rho').value = touchingRho(parseInt($('nsides').value)); rebuild(true); };
  $('solid').addEventListener('change', () => rebuild(true));
  $('age').addEventListener('change', draw);
  $('cells').addEventListener('change', draw);
  $('reset').onclick = () => { fit(); draw(); };
  window.addEventListener('resize', draw);

  let drag = null, raf = 0;
  const redraw = () => { if (!raf) raf = requestAnimationFrame(() => { raf = 0; draw(); }); };
  cv.addEventListener('mousedown', e => { drag = [e.clientX, e.clientY]; cv.style.cursor = 'grabbing'; });
  window.addEventListener('mouseup', () => { drag = null; cv.style.cursor = 'grab'; });
  window.addEventListener('mousemove', e => {
    if (!drag) return;
    view.cx -= (e.clientX - drag[0]) / view.scale; view.cy += (e.clientY - drag[1]) / view.scale;
    drag = [e.clientX, e.clientY]; redraw();
  });
  cv.addEventListener('wheel', e => {
    e.preventDefault();
    const r = cv.getBoundingClientRect(), mx = e.clientX - r.left, my = e.clientY - r.top;
    const wx = view.cx + (mx - r.width / 2) / view.scale, wy = view.cy - (my - r.height / 2) / view.scale;
    view.scale *= Math.exp(-e.deltaY * 0.0015);
    view.cx = wx - (mx - r.width / 2) / view.scale; view.cy = wy + (my - r.height / 2) / view.scale;
    redraw();
  }, { passive: false });

  rebuild(false);
}
