// Stage display: layouts, timer, clock, operator messages, slide notes.
const $ = (s, el = document) => el.querySelector(s);
let live = null, st = { layout: 'standard', timer: null, message: { text: '', on: false, flash: false } };
let settings = {};
let curR = null, nextR = null, media = null;

const LAYOUTS = {
  standard: `
    <div class="bar"><div class="title"></div><div class="timer"></div><div class="clock"></div></div>
    <div class="msg off"></div>
    <div class="box cur"><div class="lbl y">Current</div><div class="fit"><div class="curtext"></div></div><div class="notes"></div></div>
    <div class="box next"><div class="lbl">Next</div><div class="fit"><div class="nexttext"></div></div></div>`,
  slides: `
    <div class="bar"><div class="title"></div><div class="timer"></div><div class="clock"></div></div>
    <div class="msg off"></div>
    <div class="slidebox cur"><div class="lbl y">Current slide</div><div class="curslide"></div></div>
    <div class="slidebox"><div class="lbl">Next slide</div><div class="nextslide"></div></div>
    <div class="notes"></div>`,
  lyrics: `
    <div class="msg off"></div>
    <div class="cornerinfo"><span class="timer"></span><span class="clock"></span></div>
    <div class="box cur center"><div class="fit"><div class="curtext"></div></div></div>
    <div class="nextline"></div>`,
  speaker: `
    <div class="msg off"></div>
    <div class="bigtimes"><div class="timer"></div><div class="clock"></div></div>
    <div class="box cur center"><div class="fit"><div class="curtext"></div></div><div class="notes"></div></div>
    <div class="foot"><span class="title"></span><span class="nextline"></span></div>`
};

function setLayout(name) {
  if (!LAYOUTS[name]) name = 'standard';
  if (document.body.className === name && $('#root').children.length) return;
  document.body.className = name;
  $('#root').innerHTML = LAYOUTS[name];
  curR = nextR = null;
  if ($('.curslide')) { curR = SlideRenderer.create($('.curslide'), { instant: true, matchAspect: true }); curR.setSettings(settings); curR.setMedia(media); }
  if ($('.nextslide')) { nextR = SlideRenderer.create($('.nextslide'), { instant: true, noVideo: true, matchAspect: true }); nextR.setSettings(settings); }
  renderMessage(); renderLive(); tick();
}

// Largest font that fits the element's flex box
function fitText(el, max) {
  if (!el) return;
  const box = el.parentElement;
  let lo = 12, hi = max, best = lo;
  while (lo <= hi) {
    const mid = (lo + hi) >> 1; el.style.fontSize = mid + 'px';
    if (el.scrollHeight <= box.clientHeight && el.scrollWidth <= box.clientWidth) { best = mid; lo = mid + 1; } else hi = mid - 1;
  }
  el.style.fontSize = best + 'px';
}

function renderLive() {
  const p = live || {};
  const hidden = p.hideText || p.black;
  const cur = hidden ? '' : (p.text || '');
  const vh = innerHeight / 100;
  const set = (sel, v) => document.querySelectorAll(sel).forEach(e => { e.textContent = v; });
  set('.curtext', cur);
  const lang = p.lang || SlideRenderer.detectLang(cur);
  document.querySelectorAll('.curtext, .nexttext, .nextline').forEach(e => { e.lang = lang || ''; e.style.wordBreak = lang === 'ko' ? 'keep-all' : ''; });
  set('.nexttext', p.nextText || '');
  set('.nextline', p.nextText ? '▸ ' + p.nextText.split('\n')[0] : '');
  document.querySelectorAll('.notes').forEach(e => { e.textContent = p.notes || ''; });
  document.querySelectorAll('.title').forEach(e => {
    e.textContent = p.label || '';
    if (p.position) { const s = document.createElement('small'); s.textContent = p.position; e.appendChild(s); }
  });
  const layout = document.body.className;
  fitText($('.curtext'), layout === 'lyrics' ? 22 * vh : layout === 'speaker' ? 7 * vh : 13 * vh);
  fitText($('.nexttext'), 7 * vh);
  if (curR) curR.show(hidden ? { text: '' } : p);
  if (nextR) nextR.show(p.nextText ? { text: p.nextText } : { text: '' });
}

function tick() {
  const now = new Date();
  document.querySelectorAll('.clock').forEach(e => { e.textContent = StageTimer.clock(now, settings.clock24, I18N.locale()); });
  const t = st.timer;
  document.querySelectorAll('.timer').forEach(e => {
    e.className = 'timer';
    if (!t || t.mode === 'off') { e.classList.add('none'); e.textContent = ''; return; }
    const v = StageTimer.value(t, now.getTime());
    e.textContent = StageTimer.format(v);
    if (t.mode !== 'countup') {
      if (v < 0) e.classList.add('over');
      else if (v <= 60) e.classList.add('warn');
    }
    if (!t.running && t.mode !== 'totime') e.classList.add('idle');
  });
}

function renderMessage() {
  const m = st.message || {};
  const el = $('#root .msg');
  if (!el) return;
  el.textContent = m.text || '';
  el.classList.toggle("off", !(m.on && m.text));
  el.classList.toggle('flash', !!m.flash);
}

api.on('live', p => { live = p; renderLive(); });
api.on('media', m => { media = m; curR?.setMedia(m); });
api.on('media-ctl', c => curR?.mediaCtl(c));
api.on('settings', s => { settings = s || {}; if (I18N.lang !== (settings.lang || 'en')) I18N.setLang(settings.lang || 'en'); curR?.setSettings(settings); nextR?.setSettings(settings); tick(); });
api.on('stage', s => { st = s || st; setLayout(st.layout); renderMessage(); renderLive(); tick(); });
addEventListener('resize', () => renderLive());
setInterval(tick, 250);
document.addEventListener('keydown', e => {
  if (['ArrowRight', 'ArrowDown', 'PageDown', ' '].includes(e.key)) api.nav('next');
  if (['ArrowLeft', 'ArrowUp', 'PageUp'].includes(e.key)) api.nav('prev');
});
I18N.setLang('en');
setLayout('standard');
api.ready();
