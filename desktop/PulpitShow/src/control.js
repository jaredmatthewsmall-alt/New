// PulpitShow - control window (ProPresenter-style layout)
const $ = (s, el = document) => el.querySelector(s);
const $$ = (s, el = document) => [...el.querySelectorAll(s)];
const esc = s => String(s ?? '').replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const uid = () => Math.random().toString(36).slice(2, 10);
const today = () => { const d = new Date(); return `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`; };
const VIDEO_RE = /\.(mp4|webm|mov|m4v|mkv|avi)$/i;
const baseName = p => String(p).split(/[\\/]/).pop();

const state = {
  store: null,
  bibles: [], bible: null, bibleCache: {}, index: null,
  plId: null,            // selected playlist
  itemIdx: -1,           // selected item in that playlist (-1 = something opened outside the playlist)
  cur: null,             // what the centre shows: { kind, key, title, ...source }
  slides: [],            // slides of cur
  live: null,            // { key, idx }
  lastPayload: null, black: false, hidden: false,
  media: null,           // live media layer { path, type, loop, name, id }
  bv: { book: 0, chapter: 1, sel: null, anchor: null },   // Bible drawer
  drawer: 'media', folderId: null,
  outputOpen: false, stageOpen: false
};
const S = () => state.store.settings;
let saveTimer = null;
function save() { clearTimeout(saveTimer); saveTimer = setTimeout(() => api.saveStore(state.store), 300); }
const ask = m => confirm(I18N.t(m));
function toast(msg) { const t = $('#toast'); t.textContent = I18N.t(msg); t.classList.add('show'); clearTimeout(t._h); t._h = setTimeout(() => t.classList.remove('show'), 2200); }
const playlist = () => state.store.playlists.find(p => p.id === state.plId) || state.store.playlists[0];
const folder = () => state.store.media.find(f => f.id === state.folderId) || state.store.media[0];

// ================= LIVE OUTPUT =================
const preview = SlideRenderer.create($('#livePreview'), { matchAspect: true });

function sendLive(payload) {
  state.lastPayload = payload;
  const p = { ...payload, black: state.black, hideText: state.hidden };
  api.live(p);
  preview.show(p);
  $('#liveLabel').textContent = payload.label || (state.media ? state.media.name : '');
  $('#btnBlack').classList.toggle('on', state.black);
  $('#btnClearText').classList.toggle('on', state.hidden);
  markLive();
}
function setMedia(m) {
  state.media = m ? { ...m, stamp: Date.now() } : null;
  api.media(state.media);
  preview.setMedia(state.media);
  $('#btnClearMedia').classList.toggle('on', !!m);
  $('#btnLogo').classList.toggle('on', !!(m && m.logo));
  if (!state.lastPayload?.label) $('#liveLabel').textContent = m ? m.name : '';
  markLive();
}
function triggerMedia(file, fld) {
  const fg = (fld?.mode || 'foreground') === 'foreground';
  const m = { id: file.id, path: file.path, type: file.type, name: file.name, loop: fg ? !!fld?.loop : true };
  setMedia(m);
  if (fg) { state.live = null; state.hidden = false; sendLive({ text: '', label: file.name }); }
}

function goLive(i) {
  const sl = state.slides[i];
  if (!sl || !state.cur) return;
  state.live = { key: state.cur.key, idx: i };
  if (sl.media) { triggerMedia(sl.media, { mode: sl.media.mode || 'foreground', loop: sl.media.loop }); state.live = { key: state.cur.key, idx: i }; markLive(); return; }
  state.hidden = false;
  if (state.media?.logo) setMedia(null);
  sendLive({
    type: state.cur.kind, text: sl.text, parts: sl.parts, showNumbers: sl.showNumbers, reference: sl.reference, lang: sl.lang, theme: itemTheme(),
    notes: sl.notes || '', position: `${i + 1} / ${state.slides.length}`,
    label: sl.liveLabel || `${state.cur.title}${sl.label ? ' — ' + sl.label : ''}`,
    nextText: state.slides[i + 1]?.text || ''
  });
  if (state.cur.kind === 'bible') paintVerseLive();
}
function markLive() {
  $$('.card.live').forEach(e => e.classList.remove('live'));
  const L = state.live;
  if (L && state.cur && L.key === state.cur.key) {
    const el = $(`.card[data-i="${L.idx}"]`); el?.classList.add('live'); el?.scrollIntoView({ block: 'nearest' });
  }
  $$('.mcard').forEach(e => e.classList.toggle('live', !!state.media && e.dataset.id === state.media.id));
  $$('#items .prow').forEach(e => e.classList.toggle('live', !!L && L.key === 'pl:' + e.dataset.id));
}

function nav(dir) {
  if (dir === 'black') return toggleBlack();
  if (dir === 'clear') return toggleHide();
  const d = dir === 'next' ? 1 : -1;
  if (!state.cur) return;
  const onThis = state.live && state.live.key === state.cur.key;
  const i = onThis ? state.live.idx + d : (d > 0 ? 0 : state.slides.length - 1);
  if (i >= 0 && i < state.slides.length) return goLive(i);
  const pl = playlist();
  if (d > 0 && state.itemIdx >= 0 && state.itemIdx < pl.items.length - 1) { openItem(state.itemIdx + 1); return goLive(0); }
  if (d < 0 && state.itemIdx > 0) { openItem(state.itemIdx - 1); return goLive(state.slides.length - 1); }
  // Bible opened from the drawer: carry on into the next/previous chapter
  if (state.cur.kind === 'bible' && state.itemIdx < 0) {
    const b = state.bible.books[state.cur.book];
    const c = state.cur.chapter + d;
    if (c >= 1 && c <= b.chapters.length) { openPassage(state.cur.book, c, null, null, { browse: true }); goLive(d > 0 ? 0 : state.slides.length - 1); }
  }
}
function toggleBlack() { state.black = !state.black; sendLive(state.lastPayload || { text: '' }); }
function toggleHide() { state.hidden = !state.hidden; sendLive(state.lastPayload || { text: '' }); }
function clearAll() { state.black = false; state.hidden = false; state.live = null; setMedia(null); sendLive({ text: '', label: '' }); }
function toggleLogo() {
  if (state.media?.logo) { setMedia(null); state.hidden = false; return sendLive(state.lastPayload || { text: '' }); }
  if (!S().logo) { toast('Choose a logo in Settings first.'); return; }
  setMedia({ id: 'logo', path: S().logo, type: VIDEO_RE.test(S().logo) ? 'video' : 'image', name: 'Logo', loop: true, logo: true });
  state.hidden = true; sendLive(state.lastPayload || { text: '' });
}

// Media playback readout (countdown videos etc.)
setInterval(() => {
  const v = preview.mediaVideo();
  $('#mediaStatus').classList.toggle('hidden', !v);
  if (!v || !v.duration) return;
  $('#mediaProg').style.width = (100 * v.currentTime / v.duration) + '%';
  $('#mediaTime').textContent = '−' + StageTimer.format(Math.max(0, Math.ceil(v.duration - v.currentTime)));
}, 250);

// ================= SLIDES (centre) =================
function parseSlides(text) {
  const blocks = String(text || '').replace(/\r/g, '').split(/\n\s*\n/).map(b => b.trim()).filter(Boolean);
  const slides = [];
  let carry = '';
  for (const block of blocks) {
    const lines = block.split('\n');
    const m = lines[0].match(/^\s*\[?\s*((verse|chorus|refrain|bridge|pre-?chorus|tag|intro|outro|ending|interlude|v|c|b)\s*\d*)\s*\]?\s*:?\s*$/i);
    let label = carry;
    if (m) { label = m[1].replace(/^v(\d)/i, 'Verse $1').replace(/^c(\d?)$/i, 'Chorus $1').trim(); lines.shift(); }
    const notes = lines.filter(l => /^\s*\/\//.test(l)).map(l => l.replace(/^\s*\/\/\s?/, ''));
    const shown = lines.filter(l => !/^\s*\/\//.test(l));
    if (!shown.length && !notes.length) { carry = label; continue; }
    carry = '';
    slides.push({ label, text: shown.join('\n'), notes: notes.join('\n') });
  }
  return slides;
}
function bibleSlides(book, chapter, start, end, oneSlide) {
  const b = state.bible.books[book];
  const ch = b.chapters[chapter - 1] || [];
  start = Math.max(1, start || 1); end = Math.min(ch.length, end || ch.length);
  const size = oneSlide ? end - start + 1 : Math.max(1, Number(S().versesPerSlide) || 1);
  const out = [];
  for (let v = start; v <= end; v += size) {
    const verses = [];
    for (let k = v; k <= Math.min(end, v + size - 1); k++) if (ch[k - 1]) verses.push({ c: chapter, v: k, text: ch[k - 1] });
    if (!verses.length) continue;
    const ref = BibleRef.label(b.name, verses);
    out.push({
      label: ref.replace(b.name + ' ', ''), liveLabel: ref, v1: verses[0].v, v2: verses[verses.length - 1].v,
      text: verses.map(x => x.text).join(' '), parts: verses.map(x => ({ n: x.v, text: x.text })),
      showNumbers: !!S().verseNumbers && verses.length > 1, reference: `${ref}  ·  ${state.bible.id}`, lang: state.bible.lang || ''
    });
  }
  return out;
}

let thumbs = [];
function renderSlides() {
  const box = $('#slides');
  thumbs = [];
  const isBible = state.cur?.kind === 'bible';
  $$('.bibleopt').forEach(e => e.classList.toggle('hidden', !isBible));
  if (!state.cur) { box.innerHTML = `<div class="empty">${welcomeText()}</div>`; return; }
  $('#itemTitle').textContent = state.cur.title + (state.cur.sub ? '  ·  ' + state.cur.sub : '');
  $('#btnAddPlaylist').classList.toggle('hidden', state.itemIdx >= 0);
  $('#slideHint').textContent = `${state.slides.length} slide${state.slides.length === 1 ? '' : 's'}`;
  box.innerHTML = state.slides.map((s, i) => `<div class="card" data-i="${i}"><div class="thumb"></div>${s.notes ? '<span class="note" title="Stage note">✎</span>' : ''}<div class="cap" data-noi18n><span class="n">${i + 1}</span><span class="l">${esc(s.label || (s.media ? s.media.name : ''))}</span></div></div>`).join('') ||
    `<div class="empty">${I18N.html('emptySlides')}</div>`;
  const st = { ...S(), autoSize, transition: 0 };
  const th = itemTheme();
  $$('.card', box).forEach(el => {
    const i = +el.dataset.i, sl = state.slides[i];
    const r = SlideRenderer.create($('.thumb', el), { instant: true, noVideo: true, matchAspect: true });
    r.setSettings(st);
    if (sl.media) r.setMedia(sl.media); else r.show({ text: sl.text, parts: sl.parts, showNumbers: sl.showNumbers, reference: sl.reference, lang: sl.lang, theme: th });
    thumbs.push(r);
    el.onclick = () => goLive(i);
  });
  markLive();
}
let settingsTimer = null;
function settingsChanged() { clearTimeout(settingsTimer); settingsTimer = setTimeout(() => { if (state.cur) rebuildCur(); }, 250); }
function welcomeText() { return I18N.html('welcome'); }
function welcomeTextEn() {
  return `Pick a <b>playlist item</b> on the left, a passage in the <b>Bible</b> drawer below, or a <b>song</b>.<br>
    <kbd>→</kbd>/<kbd>Space</kbd> next · <kbd>←</kbd> previous · <kbd>B</kbd> black · <kbd>C</kbd> clear slide · <kbd>M</kbd> clear media · <kbd>L</kbd> logo · <kbd>Esc</kbd> clear all · <kbd>F5</kbd> output · <kbd>Ctrl+F</kbd> Bible`;
}

// What an "item" is: playlist entries and things opened ad hoc share this shape
function slidesFor(it) {
  if (it.type === 'bible') return bibleSlides(it.book, it.chapter, it.start, it.end, it.oneSlide);
  if (it.type === 'song') { const s = state.store.songs.find(x => x.id === it.songId); return s ? parseSlides(s.lyrics) : []; }
  if (it.type === 'text') return parseSlides(it.text);
  if (it.type === 'media') return [{ label: it.title, media: { id: it.fileId || it.id, path: it.path, type: it.mediaType, name: it.title, mode: it.mode || 'foreground', loop: !!it.loop } }];
  return [];
}
function itemTitle(it) {
  if (it.type === 'song') return state.store.songs.find(x => x.id === it.songId)?.title || it.title || 'Missing song';
  return it.title;
}
function openItem(idx) {
  const it = playlist().items[idx]; if (!it) return;
  state.itemIdx = idx;
  if (it.type === 'bible' && it.bibleId && it.bibleId !== state.bible.id && state.bibleCache[it.bibleId]) state.bible = state.bibleCache[it.bibleId];
  state.cur = { kind: it.type, key: 'pl:' + it.id, title: itemTitle(it), item: it, sub: it.type === 'bible' ? state.bible.id : (it.type === 'song' ? state.store.songs.find(x => x.id === it.songId)?.author : '') };
  if (it.type === 'bible') Object.assign(state.cur, { book: it.book, chapter: it.chapter });
  state.slides = slidesFor(it);
  renderItems(); renderSlides();
}
function openAdhoc(item, key, title, sub) {
  state.itemIdx = -1;
  state.cur = { kind: item.type, key, title, item, sub };
  if (item.type === 'bible') Object.assign(state.cur, { book: item.book, chapter: item.chapter });
  state.slides = slidesFor(item);
  renderItems(); renderSlides();
}
function rebuildCur() {
  if (!state.cur) return;
  state.slides = slidesFor(state.cur.item);
  if (state.itemIdx >= 0) state.cur.title = itemTitle(state.cur.item);
  renderSlides();
}
function addCurToPlaylist() {
  const c = state.cur; if (!c) return toast('Open something first.');
  const it = { ...c.item, id: uid() };
  if (it.type === 'song') it.title = itemTitle(it);
  playlist().items.push(it); save();
  state.itemIdx = playlist().items.length - 1;
  state.cur.key = 'pl:' + it.id; state.cur.item = it;
  renderItems(); renderPlaylists(); renderSlides();
  toast(`Added “${itemTitle(it)}” to ${playlist().name}`);
}

// ================= PLAYLISTS (left) =================
function renderPlaylists() {
  const box = $('#playlists');
  box.innerHTML = state.store.playlists.map(p => `<div class="prow ${p.id === state.plId ? 'active' : ''}" data-id="${p.id}"><span class="ic pl">▤</span><span class="t" data-noi18n>${esc(p.name)}</span><span class="tag">${p.items.length}</span><button class="ico x" title="Delete playlist">✕</button></div>`).join('');
  $$('.prow', box).forEach(el => {
    const id = el.dataset.id;
    el.onclick = (e) => {
      if (e.target.classList.contains('x')) {
        const p = state.store.playlists.find(x => x.id === id);
        if (!ask(`Delete the playlist “${p.name}”?`)) return;
        state.store.playlists = state.store.playlists.filter(x => x.id !== id);
        if (!state.store.playlists.length) state.store.playlists.push({ id: uid(), name: today(), items: [] });
        if (state.plId === id) { state.plId = state.store.playlists[0].id; state.itemIdx = -1; }
        save(); renderPlaylists(); renderItems(); return;
      }
      if (state.plId !== id) { state.plId = id; state.store.currentPlaylist = id; state.itemIdx = -1; save(); renderPlaylists(); renderItems(); }
    };
    el.ondblclick = () => inlineRename(el, state.store.playlists.find(x => x.id === id), 'name', () => { save(); renderPlaylists(); });
  });
}
function inlineRename(row, obj, field, done) {
  const t = $('.t', row);
  const inp = document.createElement('input'); inp.className = 'rename'; inp.value = obj[field];
  t.replaceWith(inp); inp.focus(); inp.select();
  const finish = (ok) => { if (ok && inp.value.trim()) obj[field] = inp.value.trim(); done(); };
  inp.onkeydown = e => { e.stopPropagation(); if (e.key === 'Enter') finish(true); if (e.key === 'Escape') finish(false); };
  inp.onblur = () => finish(true);
  inp.onclick = e => e.stopPropagation();
}
const TYPE_ICON = { bible: '📖', song: '♪', text: 'T', media: '🖼' };
const TYPE_TAG = { bible: 'Bible', song: 'Song', text: 'Text', media: 'Media' };
let dragFrom = -1;
function renderItems() {
  const pl = playlist(), box = $('#items');
  $('#itemCount').textContent = `${pl.items.length} item${pl.items.length === 1 ? '' : 's'}`;
  box.innerHTML = pl.items.map((it, i) => `<div class="prow ${i === state.itemIdx ? 'active' : ''}" draggable="true" data-i="${i}" data-id="${it.id}"><span class="ic">${TYPE_ICON[it.type] || '•'}</span><span class="t" data-noi18n>${esc(itemTitle(it))}</span><span class="tag">${TYPE_TAG[it.type] || ''}</span><button class="ico x" title="Remove from playlist">✕</button></div>`).join('') ||
    `<div class="empty">${I18N.html('emptyPlaylist')}</div>`;
  $$('.prow', box).forEach(el => {
    const i = +el.dataset.i;
    el.onclick = (e) => {
      if (e.target.classList.contains('x')) {
        pl.items.splice(i, 1);
        if (state.itemIdx === i) { state.itemIdx = -1; } else if (state.itemIdx > i) state.itemIdx--;
        save(); renderItems(); renderPlaylists(); return;
      }
      openItem(i);
    };
    el.ondblclick = (e) => { if (!e.target.classList.contains('x')) { openItem(i); goLive(0); } };
    el.ondragstart = (e) => { dragFrom = i; e.dataTransfer.effectAllowed = 'move'; };
    el.ondragover = (e) => { e.preventDefault(); const after = e.offsetY > el.clientHeight / 2; el.classList.toggle('drop-after', after); el.classList.toggle('drop-before', !after); };
    el.ondragleave = () => el.classList.remove('drop-after', 'drop-before');
    el.ondrop = (e) => {
      e.preventDefault(); el.classList.remove('drop-after', 'drop-before');
      if (dragFrom < 0) return;
      let to = i + (e.offsetY > el.clientHeight / 2 ? 1 : 0);
      const selId = pl.items[state.itemIdx]?.id;
      const [moved] = pl.items.splice(dragFrom, 1);
      if (dragFrom < to) to--;
      pl.items.splice(to, 0, moved);
      state.itemIdx = selId ? pl.items.findIndex(x => x.id === selId) : -1;
      dragFrom = -1; save(); renderItems();
    };
  });
  markLive();
}

// ================= MEDIA =================
function renderFolders() {
  const box = $('#folders');
  box.innerHTML = state.store.media.map(f => `<div class="prow ${f.id === folder()?.id && state.drawer === 'media' ? 'active' : ''}" data-id="${f.id}"><span class="ic">🗀</span><span class="t">${esc(f.name)}</span><span class="tag">${f.files.length}</span><button class="ico x" title="Delete folder">✕</button></div>`).join('');
  $$('.prow', box).forEach(el => {
    const id = el.dataset.id;
    el.onclick = (e) => {
      if (e.target.classList.contains('x')) {
        const f = state.store.media.find(x => x.id === id);
        if (!ask(`Delete the media folder “${f.name}”? The files stay on your computer.`)) return;
        state.store.media = state.store.media.filter(x => x.id !== id); save();
        if (state.folderId === id) state.folderId = state.store.media[0]?.id || null;
        renderFolders(); renderMedia(); return;
      }
      state.folderId = id; setDrawer('media'); renderFolders();
    };
    el.ondblclick = () => inlineRename(el, state.store.media.find(x => x.id === id), 'name', () => { save(); renderFolders(); renderDrawerTools(); });
  });
}
function renderMedia() {
  const f = folder(), box = $('#mediaGrid');
  if (!f) { box.innerHTML = '<div class="empty">Create a media folder on the left with ＋.</div>'; return; }
  box.innerHTML = f.files.map(m => `<div class="mcard" data-id="${m.id}">
      ${m.type === 'video' ? `<video class="mt" preload="metadata" muted src="${esc(SlideRenderer.fileUrl(m.path))}#t=1"></video><span class="vid">▶ <span class="dur"></span></span>` : `<img class="mt" loading="lazy" src="${esc(SlideRenderer.fileUrl(m.path))}">`}
      <div class="cap" data-noi18n><span class="t">${esc(m.name)}</span></div>
      <div class="acts"><button data-a="add" title="Add to playlist">＋</button><button data-a="del" title="Remove from folder">✕</button></div></div>`).join('') ||
    `<div class="empty">${I18N.html('emptyMedia', { name: esc(f.name) })}</div>`;
  $$('.mcard', box).forEach(el => {
    const m = f.files.find(x => x.id === el.dataset.id);
    const v = $('video', el);
    if (v) v.onloadedmetadata = () => { $('.dur', el).textContent = StageTimer.format(Math.round(v.duration)); };
    el.onclick = (e) => {
      const a = e.target.dataset?.a;
      if (a === 'del') { f.files = f.files.filter(x => x.id !== m.id); save(); renderMedia(); renderFolders(); return; }
      if (a === 'add') {
        playlist().items.push({ id: uid(), type: 'media', title: m.name, path: m.path, mediaType: m.type, fileId: m.id, mode: f.mode || 'foreground', loop: !!f.loop });
        save(); renderItems(); renderPlaylists(); toast(`Added “${m.name}” to ${playlist().name}`); return;
      }
      triggerMedia(m, f);
    };
  });
  markLive();
}
async function addMediaFiles() {
  const f = folder(); if (!f) return;
  const paths = await api.pickMedia(true); if (!paths || !paths.length) return;
  for (const p of paths) f.files.push({ id: uid(), path: p, name: baseName(p).replace(/\.[^.]+$/, ''), type: VIDEO_RE.test(p) ? 'video' : 'image' });
  save(); renderMedia(); renderFolders();
}

// ================= DRAWER =================
function setDrawer(d) {
  state.drawer = d;
  $$('.dtabs > button').forEach(b => b.classList.toggle('active', b.dataset.d === d));
  $$('.dpane').forEach(p => p.classList.toggle('hidden', p.id !== 'd-' + d));
  $('#tBible').classList.toggle('active', d === 'bible');
  $('#tMedia').classList.toggle('active', d === 'media');
  $('#tSongs').classList.toggle('active', d === 'songs');
  renderDrawerTools();
  if (d === 'media') renderMedia();
  if (d === 'songs') renderSongList();
  renderFolders();
}
function renderDrawerTools() {
  const t = $('#drawerTools');
  if (state.drawer === 'media' && folder()) {
    const f = folder();
    t.innerHTML = `<span class="hint">Click media to show it ·</span>
      <select id="folderMode" title="What clicking media in this folder does">
        <option value="foreground">Full screen (clears slide text)</option>
        <option value="background">Background (behind slide text)</option>
      </select>
      <label class="chk"><input type="checkbox" id="folderLoop"> Loop videos</label>
      <button id="btnAddMedia" class="small primary">＋ Add files</button>`;
    $('#folderMode').value = f.mode || 'foreground';
    $('#folderLoop').checked = f.mode === 'background' ? true : !!f.loop;
    $('#folderLoop').disabled = f.mode === 'background';
    $('#folderMode').onchange = e => { f.mode = e.target.value; save(); renderDrawerTools(); };
    $('#folderLoop').onchange = e => { f.loop = e.target.checked; save(); };
    $('#btnAddMedia').onclick = addMediaFiles;
  } else if (state.drawer === 'bible') {
    t.innerHTML = `<button id="btnBibleAdd" class="small primary" title="Add the selected passage to the playlist">＋ Add passage to playlist</button>`;
    $('#btnBibleAdd').onclick = () => {
      const { book, chapter, sel } = state.bv;
      openPassage(book, chapter, sel ? sel[0] : null, sel ? sel[1] : null, { oneSlide: sel && state.bv.oneSlide });
      addCurToPlaylist();
    };
  } else t.innerHTML = '';
}

// ================= BIBLE =================
async function loadBible(id) {
  if (!state.bibleCache[id]) state.bibleCache[id] = await api.loadBible(id);
  state.bible = state.bibleCache[id];
  state.bible.id = state.bible.id || id;
  state.bible.lang = state.bible.lang || state.bibles.find(b => b.id === id)?.lang || '';
  state.index = null;
  renderBooks();
  showChapter(state.bv.book, state.bv.chapter);
  if (state.cur?.kind === 'bible') rebuildCur();
}
function openPassage(book, chapter, start, end, opts = {}) {
  const b = state.bible.books[book];
  const len = b.chapters[chapter - 1].length;
  const s = start || 1, e = end || (start ? start : len);
  const whole = !start || opts.browse;
  const item = { type: 'bible', bibleId: state.bible.id, book, chapter, start: whole ? 1 : s, end: whole ? len : e, oneSlide: !!opts.oneSlide };
  item.title = whole ? `${b.name} ${chapter}` : `${b.name} ${chapter}:${s}${e > s ? '-' + e : ''}`;
  openAdhoc(item, `bible:${state.bible.id}:${book}:${chapter}:${item.start}:${item.end}:${item.oneSlide ? 1 : 0}`, item.title, state.bible.name);
  if (state.bv.book !== book || state.bv.chapter !== chapter) showChapter(book, chapter);
}
function renderBooks(selected = null) {
  const bb = $('#bookBrowser');
  if (selected != null) {
    const b = state.bible.books[selected];
    bb.innerHTML = `<div class="row"><button id="backBooks" class="small">◀ Books</button><b style="margin-left:6px">${esc(b.name)}</b></div>
      <div class="chapters">${b.chapters.map((_, i) => `<button data-c="${i + 1}" class="${state.bv.book === selected && state.bv.chapter === i + 1 ? 'active' : ''}">${i + 1}</button>`).join('')}</div>`;
    $('#backBooks').onclick = () => renderBooks();
    $$('.chapters button', bb).forEach(btn => btn.onclick = () => { showChapter(selected, +btn.dataset.c); openPassage(selected, +btn.dataset.c, null, null, { browse: true }); renderBooks(selected); });
    return;
  }
  const short = n => isCJK(n) ? n.replace(/による福音書|人への|への|の手紙|手紙/g, '').slice(0, 5) : n.replace('Song of Solomon', 'Song').slice(0, /^\d/.test(n) ? 6 : 5);
  bb.innerHTML = `<div class="sublabel">Old Testament</div><div class="books" id="otBooks"></div><div class="sublabel">New Testament</div><div class="books" id="ntBooks"></div>`;
  state.bible.books.forEach((b, i) => {
    const btn = document.createElement('button');
    btn.textContent = short(b.name); btn.title = b.name;
    if (state.bv.book === i) btn.classList.add('active');
    btn.onclick = () => renderBooks(i);
    (i < 39 ? $('#otBooks') : $('#ntBooks')).appendChild(btn);
  });
}
function showChapter(book, chapter, sel) {
  const b = state.bible.books[book]; if (!b) return;
  chapter = Math.min(Math.max(1, chapter), b.chapters.length);
  state.bv.book = book; state.bv.chapter = chapter; state.bv.sel = sel || null; state.bv.anchor = sel ? sel[0] : null;
  $('#chapTitle').textContent = `${b.name} ${chapter}  ·  ${state.bible.id}`;
  const ch = b.chapters[chapter - 1];
  $('#verses').innerHTML = ch.map((t, i) => `<div class="verse" data-v="${i + 1}"><span class="n">${i + 1}</span><span>${esc(t)}</span></div>`).join('');
  $$('#verses .verse').forEach(el => el.onclick = (e) => {
    const v = +el.dataset.v;
    if (e.shiftKey && state.bv.anchor) {
      const a = Math.min(state.bv.anchor, v), z = Math.max(state.bv.anchor, v);
      state.bv.sel = [a, z]; state.bv.oneSlide = true; paintVerseSel();
      openPassage(book, chapter, a, z, { oneSlide: true }); goLive(0);
    } else {
      state.bv.sel = [v, v]; state.bv.anchor = v; state.bv.oneSlide = false; paintVerseSel();
      openPassage(book, chapter, null, null, { browse: true });
      const i = state.slides.findIndex(s => v >= s.v1 && v <= s.v2); goLive(Math.max(0, i));
    }
  });
  paintVerseSel(); paintVerseLive();
  if (sel) $(`#verses .verse[data-v="${sel[0]}"]`)?.scrollIntoView({ block: 'center' }); else $('#verses').scrollTop = 0;
}
function paintVerseSel() {
  $$('#verses .verse.sel').forEach(e => e.classList.remove('sel'));
  const s = state.bv.sel; if (!s) return;
  for (let v = s[0]; v <= s[1]; v++) $(`#verses .verse[data-v="${v}"]`)?.classList.add('sel');
}
function paintVerseLive() {
  $$('#verses .verse.live').forEach(e => e.classList.remove('live'));
  const L = state.live; if (!L || !state.cur || state.cur.kind !== 'bible' || L.key !== state.cur.key) return;
  if (state.cur.book !== state.bv.book || state.cur.chapter !== state.bv.chapter) return;
  const sl = state.slides[L.idx]; if (!sl) return;
  for (let v = sl.v1; v <= sl.v2; v++) $(`#verses .verse[data-v="${v}"]`)?.classList.add('live');
  $(`#verses .verse[data-v="${sl.v1}"]`)?.scrollIntoView({ block: 'nearest' });
}

let searchTimer = null, lastParsed = null, kbIndex = -1;
function handleBibleQuery(enter) {
  const q = $('#bibleSearch').value.trim();
  const hint = $('#refHint'), res = $('#searchResults');
  lastParsed = null; kbIndex = -1;
  if (!q) { hint.className = 'hint'; hint.innerHTML = I18N.html('refHint'); res.classList.add('hidden'); $('#bookBrowser').classList.remove('hidden'); return; }
  const qn = q.normalize('NFKC');
  const looksRef = /\d\s*$|\d\s*[:.,-]|\s\d|\d\s*(장|章)/.test(qn) || /^[1-3]?\s*\p{L}+\s*\d/iu.test(qn);
  const ref = looksRef ? BibleRef.parse(q) : null;
  if (ref && state.bible.books[ref.book]) {
    const b = state.bible.books[ref.book];
    if (ref.chapter > b.chapters.length) { hint.className = 'hint bad'; hint.textContent = `${b.name} has ${b.chapters.length} chapters.`; return; }
    const len = b.chapters[ref.chapter - 1].length;
    const s = ref.start || 1;
    const e = ref.endChapter ? len : (ref.end || (ref.start ? ref.start : len));
    if (s > len) { hint.className = 'hint bad'; hint.textContent = `${b.name} ${ref.chapter} has ${len} verses.`; return; }
    lastParsed = { book: ref.book, chapter: ref.chapter, start: ref.start ? s : null, end: ref.start ? Math.min(e, len) : null };
    const label = ref.start ? `${b.name} ${ref.chapter}:${s}${lastParsed.end > s ? '-' + lastParsed.end : ''}` : `${b.name} ${ref.chapter}`;
    hint.className = 'hint good';
    hint.innerHTML = I18N.html('refOk', { label: esc(label), id: esc(state.bible.id) });
    res.classList.add('hidden'); $('#bookBrowser').classList.remove('hidden');
    showChapter(ref.book, ref.chapter, lastParsed.start ? [lastParsed.start, lastParsed.end] : null);
    if (enter) {
      openPassage(ref.book, ref.chapter, lastParsed.start, lastParsed.end);
      goLive(0);
    }
    return;
  }
  const bi = BibleRef.findBook(q);
  const isBook = bi >= 0 && q.length >= 2 && state.bible.books[bi];
  const cjk = /[\u3040-\u30ff\u3400-\u9fff\uac00-\ud7af]/.test(q);
  if (q.length < (cjk ? 2 : 3)) { hint.className = 'hint'; hint.textContent = isBook ? `Book: ${state.bible.books[bi].name} — add a chapter number` : 'Keep typing…'; return; }
  keywordSearch(q, isBook ? bi : -1);
}
function buildIndex() {
  const idx = [];
  state.bible.books.forEach((b, bi) => b.chapters.forEach((ch, ci) => ch.forEach((t, vi) => idx.push([bi, ci + 1, vi + 1, ' ' + searchNorm(t) + ' ']))));
  state.index = idx;
}
// Lower-case, NFKC (full-width -> ASCII), keep letters/digits of every script
function searchNorm(t) { return String(t).normalize('NFKC').toLowerCase().replace(/[^\p{L}\p{N}' ]/gu, ' ').replace(/\s+/g, ' ').trim(); }
const isCJK = w => /[\u3040-\u30ff\u3400-\u9fff\uac00-\ud7af]/.test(w);
// Verses matching a word search: { out: [[book, chapter, verse], …] (at most `limit`), total, phrase, clean, words }
function findVerses(q, limit = 300) {
  if (!state.index) buildIndex();
  const phrase = /^["“「『].*["”」』]$/.test(q);
  const clean = searchNorm(q.replace(/["“”「」『』]/g, ''));
  // Korean/Japanese have no reliable word spaces (particles attach to words), so CJK terms match anywhere
  const words = clean.split(' ').filter(Boolean);
  const out = []; let total = 0;
  if (!words.length) return { out, total, phrase, clean, words };
  for (const row of state.index) {
    const ok = phrase ? (isCJK(clean) ? row[3].includes(clean) : row[3].includes(' ' + clean + ' '))
      : words.every(w => row[3].includes(isCJK(w) ? w : ' ' + w));
    if (ok) { total++; if (out.length < limit) out.push(row); }
  }
  return { out, total, phrase, clean, words };
}
function keywordSearch(q, bookHint) {
  const hint = $('#refHint'), res = $('#searchResults');
  const { out, total, phrase, clean, words } = findVerses(q);
  if (!words.length) return;
  const book = state.bible.books;
  const terms = (phrase ? [clean] : words).map(w => (isCJK(w) ? '' : '\\b') + w.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'));
  const re = new RegExp('(' + terms.join('|') + ')', 'giu');
  res.innerHTML = (bookHint >= 0 ? `<div class="result" data-book="${bookHint}"><b>Open</b>${esc(book[bookHint].name)}</div>` : '') +
    `<div class="count">${total.toLocaleString()} verse${total === 1 ? '' : 's'} found${total > 300 ? ' (showing 300)' : ''}</div>` +
    out.map(([b, c, v]) => `<div class="result" data-b="${b}" data-c="${c}" data-v="${v}"><b>${esc(book[b].name)} ${c}:${v}</b>${esc(book[b].chapters[c - 1][v - 1]).replace(re, '<mark>$1</mark>')}</div>`).join('');
  res.classList.remove('hidden'); $('#bookBrowser').classList.add('hidden');
  hint.className = 'hint'; hint.innerHTML = 'Click a result to open it, double-click to go live. Quotes = exact phrase.';
  $$('.result', res).forEach(el => {
    if (el.dataset.book) { el.onclick = () => { showChapter(+el.dataset.book, 1); renderBooks(+el.dataset.book); }; return; }
    const v = +el.dataset.v;
    const open = () => { showChapter(+el.dataset.b, +el.dataset.c, [v, v]); state.bv.anchor = v; };
    el.onclick = open;
    el.ondblclick = () => { open(); $(`#verses .verse[data-v="${v}"]`).click(); };
  });
}

// ================= SONGS & TEXT =================
function renderSongList() {
  const q = $('#songSearch').value.toLowerCase();
  const list = state.store.songs.filter(s => !q || s.title.toLowerCase().includes(q) || s.lyrics.toLowerCase().includes(q)).sort((a, b) => a.title.localeCompare(b.title));
  $('#songList').innerHTML = list.map(s => `<div class="song ${state.cur?.item?.songId === s.id ? 'active' : ''}" data-id="${s.id}"><span class="ic">♪</span><span class="t" data-noi18n>${esc(s.title)}<br><span class="a">${esc(s.author || '')}</span></span><button data-a="add" title="Add to playlist">＋</button><button data-a="edit" title="Edit">✎</button></div>`).join('') ||
    `<div class="empty">${I18N.html('emptySongs')}</div>`;
  $$('#songList .song').forEach(el => {
    const id = el.dataset.id;
    el.onclick = (e) => {
      const a = e.target.dataset?.a;
      if (a === 'edit') return editSong(id);
      openSong(id);
      if (a === 'add') addCurToPlaylist();
    };
    el.ondblclick = (e) => { if (!e.target.dataset?.a) editSong(id); };
  });
}
function openSong(id) {
  const s = state.store.songs.find(x => x.id === id); if (!s) return;
  openAdhoc({ type: 'song', songId: id, title: s.title }, 'song:' + id, s.title, s.author);
  renderSongList();
}
let editingId = null;
function editSong(id) {
  editingId = id;
  const s = id ? state.store.songs.find(x => x.id === id) : { title: '', author: '', lyrics: '' };
  $('#songTitle').value = s.title; $('#songAuthor').value = s.author || ''; $('#songLyrics').value = s.lyrics;
  $('#btnDeleteSong').classList.toggle('hidden', !id);
  $('#songModal').classList.remove('hidden');
  $('#songTitle').focus();
}
function saveSong() {
  const data = { title: $('#songTitle').value.trim() || 'Untitled song', author: $('#songAuthor').value.trim(), lyrics: $('#songLyrics').value };
  let id = editingId;
  if (id) Object.assign(state.store.songs.find(x => x.id === id), data);
  else { id = uid(); state.store.songs.push({ id, ...data }); }
  save(); $('#songModal').classList.add('hidden');
  if (state.cur?.item?.songId === id) { rebuildCur(); renderItems(); } else openSong(id);
  renderSongList();
}
let editingText = null;
function editText(item) {
  editingText = item || null;
  $('#textTitle').value = item ? item.title : ''; $('#textBody').value = item ? item.text : '';
  $('#btnSaveText').textContent = item ? 'Save' : 'Save to playlist';
  $('#textModal').classList.remove('hidden'); $('#textTitle').focus();
}
function saveText() {
  const title = $('#textTitle').value.trim() || 'Text', text = $('#textBody').value;
  $('#textModal').classList.add('hidden');
  if (editingText) { editingText.title = title; editingText.text = text; save(); state.cur.title = title; rebuildCur(); renderItems(); return; }
  const it = { id: uid(), type: 'text', title, text };
  playlist().items.push(it); save(); renderItems(); renderPlaylists();
  openItem(playlist().items.length - 1);
}
function editCurrent() {
  const it = state.cur?.item;
  if (!it) return toast('Open a song or text item to edit it.');
  if (it.type === 'song') return editSong(it.songId);
  if (it.type === 'text') return editText(it);
  toast('Only songs and text slides can be edited.');
}

// ================= PLAYLIST FILES =================
async function savePlaylistFile() {
  const pl = playlist();
  const songIds = new Set(pl.items.filter(i => i.type === 'song').map(i => i.songId));
  if (await api.exportShow({ app: 'PulpitShow', version: 2, playlist: pl, songs: state.store.songs.filter(s => songIds.has(s.id)) })) toast('Playlist saved');
}
async function openPlaylistFile() {
  const d = await api.importShow(); if (!d) return;
  for (const s of d.songs || []) if (!state.store.songs.some(x => x.id === s.id)) state.store.songs.push(s);
  const pl = d.playlist ? { ...d.playlist, id: uid() } : { id: uid(), name: 'Imported service', items: d.schedule || [] };
  state.store.playlists.push(pl); state.plId = pl.id; state.itemIdx = -1;
  save(); renderPlaylists(); renderItems(); toast(`Opened “${pl.name}”`);
}
// ---------- Stage display, timers, messages, macros, screens ----------
const LAYOUTS = { standard: 'Current + Next', slides: 'Slide images', lyrics: 'Lyrics (large)', speaker: 'Speaker timer' };
const stageMsg = { text: '', on: false, flash: false };

// ----- screens -----
function cfg() { return S().screens; }
function defaultScreensCfg(s) {
  return {
    audience: [{ id: 'aud1', name: 'Main Projector', display: s.outputDisplay ?? null, resolution: s.resolution || 'auto' }],
    stage: [{ id: 'stg1', name: 'Stage Screen 1', display: s.stageDisplay ?? null, layout: s.stageLayout || 'standard' }]
  };
}
function applyScreens() {
  // the first audience screen drives the preview and thumbnails
  S().resolution = cfg().audience[0]?.resolution || 'auto';
  save(); api.applyScreens(cfg()); api.settings(S());
  setTimeout(refreshAutoSize, 150);
  renderStageScreens();
}
let scrSel = null, displaysCache = [], targetsCache = {};
async function openScreens() {
  $('#settingsModal').classList.add('hidden');
  scrSel = scrSel && findScreen(scrSel) ? scrSel : cfg().audience[0]?.id;
  $('#screensModal').classList.remove('hidden');
  await renderScreens();
}
function findScreen(id) {
  for (const g of ['audience', 'stage']) { const s = cfg()[g].find(x => x.id === id); if (s) return { s, g }; }
  return null;
}
async function renderScreens() {
  displaysCache = await api.displays();
  targetsCache = await api.screenTargets();
  $('#grpAudience').checked = state.outputOpen; $('#grpStage').checked = state.stageOpen;
  const where = id => { const t = targetsCache[id]; if (t === 'window') return 'Window'; const d = displaysCache.find(x => x.id === t); return d ? `Display ${d.index}` : 'Automatic'; };
  const item = (sc, sub) => `<div class="scritem ${sc.id === scrSel ? 'active' : ''}" data-id="${sc.id}"><b>${esc(sc.name)}</b><span>${sub} · ${where(sc.id)}</span></div>`;
  $('#audList').innerHTML = cfg().audience.map(sc => item(sc, resLabel(sc.resolution))).join('') || '<div class="empty">No audience screens</div>';
  $('#stgList').innerHTML = cfg().stage.map(sc => item(sc, LAYOUTS[sc.layout] || 'Stage')).join('') || '<div class="empty">No stage screens</div>';
  $$('#screensModal .scritem').forEach(el => el.onclick = () => { scrSel = el.dataset.id; renderScreens(); });
  const f = findScreen(scrSel);
  $('.scrright').classList.toggle('hidden', !f);
  if (!f) return;
  const { s, g } = f;
  $('#scrName').value = s.name;
  $('#scrInfo').textContent = `${g === 'audience' ? 'Audience screen' : 'Stage screen'} · currently ${where(s.id)}${targetsCache[s.id] && targetsCache[s.id] !== 'window' ? '' : ''}`;
  $('#scrDisplay').innerHTML = `<option value="auto">Automatic</option><option value="window">Window (for testing)</option>` +
    displaysCache.map(d => `<option value="${d.id}">${esc(d.label)}${d.control ? ' — PulpitShow controls' : ''}</option>`).join('');
  $('#scrDisplay').value = s.display == null ? 'auto' : String(s.display);
  $('#scrResWrap').classList.toggle('hidden', g !== 'audience');
  $('#scrLayoutWrap').classList.toggle('hidden', g !== 'stage');
  $('#scrRes').innerHTML = SlideRenderer.RESOLUTIONS.map(r => `<option value="${r.id}">${esc(r.label)}</option>`).join('');
  $('#scrRes').value = s.resolution || 'auto';
  $('#scrLayout').innerHTML = Object.entries(LAYOUTS).map(([k, v]) => `<option value="${k}">${v}</option>`).join('');
  $('#scrLayout').value = s.layout || 'standard';
  $('#scrRemove').disabled = g === 'audience' && cfg().audience.length === 1;
  drawMap(s);
}
function resLabel(r) { if (!r || r === 'auto') return 'Matches display'; return r.replace('x', ' × '); }
function drawMap(sel) {
  const box = $('#scrMap'), ds = displaysCache;
  if (!ds.length) { box.innerHTML = ''; return; }
  const minX = Math.min(...ds.map(d => d.bounds.x)), minY = Math.min(...ds.map(d => d.bounds.y));
  const maxX = Math.max(...ds.map(d => d.bounds.x + d.bounds.width)), maxY = Math.max(...ds.map(d => d.bounds.y + d.bounds.height));
  const W = box.clientWidth - 30, H = box.clientHeight - 30, k = Math.min(W / (maxX - minX), H / (maxY - minY));
  const ox = (box.clientWidth - (maxX - minX) * k) / 2, oy = (box.clientHeight - (maxY - minY) * k) / 2;
  const all = [...cfg().audience, ...cfg().stage];
  box.innerHTML = ds.map(d => {
    const who = all.filter(sc => targetsCache[sc.id] === d.id).map(sc => esc(sc.name));
    if (d.control) who.push('<span style="color:var(--muted)">PulpitShow controls</span>');
    return `<div class="drect ${d.control ? 'ctl' : ''} ${targetsCache[sel.id] === d.id ? 'sel' : ''}" data-id="${d.id}"
      style="left:${ox + (d.bounds.x - minX) * k + 2}px;top:${oy + (d.bounds.y - minY) * k + 2}px;width:${d.bounds.width * k - 4}px;height:${d.bounds.height * k - 4}px">
      <div class="num">${d.index}</div><div class="res">${d.size.w}×${d.size.h}${d.primary ? ' · primary' : ''}</div><div class="who">${who.join('<br>')}</div></div>`;
  }).join('');
  $$('.drect', box).forEach(el => el.onclick = () => {
    const d = ds.find(x => String(x.id) === el.dataset.id);
    if (d.control && !ask('This display shows the PulpitShow controls. Send this screen there anyway? It will cover the controls.')) return;
    sel.display = d.id; applyScreens(); renderScreens();
  });
}
function wireScreens() {
  $('#tScreens').onclick = openScreens; $('#btnScreens2').onclick = openScreens; $('#btnScreens3').onclick = openScreens;
  $('#scrDone').onclick = () => $('#screensModal').classList.add('hidden');
  $('#scrIdentify').onclick = () => api.identifyScreens();
  $('#grpAudience').onchange = e => api.screenGroup('audience', e.target.checked);
  $('#grpStage').onchange = e => api.screenGroup('stage', e.target.checked);
  const add = (g) => {
    const n = cfg()[g].length + 1;
    const sc = g === 'audience' ? { id: uid(), name: `Screen ${n}`, display: null, resolution: 'auto' } : { id: uid(), name: `Stage Screen ${n}`, display: null, layout: 'standard' };
    cfg()[g].push(sc); scrSel = sc.id; applyScreens(); renderScreens();
  };
  $('#addAudience').onclick = () => add('audience');
  $('#addStage').onclick = () => add('stage');
  $('#scrName').oninput = e => { const f = findScreen(scrSel); if (f) { f.s.name = e.target.value || 'Screen'; save(); } };
  $('#scrName').onchange = () => { applyScreens(); renderScreens(); };
  $('#scrDisplay').onchange = e => { const f = findScreen(scrSel); if (!f) return; const v = e.target.value; f.s.display = v === 'auto' ? null : v === 'window' ? 'window' : +v; applyScreens(); renderScreens(); };
  $('#scrRes').onchange = e => { const f = findScreen(scrSel); if (!f) return; f.s.resolution = e.target.value; applyScreens(); renderScreens(); };
  $('#scrLayout').onchange = e => { const f = findScreen(scrSel); if (!f) return; f.s.layout = e.target.value; applyScreens(); renderScreens(); };
  $('#scrRemove').onclick = () => {
    const f = findScreen(scrSel); if (!f || !ask(`Remove “${f.s.name}”?`)) return;
    cfg()[f.g] = cfg()[f.g].filter(x => x.id !== scrSel); scrSel = cfg().audience[0]?.id; applyScreens(); renderScreens();
  };
}
function renderStageScreens() {
  const box = $('#stageScreens');
  box.innerHTML = cfg().stage.map(sc => `<div class="srow"><span class="dot ${state.stageOpen ? 'on' : ''}"></span><span class="t">${esc(sc.name)}</span>
    <select data-id="${sc.id}">${Object.entries(LAYOUTS).map(([k, v]) => `<option value="${k}" ${sc.layout === k ? 'selected' : ''}>${v}</option>`).join('')}</select></div>`).join('') ||
    '<div class="empty">No stage screens. Add one in Screens…</div>';
  $$('select', box).forEach(sel => sel.onchange = () => { setStageLayout(sel.dataset.id, sel.value); });
}
function setStageLayout(id, layout) {
  cfg().stage.forEach(sc => { if (id === 'all' || sc.id === id) sc.layout = layout; });
  applyScreens();
}

// ----- timers -----
const T = () => state.store.timers;
function sendStage() {
  const t = T().find(x => x.id === state.store.stageTimerId);
  api.stage({ timer: t ? { ...t } : null, timerName: t?.name || '', message: { ...stageMsg } });
  $('#btnMsgShow').classList.toggle('on', stageMsg.on);
}
function fmtLong(sec) { const neg = sec < 0; sec = Math.abs(sec); const h = Math.floor(sec / 3600), m = Math.floor(sec % 3600 / 60), s = sec % 60; return (neg ? '−' : '') + [h, m, s].map(x => String(x).padStart(2, '0')).join(':'); }
function parseDur(v) {
  const p = String(v).trim().split(':').map(x => parseInt(x, 10) || 0);
  if (p.length === 1) return p[0] * 60;
  if (p.length === 2) return p[0] * 60 + p[1];
  return p[0] * 3600 + p[1] * 60 + p[2];
}
function timerReset(t) { t.running = false; t.startedAt = 0; t.base = t.mode === 'countup' ? 0 : t.duration; save(); sendStage(); renderTimers(); }
function timerStart(t) { if (t.mode === 'totime' || t.running) return; t.running = true; t.startedAt = Date.now(); save(); sendStage(); renderTimers(); }
function timerStop(t) { if (!t.running) return; t.base = StageTimer.value(t); t.running = false; save(); sendStage(); renderTimers(); }
const openTimers = new Set();
function renderTimers() {
  const box = $('#timerList');
  box.innerHTML = T().map(t => {
    const sub = t.mode === 'totime' ? `⏰ Countdown to ${t.target}` : t.mode === 'countup' ? '⏱ Elapsed time' : `⏲ ${fmtLong(t.duration)} countdown`;
    const open = openTimers.has(t.id);
    return `<div class="trow ${t.running ? 'running' : ''}" data-id="${t.id}">
      <div class="top"><span class="chev">${open ? '▾' : '▸'}</span>
        <div class="info"><span class="nm">${esc(t.name)}</span><span class="val" data-v="${t.id}"></span><span class="sub">${sub}</span></div>
        <button class="tv ${state.store.stageTimerId === t.id ? 'on' : ''}" data-a="stage" title="Show this timer on the stage display">📺</button>
        <button data-a="reset" title="Reset">⏮</button>
        <button data-a="go" title="${t.running ? 'Pause' : 'Start'}" ${t.mode === 'totime' ? 'disabled' : ''}>${t.running ? '⏸' : '▶'}</button></div>
      ${open ? `<div class="det">
        <span>Name</span><input data-f="name" value="${esc(t.name)}">
        <span>Type</span><select data-f="mode"><option value="countdown">⏲ Countdown timer</option><option value="totime">⏰ Countdown to time</option><option value="countup">⏱ Elapsed time</option></select>
        ${t.mode === 'countdown' ? `<span>Duration</span><input data-f="duration" value="${fmtLong(t.duration)}" placeholder="hh:mm:ss">` : ''}
        ${t.mode === 'totime' ? `<span>Time</span><input data-f="target" type="time" value="${esc(t.target)}">` : ''}
        ${t.mode !== 'countup' ? `<span></span><label class="chk"><input type="checkbox" data-f="overrun" ${t.overrun !== false ? 'checked' : ''}> Allows overrun</label>` : ''}
        <span></span><div><button data-a="del" class="small danger">Delete timer</button></div></div>` : ''}
    </div>`;
  }).join('') || '<div class="empty">No timers. Click ＋ to add one.</div>';
  $$('.trow', box).forEach(row => {
    const t = T().find(x => x.id === row.dataset.id);
    $('.chev', row).onclick = () => { openTimers.has(t.id) ? openTimers.delete(t.id) : openTimers.add(t.id); renderTimers(); };
    $$('button[data-a]', row).forEach(b => b.onclick = () => {
      const a = b.dataset.a;
      if (a === 'go') t.running ? timerStop(t) : timerStart(t);
      if (a === 'reset') timerReset(t);
      if (a === 'stage') { state.store.stageTimerId = state.store.stageTimerId === t.id ? null : t.id; save(); sendStage(); renderTimers(); }
      if (a === 'del' && ask(`Delete “${t.name}”?`)) { state.store.timers = T().filter(x => x.id !== t.id); if (state.store.stageTimerId === t.id) state.store.stageTimerId = null; save(); sendStage(); renderTimers(); }
    });
    $$('[data-f]', row).forEach(inp => {
      if (inp.dataset.f === 'mode') inp.value = t.mode;
      inp.onchange = () => {
        const f = inp.dataset.f;
        if (f === 'name') t.name = inp.value || 'Timer';
        if (f === 'mode') { t.mode = inp.value; }
        if (f === 'duration') t.duration = Math.max(0, parseDur(inp.value));
        if (f === 'target') t.target = inp.value || '00:00';
        if (f === 'overrun') t.overrun = inp.checked;
        if (f === 'name' || f === 'target' || f === 'overrun') { save(); sendStage(); renderTimers(); } else timerReset(t);
      };
    });
  });
  paintTimers();
}
function paintTimers() {
  for (const t of T()) {
    const el = $(`.val[data-v="${t.id}"]`); if (!el) continue;
    const v = StageTimer.value(t);
    el.textContent = fmtLong(v);
    el.className = 'val' + (t.mode !== 'countup' ? (v < 0 ? ' over' : v <= 60 ? ' warn' : '') : '');
  }
}

// ----- macros -----
const ACTIONS = {
  stageLayout: 'Stage display layout', timerStart: 'Start timer', timerStop: 'Stop timer', timerReset: 'Reset timer', timerRestart: 'Reset and start timer',
  stageTimer: 'Show timer on stage', message: 'Show stage message', messageHide: 'Hide stage message',
  clearAll: 'Clear all', clearSlide: 'Clear slide text', clearMedia: 'Clear media', black: 'Black screen on/off', logo: 'Logo on/off',
  audienceOn: 'Audience screens on', audienceOff: 'Audience screens off', stageOn: 'Stage screens on', stageOff: 'Stage screens off'
};
function describe(a) {
  const tn = id => T().find(t => t.id === id)?.name || '—';
  if (a.type === 'stageLayout') return `${a.screen === 'all' ? 'All stage screens' : (cfg().stage.find(s => s.id === a.screen)?.name || 'Stage')} → ${LAYOUTS[a.layout]}`;
  if (a.type.startsWith('timer') || a.type === 'stageTimer') return `${ACTIONS[a.type]}: ${a.timer === 'none' ? 'none' : tn(a.timer)}`;
  if (a.type === 'message') return `Message: “${a.text}”`;
  return ACTIONS[a.type];
}
function runMacro(m) {
  for (const a of m.actions) {
    const t = T().find(x => x.id === a.timer);
    switch (a.type) {
      case 'stageLayout': cfg().stage.forEach(sc => { if (a.screen === 'all' || sc.id === a.screen) sc.layout = a.layout; }); applyScreens(); break;
      case 'timerStart': if (t) timerStart(t); break;
      case 'timerStop': if (t) timerStop(t); break;
      case 'timerReset': if (t) timerReset(t); break;
      case 'timerRestart': if (t) { timerReset(t); timerStart(t); } break;
      case 'stageTimer': state.store.stageTimerId = a.timer === 'none' ? null : a.timer; save(); sendStage(); renderTimers(); break;
      case 'message': Object.assign(stageMsg, { text: a.text || '', on: !!a.text, flash: !!a.flash }); $('#stageMsg').value = a.text || ''; sendStage(); break;
      case 'messageHide': stageMsg.on = false; sendStage(); break;
      case 'clearAll': clearAll(); break;
      case 'clearSlide': if (!state.hidden) toggleHide(); break;
      case 'clearMedia': setMedia(null); break;
      case 'black': toggleBlack(); break;
      case 'logo': toggleLogo(); break;
      case 'audienceOn': api.screenGroup('audience', true); break;
      case 'audienceOff': api.screenGroup('audience', false); break;
      case 'stageOn': api.screenGroup('stage', true); break;
      case 'stageOff': api.screenGroup('stage', false); break;
    }
  }
  renderStageScreens();
  const row = $(`.mrow[data-id="${m.id}"]`); row?.classList.add('ran'); setTimeout(() => row?.classList.remove('ran'), 900);
  toast(`Ran “${m.name}”`);
}
function renderMacros() {
  $('#macroList').innerHTML = state.store.macros.map(m => `<div class="mrow" data-id="${m.id}"><span class="bar" style="background:${esc(m.color)}"></span>
    <span class="t"><b>${esc(m.name)}</b><span>${esc(m.actions.map(describe).join(' · ') || 'No actions yet')}</span></span><button class="ed" title="Edit">✎</button></div>`).join('') ||
    '<div class="empty">No macros. Click ＋ to make one.</div>';
  $$('#macroList .mrow').forEach(el => {
    const m = state.store.macros.find(x => x.id === el.dataset.id);
    el.onclick = e => { if (e.target.classList.contains('ed')) return editMacro(m); runMacro(m); };
  });
}
let macDraft = null;
function editMacro(m) {
  macDraft = m ? JSON.parse(JSON.stringify(m)) : { id: uid(), name: 'New macro', color: '#1c4580', actions: [{ type: 'stageLayout', screen: 'all', layout: 'lyrics' }], isNew: true };
  $('#macName').value = macDraft.name; $('#macColor').value = macDraft.color;
  $('#macDelete').classList.toggle('hidden', !!macDraft.isNew);
  renderMacActions();
  $('#macroModal').classList.remove('hidden'); $('#macName').focus();
}
function renderMacActions() {
  const opt = (o, v) => Object.entries(o).map(([k, l]) => `<option value="${esc(k)}" ${k === v ? 'selected' : ''}>${esc(l)}</option>`).join('');
  const timers = Object.fromEntries(T().map(t => [t.id, t.name]));
  const screens = { all: 'All stage screens', ...Object.fromEntries(cfg().stage.map(s => [s.id, s.name])) };
  $('#macActions').innerHTML = macDraft.actions.map((a, i) => {
    let extra = '';
    if (a.type === 'stageLayout') extra = `<select data-p="screen">${opt(screens, a.screen)}</select><select data-p="layout">${opt(LAYOUTS, a.layout)}</select>`;
    if (['timerStart', 'timerStop', 'timerReset', 'timerRestart'].includes(a.type)) extra = `<select data-p="timer">${opt(timers, a.timer)}</select>`;
    if (a.type === 'stageTimer') extra = `<select data-p="timer">${opt({ none: 'No timer', ...timers }, a.timer)}</select>`;
    if (a.type === 'message') extra = `<input data-p="text" value="${esc(a.text || '')}" placeholder="Message"><label class="chk"><input type="checkbox" data-p="flash" ${a.flash ? 'checked' : ''}> Flash</label>`;
    return `<div class="macrow" data-i="${i}"><select data-p="type">${opt(ACTIONS, a.type)}</select>${extra}<button class="ico x" title="Remove">✕</button></div>`;
  }).join('') || '<div class="empty">No actions. Click ＋ Add action.</div>';
  $$('#macActions .macrow').forEach(row => {
    const a = macDraft.actions[+row.dataset.i];
    $$('[data-p]', row).forEach(el => el.onchange = () => {
      const p = el.dataset.p;
      a[p] = el.type === 'checkbox' ? el.checked : el.value;
      if (p === 'type') {
        if (a.type === 'stageLayout') { a.screen ||= 'all'; a.layout ||= 'standard'; }
        if (a.type.startsWith('timer') || a.type === 'stageTimer') a.timer = a.timer || T()[0]?.id || 'none';
        renderMacActions();
      }
    });
    $('.x', row).onclick = () => { macDraft.actions.splice(+row.dataset.i, 1); renderMacActions(); };
  });
}
function wireMacros() {
  $('#btnMacroNew').onclick = () => editMacro(null);
  $('#macAdd').onclick = () => { macDraft.actions.push({ type: 'message', text: 'Please wrap up', flash: true }); renderMacActions(); };
  $('#macCancel').onclick = () => $('#macroModal').classList.add('hidden');
  const collect = () => { macDraft.name = $('#macName').value.trim() || 'Macro'; macDraft.color = $('#macColor').value; };
  $('#macTest').onclick = () => { collect(); runMacro(macDraft); };
  $('#macSave').onclick = () => {
    collect(); const isNew = macDraft.isNew; delete macDraft.isNew;
    if (isNew) state.store.macros.push(macDraft); else { const i = state.store.macros.findIndex(m => m.id === macDraft.id); state.store.macros[i] = macDraft; }
    save(); renderMacros(); $('#macroModal').classList.add('hidden');
  };
  $('#macDelete').onclick = () => {
    if (!ask(`Delete the macro “${macDraft.name}”?`)) return;
    state.store.macros = state.store.macros.filter(m => m.id !== macDraft.id); save(); renderMacros(); $('#macroModal').classList.add('hidden');
  };
}

function defaultTimers() {
  return [
    { id: 'tm1', name: 'Countdown 1', mode: 'countdown', duration: 1800, base: 1800, running: false, startedAt: 0, target: '19:00', overrun: true },
    { id: 'tm2', name: 'Countdown to service', mode: 'totime', duration: 0, base: 0, running: false, startedAt: 0, target: '10:30', overrun: false },
    { id: 'tm3', name: 'Elapsed Time', mode: 'countup', duration: 0, base: 0, running: false, startedAt: 0, target: '00:00', overrun: true },
    { id: 'tm4', name: 'Sermon', mode: 'countdown', duration: 35 * 60, base: 35 * 60, running: false, startedAt: 0, target: '00:00', overrun: true },
    { id: 'tm5', name: 'Wrap Up', mode: 'countdown', duration: 300, base: 300, running: false, startedAt: 0, target: '00:00', overrun: true }
  ];
}
function defaultMacros() {
  return [
    { id: uid(), name: 'Stage Display – Vocals', color: '#c0392b', actions: [{ type: 'stageLayout', screen: 'all', layout: 'lyrics' }] },
    { id: uid(), name: 'Stage Display – Band / Video', color: '#2e7d4f', actions: [{ type: 'stageLayout', screen: 'all', layout: 'slides' }] },
    { id: uid(), name: 'Stage Display – Current + Next', color: '#1c4580', actions: [{ type: 'stageLayout', screen: 'all', layout: 'standard' }] },
    { id: uid(), name: 'Stage Display – Teaching Countdown', color: '#f5c518', actions: [{ type: 'stageLayout', screen: 'all', layout: 'speaker' }, { type: 'timerRestart', timer: 'tm4' }, { type: 'stageTimer', timer: 'tm4' }] },
    { id: uid(), name: 'Wrap Up', color: '#c3c7ce', actions: [{ type: 'timerRestart', timer: 'tm5' }, { type: 'stageTimer', timer: 'tm5' }, { type: 'message', text: 'Please wrap up', flash: true }] },
    { id: uid(), name: 'End of service', color: '#555a62', actions: [{ type: 'clearAll' }, { type: 'messageHide' }, { type: 'logo' }] }
  ];
}

function wireStage() {
  $$('.rtabs button').forEach(b => b.onclick = () => {
    $$('.rtabs button').forEach(x => x.classList.toggle('active', x === b));
    $$('.rpane').forEach(p => p.classList.toggle('hidden', p.id !== 'rp-' + b.dataset.rp));
  });
  $('#btnTimerNew').onclick = () => {
    const t = { id: uid(), name: `Countdown ${T().length + 1}`, mode: 'countdown', duration: 600, base: 600, running: false, startedAt: 0, target: '12:00', overrun: true };
    T().push(t); openTimers.add(t.id); save(); renderTimers();
  };
  $$('#msgPresets button').forEach(b => b.onclick = () => { $('#stageMsg').value = b.textContent; });
  const showMsg = () => { Object.assign(stageMsg, { text: $('#stageMsg').value.trim(), on: !!$('#stageMsg').value.trim(), flash: $('#stageFlash').checked }); sendStage(); };
  $('#btnMsgShow').onclick = showMsg;
  $('#btnMsgHide').onclick = () => { stageMsg.on = false; sendStage(); };
  $('#stageFlash').onchange = () => { stageMsg.flash = $('#stageFlash').checked; sendStage(); };
  $('#stageMsg').addEventListener('keydown', e => { if (e.key === 'Enter' && !e.shiftKey) { e.preventDefault(); showMsg(); } });
  api.on('stage-state', on => {
    state.stageOpen = on;
    $('#btnStage').classList.toggle('on', on);
    $('#grpStage') && ($('#grpStage').checked = on);
    renderStageScreens();
    if (on) setTimeout(sendStage, 300);
  });
  wireScreens(); wireMacros();
  renderStageScreens(); renderTimers(); renderMacros();
  setInterval(paintTimers, 250);
  api.applyScreens(cfg());
  sendStage();
}

// ---------- Settings ----------
// ---------- Settings ----------
let autoSize = null;
async function refreshAutoSize() { autoSize = await api.outputSize(); preview.setSettings({ ...S(), autoSize }); settingsChanged(); }
function pushSettings() { api.settings(S()); preview.setSettings({ ...S(), autoSize }); save(); settingsChanged(); }
async function fillDisplays() { if (!$('#screensModal').classList.contains('hidden')) renderScreens(); }
function openSettings() {
  const s = S();
  $('#setClock24').checked = !!s.clock24;
  $('#setTrans').value = s.transition;
  $('#setBgType').value = s.background.type; $('#setBgColor').value = s.background.color; $('#setBgFile').value = s.background.file || '';
  $('#setDim').value = s.background.dim;
  $('#setLogo').value = s.logo || '';
  $('#settingsModal').classList.remove('hidden');
}
function bindSettings() {
  const s = () => S();
  const on = (id, ev, fn) => $(id).addEventListener(ev, () => { fn($(id)); pushSettings(); });
  on('#setClock24', 'change', el => s().clock24 = el.checked);

  on('#setTrans', 'input', el => s().transition = Math.max(0, +el.value || 0));
  on('#setBgType', 'change', el => s().background.type = el.value);
  on('#setBgColor', 'input', el => s().background.color = el.value);
  on('#setDim', 'input', el => s().background.dim = +el.value);

  $('#btnPickLogo').onclick = async () => {
    const f = await api.pickMedia(false); if (!f) return;
    s().logo = f; $('#setLogo').value = f; save();
  };
  $('#btnPickBg').onclick = async () => {
    const f = await api.pickMedia(); if (!f) return;
    s().background.file = f; $('#setBgFile').value = f;
    s().background.type = /\.(mp4|webm|mov|m4v)$/i.test(f) ? 'video' : 'image'; $('#setBgType').value = s().background.type;
    pushSettings();
  };
}


const STARTER_SONGS = [
  { title: 'Amazing Grace', author: 'John Newton (public domain)', lyrics:
`[Verse 1]
Amazing grace! How sweet the sound
That saved a wretch like me!
I once was lost, but now am found;
Was blind, but now I see.

[Verse 2]
'Twas grace that taught my heart to fear,
And grace my fears relieved;
How precious did that grace appear
The hour I first believed.

[Verse 3]
Through many dangers, toils and snares,
I have already come;
'Tis grace hath brought me safe thus far,
And grace will lead me home.

[Verse 4]
When we've been there ten thousand years,
Bright shining as the sun,
We've no less days to sing God's praise
Than when we'd first begun.` },
  { title: 'Holy, Holy, Holy', author: 'Reginald Heber (public domain)', lyrics:
`[Verse 1]
Holy, holy, holy! Lord God Almighty!
Early in the morning our song shall rise to Thee;
Holy, holy, holy, merciful and mighty!
God in three Persons, blessèd Trinity!

[Verse 2]
Holy, holy, holy! All the saints adore Thee,
Casting down their golden crowns around the glassy sea;
Cherubim and seraphim falling down before Thee,
Which wert, and art, and evermore shalt be.

[Verse 3]
Holy, holy, holy! Though the darkness hide Thee,
Though the eye of sinful man Thy glory may not see;
Only Thou art holy; there is none beside Thee,
Perfect in power, in love, and purity.

[Verse 4]
Holy, holy, holy! Lord God Almighty!
All Thy works shall praise Thy name, in earth, and sky, and sea;
Holy, holy, holy; merciful and mighty!
God in three Persons, blessèd Trinity!` }
];

// ================= SHAPE & TEXT EDITOR (themes) =================
// The default theme lives in settings.theme. A song (song.theme) or a playlist item (item.theme)
// can carry its own full theme, which wins over the default wherever that song/item is shown.
const R = SlideRenderer;
function itemTheme() {
  const it = state.cur?.item; if (!it) return null;
  if (it.type === 'song') return state.store.songs.find(s => s.id === it.songId)?.theme || null;
  return state.itemIdx >= 0 ? (it.theme || null) : null;
}
const getPath = (o, p) => p.split('.').reduce((a, k) => a?.[k], o);
function setPath(o, p, v) { const ks = p.split('.'); let a = o; ks.slice(0, -1).forEach(k => { a = a[k] ||= {}; }); a[ks.at(-1)] = v; }

const ed = { scope: 'default', theme: null, r: null, lock: false, clip: null, sample: null, timer: null };

function scopeTarget(scope) {
  if (scope.startsWith('song:')) return state.store.songs.find(s => s.id === scope.slice(5));
  if (scope.startsWith('item:')) for (const pl of state.store.playlists) { const it = pl.items.find(i => i.id === scope.slice(5)); if (it) return it; }
  return null;
}
function scopeTheme(scope) {
  if (scope === 'default') return R.normTheme(S().theme);
  return R.normTheme(scopeTarget(scope)?.theme || S().theme);
}
function openThemeEditor() {
  $('#settingsModal').classList.add('hidden');
  const opts = [['default', 'Default theme — all slides']];
  const it = state.cur?.item;
  if (it?.type === 'song') { const s = state.store.songs.find(x => x.id === it.songId); if (s) opts.push(['song:' + s.id, `This song only — ${s.title}`]); }
  else if (it && state.itemIdx >= 0 && it.type !== 'media') opts.push(['item:' + it.id, `This playlist item only — ${itemTitle(it)}`]);
  $('#edScope').innerHTML = opts.map(([v, l]) => `<option value="${esc(v)}">${esc(l)}</option>`).join('');
  ed.scope = opts.length > 1 && itemTheme() ? opts[1][0] : 'default';
  $('#edScope').value = ed.scope;
  ed.theme = scopeTheme(ed.scope);
  // Sample: the slide that's open (or live), otherwise a short lyric
  const sl = state.slides[state.live?.key === state.cur?.key ? state.live.idx : 0];
  ed.sample = sl && sl.text ? { text: sl.text, parts: sl.parts, showNumbers: sl.showNumbers, reference: sl.reference, lang: sl.lang }
    : { text: 'Amazing grace! How sweet the sound\nThat saved a wretch like me!', reference: 'John 3:16  ·  KJV' };
  if (!ed.sample.reference) ed.sample = { ...ed.sample, reference: 'John 3:16  ·  KJV', sampleRef: true };
  $('#themeModal').classList.remove('hidden');
  if (!ed.r) {
    ed.r = R.create($('#edCanvas'), { instant: true, matchAspect: true, noVideo: true });
    buildOverlay();
  }
  ed.r.setMedia(state.media && !state.media.logo ? state.media : null);
  loadFonts();
  edRender(true);
}
function edRender(fillInputs) {
  ed.r.setSettings({ ...S(), autoSize, transition: 0, theme: ed.theme });
  ed.r.show({ ...ed.sample, theme: ed.theme });
  placeOverlay();
  if (fillInputs) fillInspector();
  paintToggles();
}
function edChanged() {
  edRender(false);
  clearTimeout(ed.timer); ed.timer = setTimeout(commitTheme, 120);
}
function commitTheme() {
  const t = R.clone(ed.theme);
  if (ed.scope === 'default') {
    S().theme = t; api.settings(S()); preview.setSettings({ ...S(), autoSize }); save(); settingsChanged();
  } else {
    const target = scopeTarget(ed.scope); if (!target) return;
    target.theme = t; save(); rebuildCur();
    if (state.live && state.cur && state.live.key === state.cur.key) goLive(state.live.idx);
  }
}

// ----- inspector <-> theme -----
function dims() { return ed.r ? ed.r.size() : { W: 1920, H: 1080 }; }
function fillInspector() {
  const d = dims();
  $$('#themeModal [data-k]').forEach(el => {
    if (el === document.activeElement && el.type !== 'checkbox') return;
    let v = getPath(ed.theme, el.dataset.k);
    if (el.dataset.px) v = Math.round(v / 100 * d[el.dataset.px]);
    if (el.type === 'checkbox') el.checked = !!v; else el.value = v ?? '';
  });
  const fm = ed.theme.text.fillMode;
  $('.fmc').classList.toggle('hidden', fm !== 'color');
  $('.fmg').classList.toggle('hidden', fm !== 'gradient');
  $('.fmm').classList.toggle('hidden', fm !== 'media');
}
function paintToggles() {
  $$('#themeModal [data-tg]').forEach(b => b.classList.toggle('on', !!getPath(ed.theme, b.dataset.tg)));
  $$('#themeModal [data-set]').forEach(b => { const [k, v] = b.dataset.set.split('='); b.classList.toggle('on', String(getPath(ed.theme, k)) === v); });
  $('#edLock').classList.toggle('on', ed.lock); $('#edLock').textContent = ed.lock ? '🔒' : '🔓';
}
function wireInspector() {
  $$('#themeModal [data-k]').forEach(el => {
    const ev = el.type === 'checkbox' || el.tagName === 'SELECT' ? 'change' : 'input';
    el.addEventListener(ev, () => {
      const k = el.dataset.k, old = getPath(ed.theme, k);
      let v = el.type === 'checkbox' ? el.checked : el.value;
      if (el.type === 'number' || el.type === 'range' || typeof old === 'number') { v = parseFloat(v); if (isNaN(v)) return; }
      if (el.dataset.px) {
        const d = dims(); const pct = v / d[el.dataset.px] * 100;
        if (ed.lock && (k === 'box.w' || k === 'box.h')) {
          const b = ed.theme.box, ratio = (b.w * d.W) / (b.h * d.H);
          if (k === 'box.w') b.h = (pct * d.W / ratio) / d.H; else b.w = (pct * d.H * ratio) / d.W;
        }
        v = pct;
      }
      setPath(ed.theme, k, v);
      if (k === 'text.fillMode' || el.dataset.px) fillInspector();
      edChanged();
    });
    // ticking a section's checkbox shouldn't also open/close it
    if (el.closest('summary')) el.addEventListener('click', e => e.stopPropagation());
  });
  $$('#themeModal [data-tg]').forEach(b => b.onclick = () => { setPath(ed.theme, b.dataset.tg, !getPath(ed.theme, b.dataset.tg)); edChanged(); paintToggles(); });
  $$('#themeModal [data-set]').forEach(b => b.onclick = () => { const [k, v] = b.dataset.set.split('='); setPath(ed.theme, k, v); edChanged(); paintToggles(); });
  $$('.alignrow [data-al]').forEach(btn => btn.onclick = () => {
    const b = ed.theme.box, a = btn.dataset.al;
    if (a === 'left') b.x = 0; if (a === 'right') b.x = 100 - b.w; if (a === 'hcenter') b.x = (100 - b.w) / 2;
    if (a === 'top') b.y = 0; if (a === 'bottom') b.y = 100 - b.h; if (a === 'vcenter') b.y = (100 - b.h) / 2;
    if (a === 'fill') Object.assign(b, { x: 0, y: 0, w: 100, h: 100 });
    fillInspector(); edChanged();
  });
  $('#edLock').onclick = () => { ed.lock = !ed.lock; paintToggles(); };
  $$('.itabs button').forEach(b => b.onclick = () => {
    $$('.itabs button').forEach(x => x.classList.toggle('active', x === b));
    $$('.ipane').forEach(p => p.classList.toggle('hidden', p.id !== 'it-' + b.dataset.it));
  });
  $('#edPreset').innerHTML += Object.entries(R.PRESETS).map(([k, p]) => `<option value="${k}">${esc(p.label)}</option>`).join('');
  $('#edPreset').onchange = e => {
    const p = R.PRESETS[e.target.value]; e.target.value = ''; if (!p) return;
    const { label, ...parts } = p;
    ed.theme = R.normTheme(R.merge(ed.theme, parts)); fillInspector(); edChanged();
  };
  $('#edScope').onchange = e => { ed.scope = e.target.value; ed.theme = scopeTheme(ed.scope); edRender(true); };
  $('#edCopy').onclick = () => { ed.clip = R.clone(ed.theme); toast('Style copied'); };
  $('#edPaste').onclick = () => { if (!ed.clip) return toast('Copy a style first.'); ed.theme = R.normTheme(R.clone(ed.clip)); fillInspector(); edChanged(); toast('Style pasted'); };
  $('#edReset').onclick = () => {
    if (ed.scope === 'default') {
      if (!ask('Reset the default theme to PulpitShow’s original style?')) return;
      ed.theme = R.normTheme({}); fillInspector(); edChanged();
    } else {
      const t = scopeTarget(ed.scope); if (t) delete t.theme;
      save(); rebuildCur(); if (state.live?.key === state.cur?.key) goLive(state.live.idx);
      ed.theme = scopeTheme(ed.scope); edRender(true); toast('Now using the default theme');
    }
  };
  $('#edDone').onclick = () => { clearTimeout(ed.timer); commitTheme(); $('#themeModal').classList.add('hidden'); };
  $('#edPickMedia').onclick = async () => { const f = await api.pickMedia(false); if (!f) return; ed.theme.text.media = f; fillInspector(); edChanged(); };
}
async function loadFonts() {
  if (ed.fontsLoaded) return; ed.fontsLoaded = true;
  let names = [...$$('#fontList option')].map(o => o.value);
  try {
    if (window.queryLocalFonts) { const fonts = await window.queryLocalFonts(); names = [...new Set([...fonts.map(f => f.family), ...names])]; }
  } catch {}
  names.sort((a, b) => a.localeCompare(b));
  $('#edFonts').innerHTML = names.map(n => `<option value="${esc(n)}">`).join('');
}

// ----- drag / resize on the canvas -----
function buildOverlay() {
  const c = $('#edCanvas');
  const box = document.createElement('div'); box.className = 'edbox';
  box.innerHTML = ['nw', 'n', 'ne', 'e', 'se', 's', 'sw', 'w'].map(h => `<span class="h ${h}" data-h="${h}"></span>`).join('');
  c.appendChild(box);
  const gx = document.createElement('div'); gx.className = 'edguide'; gx.style.cssText = 'top:0;bottom:0;width:1px;display:none'; c.appendChild(gx);
  const gy = document.createElement('div'); gy.className = 'edguide'; gy.style.cssText = 'left:0;right:0;height:1px;display:none'; c.appendChild(gy);
  box.addEventListener('mousedown', e => {
    e.preventDefault();
    const h = e.target.dataset.h || 'move';
    const rect = c.getBoundingClientRect(), start = { ...ed.theme.box }, mx = e.clientX, my = e.clientY;
    const move = ev => {
      const dx = (ev.clientX - mx) / rect.width * 100, dy = (ev.clientY - my) / rect.height * 100;
      const b = ed.theme.box; Object.assign(b, { x: start.x, y: start.y, w: start.w, h: start.h });
      if (h === 'move') { b.x += dx; b.y += dy; }
      if (h.includes('e')) b.w = Math.max(2, start.w + dx);
      if (h.includes('s')) b.h = Math.max(2, start.h + dy);
      if (h.includes('w')) { b.w = Math.max(2, start.w - dx); b.x = start.x + start.w - b.w; }
      if (h.includes('n')) { b.h = Math.max(2, start.h - dy); b.y = start.y + start.h - b.h; }
      if (ed.lock && h !== 'move' && h.length === 2) { const d = dims(), ratio = (start.w * d.W) / (start.h * d.H); b.h = (b.w * d.W / ratio) / d.H; if (h.includes('n')) b.y = start.y + start.h - b.h; }
      // snap to the centre lines and screen edges
      let sx = false, sy = false;
      if (!ev.shiftKey) {
        const T = 0.8;
        if (h === 'move') {
          if (Math.abs(b.x + b.w / 2 - 50) < T) { b.x = 50 - b.w / 2; sx = true; }
          else if (Math.abs(b.x) < T) b.x = 0; else if (Math.abs(b.x + b.w - 100) < T) b.x = 100 - b.w;
          if (Math.abs(b.y + b.h / 2 - 50) < T) { b.y = 50 - b.h / 2; sy = true; }
          else if (Math.abs(b.y) < T) b.y = 0; else if (Math.abs(b.y + b.h - 100) < T) b.y = 100 - b.h;
        }
      }
      gx.style.display = sx ? 'block' : 'none'; gx.style.left = '50%';
      gy.style.display = sy ? 'block' : 'none'; gy.style.top = '50%';
      fillInspector(); edChanged();
    };
    const up = () => { removeEventListener('mousemove', move); removeEventListener('mouseup', up); gx.style.display = gy.style.display = 'none'; };
    addEventListener('mousemove', move); addEventListener('mouseup', up);
  });
}
function placeOverlay() {
  const b = ed.theme.box, el = $('#edCanvas .edbox'); if (!el) return;
  Object.assign(el.style, { left: b.x + '%', top: b.y + '%', width: b.w + '%', height: b.h + '%', transform: b.rotation ? `rotate(${b.rotation}deg)` : '' });
}
function nudgeBox(key, big) {
  const b = ed.theme.box, s = big ? 1 : 0.1;
  if (key === 'ArrowLeft') b.x -= s; if (key === 'ArrowRight') b.x += s; if (key === 'ArrowUp') b.y -= s; if (key === 'ArrowDown') b.y += s;
  fillInspector(); edChanged();
}

// ================= LANGUAGE & MENU =================
function setLanguage(l) {
  S().lang = l; save(); api.settings(S());
  I18N.setLang(l);
  // re-render everything built from templates
  renderPlaylists(); renderItems(); renderSlides(); renderFolders(); renderDrawerTools();
  if (state.drawer === 'media') renderMedia(); if (state.drawer === 'songs') renderSongList();
  renderBooks(); handleBibleQuery(false); renderTimers(); renderMacros(); renderStageScreens();
  if (!state.cur) $('#itemTitle').textContent = I18N.t('Open a playlist item, a Bible passage or a song');
  if (!$('#screensModal').classList.contains('hidden')) renderScreens();
  toast({ en: 'Language: English', ko: '언어: 한국어', ja: '言語: 日本語' }[l]);
}
function onMenu(c) {
  if (c.startsWith('lang:')) return setLanguage(c.slice(5));
  ({
    newPlaylist: () => $('#btnPlNew').click(), openPlaylist: openPlaylistFile, savePlaylist: savePlaylistFile,
    newSong: () => editSong(null), newText: () => editText(null), screens: openScreens, settings: openSettings,
    audience: () => $('#btnOutput').click(), stage: () => $('#btnStage').click(), bible: () => $('#tBible').click(), theme: openThemeEditor
  })[c]?.();
}

// ================= WIRING =================
function wire() {
  // toolbar
  $('#tBible').onclick = () => { setDrawer('bible'); $('#bibleSearch').focus(); $('#bibleSearch').select(); };
  $('#tMedia').onclick = () => setDrawer('media');
  $('#tSongs').onclick = () => { setDrawer('songs'); $('#songSearch').focus(); };
  $('#tText').onclick = () => editText(null);
  $('#tEdit').onclick = editCurrent;
  $('#tTheme').onclick = openThemeEditor;
  $('#btnOpenTheme').onclick = openThemeEditor;
  wireInspector();
  $('#btnOutput').onclick = () => api.screenGroup('audience', !state.outputOpen);
  $('#btnStage').onclick = () => api.screenGroup('stage', !state.stageOpen);
  $('#btnSettings').onclick = openSettings;
  $$('.dtabs > button').forEach(b => b.onclick = () => setDrawer(b.dataset.d));

  // left
  $('#btnPlNew').onclick = () => {
    const pl = { id: uid(), name: today(), items: [] };
    state.store.playlists.push(pl); state.plId = pl.id; state.itemIdx = -1; save();
    renderPlaylists(); renderItems();
    const row = $(`#playlists .prow[data-id="${pl.id}"]`); row?.scrollIntoView(); if (row) inlineRename(row, pl, 'name', () => { save(); renderPlaylists(); });
  };
  $('#btnPlSave').onclick = savePlaylistFile;
  $('#btnPlOpen').onclick = openPlaylistFile;
  $('#btnItemAdd').onclick = addCurToPlaylist;
  $('#btnFolderNew').onclick = () => {
    const f = { id: uid(), name: 'New folder', mode: 'foreground', loop: false, files: [] };
    state.store.media.push(f); state.folderId = f.id; save(); setDrawer('media');
    const row = $(`#folders .prow[data-id="${f.id}"]`); if (row) inlineRename(row, f, 'name', () => { save(); renderFolders(); renderDrawerTools(); });
  };

  // centre
  $('#btnAddPlaylist').onclick = addCurToPlaylist;
  $('#vpsSelect').onchange = e => { S().versesPerSlide = +e.target.value; save(); if (state.cur?.kind === 'bible') { const wasLive = state.live?.key === state.cur.key; rebuildCur(); if (wasLive) state.live = null; } };
  $('#numToggle').onchange = e => { S().verseNumbers = e.target.checked; save(); if (state.cur?.kind === 'bible') rebuildCur(); };
  const zoom = $('#slideZoom');
  zoom.value = S().thumbSize || 230;
  document.documentElement.style.setProperty('--thumb', zoom.value + 'px');
  zoom.oninput = () => { document.documentElement.style.setProperty('--thumb', zoom.value + 'px'); S().thumbSize = +zoom.value; save(); };

  // bible drawer
  $('#bibleSearch').addEventListener('input', () => { clearTimeout(searchTimer); searchTimer = setTimeout(() => handleBibleQuery(false), 140); });
  $('#bibleSearch').addEventListener('keydown', e => {
    const results = $$('#searchResults .result');
    if (e.key === 'Enter') {
      e.preventDefault(); clearTimeout(searchTimer);
      if (kbIndex >= 0 && results[kbIndex]) { results[kbIndex].dispatchEvent(new MouseEvent('dblclick')); return; }
      handleBibleQuery(true);
      if (lastParsed) e.target.select();
    } else if ((e.key === 'ArrowDown' || e.key === 'ArrowUp') && results.length) {
      e.preventDefault(); kbIndex = Math.max(0, Math.min(results.length - 1, kbIndex + (e.key === 'ArrowDown' ? 1 : -1)));
      results.forEach((r, i) => r.classList.toggle('kb', i === kbIndex)); results[kbIndex].scrollIntoView({ block: 'nearest' });
    } else if (e.key === 'Escape') { e.target.value = ''; handleBibleQuery(false); }
  });
  $('#bibleSelect').onchange = async e => { S().defaultBible = e.target.value; save(); await loadBible(e.target.value); if ($('#bibleSearch').value) handleBibleQuery(false); };
  $('#btnImportBible').onclick = async () => {
    try {
      const r = await api.importBible(); if (!r) return;
      state.bibles = await api.listBibles(); fillBibleSelect(); $('#bibleSelect').value = r.id; await loadBible(r.id);
      toast(`Imported ${r.name}`);
    } catch (err) { toast('Could not import: ' + err.message); }
  };

  // songs + text
  $('#songSearch').oninput = renderSongList;
  $('#btnNewSong').onclick = () => editSong(null);
  $('#btnSaveSong').onclick = saveSong;
  $('#btnCancelSong').onclick = () => $('#songModal').classList.add('hidden');
  $('#btnDeleteSong').onclick = () => {
    if (!ask('Delete this song from the library?')) return;
    state.store.songs = state.store.songs.filter(s => s.id !== editingId); save();
    $('#songModal').classList.add('hidden');
    if (state.cur?.item?.songId === editingId) { state.cur = null; renderSlides(); }
    renderSongList(); renderItems();
  };
  $('#btnSaveText').onclick = saveText;
  $('#btnCancelText').onclick = () => $('#textModal').classList.add('hidden');

  // right
  $('#btnPrev').onclick = () => nav('prev');
  $('#btnNext').onclick = () => nav('next');
  $('#btnBlack').onclick = toggleBlack;
  $('#btnLogo').onclick = toggleLogo;
  $('#btnClearAll').onclick = clearAll;
  $('#btnClearText').onclick = toggleHide;
  $('#btnClearMedia').onclick = () => setMedia(null);
  $('#btnMediaPlay').onclick = () => { api.mediaCtl('toggle'); preview.mediaCtl('toggle'); };
  $('#btnMediaRestart').onclick = () => { api.mediaCtl('restart'); preview.mediaCtl('restart'); };
  $('#btnCloseSettings').onclick = () => $('#settingsModal').classList.add('hidden');
  $$('.modal').forEach(m => m.addEventListener('mousedown', e => { if (e.target === m) m.classList.add('hidden'); }));

  api.on('nav', nav);
  api.on('menu', onMenu);
  api.on('output-state', on => { state.outputOpen = on; if ($('#grpAudience')) $('#grpAudience').checked = on; $('#btnOutput').classList.toggle('on', on); $('#btnOutput span').textContent = on ? 'Live' : 'Show'; });
  api.on('displays-changed', () => { refreshAutoSize(); fillDisplays(); });

  document.addEventListener('keydown', e => {
    const typing = /INPUT|TEXTAREA|SELECT/.test(document.activeElement.tagName);
    const modalOpen = $$('.modal').some(m => !m.classList.contains('hidden'));
    if (e.key === 'Escape' && modalOpen) { if (!$('#themeModal').classList.contains('hidden')) $('#edDone').click(); $$('.modal').forEach(m => m.classList.add('hidden')); return; }
    if (!$('#themeModal').classList.contains('hidden') && !typing && e.key.startsWith('Arrow')) { e.preventDefault(); nudgeBox(e.key, e.shiftKey); return; }
    if ((e.ctrlKey && e.key.toLowerCase() === 'f') || (e.key === '/' && !typing)) { e.preventDefault(); $('#tBible').click(); return; }
    if (e.key === 'F5') { e.preventDefault(); $('#btnOutput').click(); return; }
    if (typing || modalOpen) return;
    const k = e.key.toLowerCase();
    if (['ArrowRight', 'ArrowDown', 'PageDown', ' '].includes(e.key)) { e.preventDefault(); nav('next'); }
    else if (['ArrowLeft', 'ArrowUp', 'PageUp'].includes(e.key)) { e.preventDefault(); nav('prev'); }
    else if (k === 'b') toggleBlack();
    else if (k === 'c') toggleHide();
    else if (k === 'm') setMedia(null);
    else if (k === 'l') toggleLogo();
    else if (e.key === 'Escape') clearAll();
  });
  setInterval(() => { $('#clockNow').textContent = new Date().toLocaleTimeString(I18N.locale() || [], { weekday: 'short', hour: 'numeric', minute: '2-digit' }); }, 1000);
}
function fillBibleSelect() {
  $('#bibleSelect').innerHTML = state.bibles.map(b => `<option value="${esc(b.id)}">${esc(b.id)} — ${esc(b.name)}</option>`).join('');
}

// First run, and upgrading data saved by earlier versions
function migrate(st) {
  if (!Array.isArray(st.playlists)) {
    st.playlists = [];
    if (Array.isArray(st.schedule) && st.schedule.length) st.playlists.push({ id: uid(), name: 'Service', items: st.schedule.map(i => ({ ...i, id: i.id || uid() })) });
    st.playlists.push({ id: uid(), name: today(), items: [] });
    st.playlists.push({ id: uid(), name: 'Practice', items: [] });
  }
  delete st.schedule;
  if (!Array.isArray(st.media)) {
    st.media = [
      { id: uid(), name: 'Backgrounds', mode: 'background', loop: true, files: [] },
      { id: uid(), name: 'Announcements', mode: 'foreground', loop: false, files: [] },
      { id: uid(), name: 'Countdowns', mode: 'foreground', loop: false, files: [] }
    ];
  }
  if (!st.settings.theme) st.settings.theme = SlideRenderer.themeFromLegacy(st.settings);
  if (!st.settings.screens) st.settings.screens = defaultScreensCfg(st.settings);
  if (!Array.isArray(st.timers)) { st.timers = defaultTimers(); st.stageTimerId = null; }
  if (!Array.isArray(st.macros)) st.macros = defaultMacros();
  if (!st.settings.remote || !st.settings.remote.pin) st.settings.remote = { enabled: false, port: 1789, ...(st.settings.remote || {}), pin: newPin() };
  if (!st.seeded) { st.seeded = true; if (!st.songs.length) st.songs = STARTER_SONGS.map(s => ({ id: uid(), ...s })); }
}

(async function init() {
  state.store = await api.loadStore();
  migrate(state.store); save();
  const pls = state.store.playlists;
  state.plId = (pls.find(p => p.id === state.store.currentPlaylist) || pls.find(p => p.name === today()) || pls[0]).id;
  state.folderId = state.store.media[0]?.id || null;
  state.bibles = await api.listBibles();
  fillBibleSelect();
  const want = state.bibles.some(b => b.id === S().defaultBible) ? S().defaultBible : 'KJV';
  $('#bibleSelect').value = want;
  $('#vpsSelect').value = String(S().versesPerSlide || 1);
  $('#numToggle').checked = !!S().verseNumbers;
  I18N.setLang(S().lang || 'en');
  $('#itemTitle').textContent = I18N.t('Open a playlist item, a Bible passage or a song');
  $('#refHint').innerHTML = I18N.html('refHint');
  await refreshAutoSize();
  wire(); bindSettings(); wireStage(); wireRemote();
  state.bibleCache[want] = await api.loadBible(want);
  state.bible = state.bibleCache[want]; state.bible.id = state.bible.id || want;
  state.bible.lang = state.bible.lang || state.bibles.find(b => b.id === want)?.lang || '';
  renderBooks(); showChapter(42, 3);
  renderPlaylists(); renderItems(); renderSlides();
  setDrawer('bible');
  $('#bibleSearch').focus();
})();
