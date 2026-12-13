// Shared slide renderer used by the output window and the live/preview panes.
// Everything is laid out on a fixed 1920x1080 stage, then scaled to fit its container.
(function (root) {
  // Output resolutions offered in Settings. Layout is designed at 1080p and scaled by --u.
  const RESOLUTIONS = [
    { id: 'auto', label: 'Match output screen' },
    { id: '1280x720', label: '1280 × 720 — HD 720p (16:9)' },
    { id: '1920x1080', label: '1920 × 1080 — Full HD 1080p (16:9)' },
    { id: '2560x1440', label: '2560 × 1440 — QHD 1440p (16:9)' },
    { id: '3840x2160', label: '3840 × 2160 — 4K UHD (16:9)' },
    { id: '4096x2160', label: '4096 × 2160 — DCI 4K (17:9)' },
    { id: '1920x1200', label: '1920 × 1200 — WUXGA (16:10)' },
    { id: '2560x1600', label: '2560 × 1600 — WQXGA (16:10)' },
    { id: '3840x2400', label: '3840 × 2400 — WQUXGA (16:10)' },
    { id: '1024x768', label: '1024 × 768 — XGA (4:3)' },
    { id: '1600x1200', label: '1600 × 1200 — UXGA (4:3)' },
    { id: '2048x1536', label: '2048 × 1536 — QXGA (4:3)' }
  ];
  function resolve(settings) {
    let r = (settings && settings.resolution) || '1920x1080';
    if (r === 'auto') {
      const a = settings.autoSize;
      return a && a.w && a.h ? { w: a.w, h: a.h } : { w: 1920, h: 1080 };
    }
    const m = String(r).match(/^(\d+)x(\d+)$/);
    return m ? { w: +m[1], h: +m[2] } : { w: 1920, h: 1080 };
  }

  // Windows and macOS system / CJK fonts, then common cross-platform ones
  const IS_MAC = typeof navigator !== 'undefined' && /Mac/.test(navigator.platform || navigator.userAgent);
  const BASE_FONT = IS_MAC ? 'Helvetica Neue' : 'Segoe UI';
  const CJK_FALLBACK = '"Segoe UI", -apple-system, BlinkMacSystemFont, "Helvetica Neue", "Malgun Gothic", "맑은 고딕", "Apple SD Gothic Neo", "Yu Gothic UI", "Yu Gothic", "Meiryo", "メイリオ", "Hiragino Sans", "Hiragino Kaku Gothic ProN", "Noto Sans CJK KR", "Noto Sans CJK JP", "Microsoft YaHei", "PingFang SC", Arial, sans-serif';
  function detectLang(t) {
    if (!t) return '';
    if (/[\u3040-\u30ff]/.test(t)) return 'ja';              // hiragana / katakana
    if (/[\uac00-\ud7af\u1100-\u11ff]/.test(t)) return 'ko';  // hangul
    if (/[\u4e00-\u9fff]/.test(t)) return 'zh';
    return '';
  }

  // ---------- Theme model ----------
  // Box position/size are percentages of the output, so a theme works at any resolution.
  // Pixel-like values (padding, sizes, blur) are in 1080p units and scale with the output.
  const DEFAULT_THEME = {
    box: { x: 5.73, y: 8.33, w: 88.54, h: 77.78, rotation: 0, opacity: 1, visible: true, radius: 0, padding: 20,
      fill: { on: false, color: '#000000', alpha: 0.6 }, stroke: { on: false, color: '#ffffff', width: 4 },
      shadow: { on: false, color: '#000000', alpha: 0.6, blur: 40, x: 0, y: 12 }, feather: { on: false, amount: 30 }, blur: { on: false, amount: 24 } },
    text: { font: BASE_FONT, weight: 600, size: 110, scaling: 'fit', bold: false, italic: false, underline: false, strike: false, caps: 'none',
      fillMode: 'color', color: '#ffffff', gradient: { from: '#ffffff', to: '#fdc906', angle: 180 }, media: null,
      align: 'center', valign: 'middle', lineHeight: 1.22, letterSpacing: 0,
      stroke: { on: false, color: '#000000', width: 3 }, shadow: { on: true, color: '#000000', alpha: 0.85, blur: 18, x: 0, y: 4 } },
    ref: { show: true, position: 'bottom', size: 46 }
  };
  const PRESETS = {
    full: { label: 'Full screen', box: { x: 5.73, y: 8.33, w: 88.54, h: 77.78, rotation: 0, fill: { on: false } }, text: { valign: 'middle', align: 'center' }, ref: { position: 'bottom' } },
    lower: { label: 'Lower third (livestream)', box: { x: 4.2, y: 68, w: 91.6, h: 26, radius: 18, fill: { on: true, color: '#000000', alpha: 0.62 } }, text: { size: 64, valign: 'middle', align: 'center' }, ref: { position: 'below', size: 34 } },
    top: { label: 'Top third', box: { x: 4.2, y: 5, w: 91.6, h: 30, radius: 18, fill: { on: true, color: '#000000', alpha: 0.55 } }, text: { size: 70 }, ref: { position: 'below', size: 34 } },
    left: { label: 'Left half', box: { x: 4, y: 8, w: 46, h: 84, fill: { on: true, color: '#011f53', alpha: 0.8 }, radius: 12 }, text: { align: 'left' }, ref: { position: 'below' } },
    boxed: { label: 'Centred card', box: { x: 12, y: 15, w: 76, h: 62, radius: 24, fill: { on: true, color: '#000000', alpha: 0.5 }, blur: { on: true, amount: 24 } }, ref: { position: 'below' } }
  };
  function merge(base, over) {
    if (!over || typeof over !== 'object') return base;
    const out = Array.isArray(base) ? base.slice() : { ...base };
    for (const k of Object.keys(over)) out[k] = (base && typeof base[k] === 'object' && base[k] && !Array.isArray(base[k])) ? merge(base[k], over[k]) : over[k];
    return out;
  }
  const clone = o => JSON.parse(JSON.stringify(o));
  function normTheme(t) { return merge(clone(DEFAULT_THEME), t || {}); }
  // Older versions kept style as flat settings; turn those into a theme.
  function themeFromLegacy(s = {}) {
    let t = normTheme({ text: { font: s.fontFamily || BASE_FONT, weight: s.fontWeight || 600, color: s.textColor || '#ffffff', size: s.maxFontSize || 110,
      align: s.textAlign || 'center', shadow: { on: s.textShadow !== false } }, ref: { show: s.showReference !== false, position: s.referencePosition === 'top' ? 'top' : 'bottom' } });
    if (s.lowerThird) t = merge(t, PRESETS.lower);
    return t;
  }
  function rgba(hex, a) {
    const h = String(hex || '#000').replace('#', '');
    const n = parseInt(h.length === 3 ? h.split('').map(c => c + c).join('') : h.slice(0, 6), 16) || 0;
    return `rgba(${n >> 16 & 255}, ${n >> 8 & 255}, ${n & 255}, ${a ?? 1})`;
  }

  function fileUrl(p) {
    if (!p) return '';
    if (/^(https?|file|data):/.test(p)) return p;
    return 'file:///' + p.replace(/\\/g, '/').replace(/^\/+/, '').split('/').map(encodeURIComponent).join('/').replace(/%3A/g, ':');
  }

  function create(container, opts = {}) {
    container.classList.add('ps-host');
    container.innerHTML = `
      <div class="ps-stage">
        <div class="ps-bg"><div class="ps-bg-color"></div><img class="ps-bg-img"><video class="ps-bg-vid" muted loop playsinline></video><div class="ps-dim"></div></div>
        <div class="ps-media"><img class="ps-media-img"><video class="ps-media-vid" playsinline></video></div>
        <div class="ps-layer ps-a"></div>
        <div class="ps-layer ps-b"></div>
        <div class="ps-black"></div>
      </div>`;
    const stage = container.querySelector('.ps-stage');
    const layers = [container.querySelector('.ps-a'), container.querySelector('.ps-b')];
    let front = 0;
    let settings = {};
    let current = null;
    let bgKey = '';
    let W = 1920, H = 1080, U = 1;
    function applySize() {
      const r = resolve(settings);
      W = r.w; H = r.h; U = H / 1080;
      stage.style.width = W + 'px'; stage.style.height = H + 'px';
      stage.style.setProperty('--u', U + 'px');
      if (opts.matchAspect) container.style.aspectRatio = `${W} / ${H}`;
      fit();
    }

    function fit() {
      const r = container.getBoundingClientRect();
      const s = Math.min(r.width / W, r.height / H) || 0.0001;
      stage.style.transform = `translate(${(r.width - W * s) / 2}px, ${(r.height - H * s) / 2}px) scale(${s})`;
    }
    new ResizeObserver(fit).observe(container);
    fit();

    function applyBackground() {
      const bg = settings.background || { type: 'color', color: '#000' };
      const key = JSON.stringify(bg);
      const img = stage.querySelector('.ps-bg-img'), vid = stage.querySelector('.ps-bg-vid');
      stage.querySelector('.ps-bg-color').style.background = bg.color || '#000';
      stage.querySelector('.ps-dim').style.opacity = bg.type === 'color' ? 0 : (bg.dim ?? 0.35);
      if (key === bgKey) return;
      bgKey = key;
      img.style.display = vid.style.display = 'none';
      vid.pause();
      if (bg.type === 'image' && bg.file) { img.src = fileUrl(bg.file); img.style.display = 'block'; }
      if (bg.type === 'video' && bg.file) {
        vid.style.display = 'block';
        if (opts.noVideo) { vid.preload = 'metadata'; vid.src = fileUrl(bg.file) + '#t=1'; }
        else { vid.src = fileUrl(bg.file); vid.play().catch(() => {}); }
      }
    }

    // Media layer: an image or video shown above the theme background, below the text.
    // m = { path, type: 'image'|'video', loop, name } or null
    let mediaKey = '';
    const mWrap = stage.querySelector('.ps-media'), mImg = stage.querySelector('.ps-media-img'), mVid = stage.querySelector('.ps-media-vid');
    function setMedia(m) {
      const key = m ? m.path + '|' + (m.stamp || '') : '';
      if (key === mediaKey) return;
      mediaKey = key;
      const dur = opts.instant ? 0 : (settings.transition ?? 400);
      mWrap.style.transition = `opacity ${dur}ms ease`;
      if (!m) { mWrap.style.opacity = 0; setTimeout(() => { if (!mediaKey) { mVid.pause(); mVid.removeAttribute('src'); mVid.load(); mImg.removeAttribute('src'); } }, dur + 50); return; }
      mImg.style.display = mVid.style.display = 'none';
      if (m.type === 'video') {
        mVid.muted = !opts.audio; mVid.loop = !!m.loop;
        mVid.style.display = 'block';
        if (opts.noVideo) { mVid.preload = 'metadata'; mVid.src = fileUrl(m.path) + '#t=1'; }
        else { mVid.src = fileUrl(m.path); mVid.currentTime = 0; mVid.play().catch(() => {}); }
      } else {
        mVid.pause(); mImg.src = fileUrl(m.path); mImg.style.display = 'block';
      }
      mWrap.style.opacity = 1;
    }
    function mediaCtl(cmd) {
      if (!mediaKey || mVid.style.display === 'none') return;
      if (cmd === 'toggle') { if (mVid.paused) mVid.play().catch(() => {}); else mVid.pause(); }
      if (cmd === 'restart') { mVid.currentTime = 0; mVid.play().catch(() => {}); }
    }
    function mediaVideo() { return mediaKey && mVid.style.display !== 'none' ? mVid : null; }

    function buildSlide(el, p) {
      el.innerHTML = '';
      el.className = 'ps-layer ' + (el === layers[0] ? 'ps-a' : 'ps-b');
      if (!p || !p.text) return;
      const T = normTheme(p.theme || settings.theme || themeFromLegacy(settings));
      const b = T.box, t = T.text, r = T.ref;
      if (!b.visible) return;

      // ----- Shape (the text box) -----
      const box = document.createElement('div');
      box.className = 'ps-textbox';
      Object.assign(box.style, { left: b.x + '%', top: b.y + '%', width: b.w + '%', height: b.h + '%', opacity: b.opacity,
        transform: b.rotation ? `rotate(${b.rotation}deg)` : '', borderRadius: b.radius * U + 'px' });
      if (b.blur.on) box.style.backdropFilter = box.style.webkitBackdropFilter = `blur(${b.blur.amount * U}px)`;
      const fill = document.createElement('div');
      fill.className = 'ps-fill';
      Object.assign(fill.style, { borderRadius: b.radius * U + 'px',
        background: b.fill.on ? rgba(b.fill.color, b.fill.alpha) : 'transparent',
        border: b.stroke.on ? `${b.stroke.width * U}px solid ${b.stroke.color}` : 'none',
        boxShadow: b.shadow.on ? `${b.shadow.x * U}px ${b.shadow.y * U}px ${b.shadow.blur * U}px ${rgba(b.shadow.color, b.shadow.alpha)}` : 'none',
        filter: b.feather.on ? `blur(${b.feather.amount * U}px)` : '' });
      box.appendChild(fill);
      const inner = document.createElement('div');
      inner.className = 'ps-inner';
      Object.assign(inner.style, { padding: b.padding * U + 'px',
        justifyContent: t.valign === 'top' ? 'flex-start' : t.valign === 'bottom' ? 'flex-end' : 'center' });
      box.appendChild(inner);

      // ----- Text -----
      const txt = document.createElement('div');
      txt.className = 'ps-text';
      txt.style.fontFamily = `"${t.font}", ${CJK_FALLBACK}`;
      const lang = p.lang || detectLang(p.text);
      if (lang) txt.lang = lang;
      txt.style.wordBreak = lang === 'ko' ? 'keep-all' : '';
      txt.style.lineBreak = lang === 'ja' || lang === 'zh' ? 'strict' : '';
      txt.style.fontWeight = t.bold ? Math.max(700, t.weight) : t.weight;
      txt.style.fontStyle = t.italic ? 'italic' : 'normal';
      txt.style.textDecoration = [t.underline && 'underline', t.strike && 'line-through'].filter(Boolean).join(' ') || 'none';
      txt.style.textTransform = { upper: 'uppercase', lower: 'lowercase', title: 'capitalize' }[t.caps] || 'none';
      txt.style.textAlign = t.align;
      if (t.align === 'justify') txt.style.textAlignLast = 'center';
      txt.style.lineHeight = t.lineHeight;
      txt.style.letterSpacing = t.letterSpacing * U + 'px';
      const shadow = t.shadow.on ? `${t.shadow.x * U}px ${t.shadow.y * U}px ${t.shadow.blur * U}px ${rgba(t.shadow.color, t.shadow.alpha)}` : '';
      if (t.fillMode === 'gradient' || (t.fillMode === 'media' && t.media)) {
        txt.style.backgroundImage = t.fillMode === 'gradient'
          ? `linear-gradient(${t.gradient.angle}deg, ${t.gradient.from}, ${t.gradient.to})`
          : `url("${fileUrl(t.media)}")`;
        txt.style.backgroundSize = 'cover'; txt.style.backgroundPosition = 'center';
        txt.style.webkitBackgroundClip = 'text'; txt.style.backgroundClip = 'text';
        txt.style.color = 'transparent';
        if (shadow) txt.style.filter = `drop-shadow(${shadow})`;   // text-shadow would show through clipped glyphs
      } else {
        txt.style.color = t.color;
        if (shadow) txt.style.textShadow = shadow;
      }
      if (t.stroke.on) { txt.style.webkitTextStroke = `${t.stroke.width * U}px ${t.stroke.color}`; txt.style.paintOrder = 'stroke fill'; }
      if (p.parts) {
        p.parts.forEach((part, i) => {
          if (p.showNumbers && part.n != null) {
            const sup = document.createElement('sup'); sup.textContent = part.n; sup.className = 'ps-vnum'; txt.appendChild(sup);
          }
          txt.appendChild(document.createTextNode(part.text + (i < p.parts.length - 1 ? ' ' : '')));
        });
      } else {
        txt.textContent = p.text;
      }
      inner.appendChild(txt);
      el.appendChild(box);

      // ----- Scripture reference -----
      if (p.reference && r.show) {
        const ref = document.createElement('div');
        ref.textContent = p.reference;
        ref.style.fontFamily = txt.style.fontFamily;
        ref.style.color = t.fillMode === 'color' ? t.color : t.gradient.from;
        ref.style.fontSize = r.size * U + 'px';
        if (r.position === 'below') { ref.className = 'ps-ref-in'; ref.style.textAlign = t.align === 'justify' ? 'center' : t.align; inner.appendChild(ref); }
        else { ref.className = 'ps-ref ' + (r.position === 'top' ? 'top' : 'bottom'); el.appendChild(ref); }
      }
      const max = Math.round(t.size * U);
      if (t.scaling === 'none') txt.style.fontSize = max + 'px';
      else autoFit(inner, txt, max, !p.parts && /\n/.test(p.text));
    }

    function autoFit(box, txt, max, keepLines) {
      // Song lyrics: keep each written line on one line if that still gives a readable size
      if (keepLines) {
        txt.style.whiteSpace = 'pre';
        const size = search(box, txt, max);
        if (size >= max * 0.6) { txt.style.fontSize = size + 'px'; return; }
        txt.style.whiteSpace = '';
      }
      txt.style.fontSize = search(box, txt, max) + 'px';
    }
    function search(box, txt, max) {
      let lo = Math.max(8, Math.round(16 * U)), hi = max, best = lo;
      const cs = getComputedStyle(box);
      const ref = box.querySelector('.ps-ref-in');
      const bw = box.clientWidth - parseFloat(cs.paddingLeft) - parseFloat(cs.paddingRight);
      const bh = box.clientHeight - parseFloat(cs.paddingTop) - parseFloat(cs.paddingBottom) - (ref ? ref.offsetHeight : 0);
      while (lo <= hi) {
        const mid = (lo + hi) >> 1;
        txt.style.fontSize = mid + 'px';
        if (txt.scrollHeight <= bh && txt.scrollWidth <= bw) { best = mid; lo = mid + 1; } else hi = mid - 1;
      }
      return best;
    }

    function show(p) {
      current = p;
      const black = stage.querySelector('.ps-black');
      black.classList.toggle('on', !!(p && p.black));
      const dur = opts.instant ? 0 : (settings.transition ?? 400);
      const next = layers[1 - front], prev = layers[front];
      next.style.transition = prev.style.transition = `opacity ${dur}ms ease`;
      black.style.transition = `opacity ${dur}ms ease`;
      buildSlide(next, p && !p.hideText ? p : null);
      next.style.opacity = 1; prev.style.opacity = 0;
      front = 1 - front;
    }

    function setSettings(s) {
      settings = s || {};
      applySize();
      applyBackground();
      if (current) { const c = current; current = null; const saved = settings.transition; settings.transition = 0; show(c); settings.transition = saved; }
    }

    return { show, setSettings, fit, setMedia, mediaCtl, mediaVideo, size: () => ({ W, H }) };
  }

  root.SlideRenderer = { create, fileUrl, RESOLUTIONS, resolve, detectLang, CJK_FALLBACK, DEFAULT_THEME, PRESETS, normTheme, themeFromLegacy, merge, clone };
})(window);
