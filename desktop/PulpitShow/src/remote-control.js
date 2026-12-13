// PulpitShow - remote control (control-window side)
// Sends a snapshot of what the operator sees to the main process (remote.js serves it to
// phones), and runs the commands phones send. Loaded after control.js and uses its globals.

function newPin() { return String(Math.floor(100000 + Math.random() * 900000)); }
const remoteCfg = () => S().remote;

// ---------- snapshot ----------
function remoteSnapshot() {
  const pl = playlist();
  const onCur = !!(state.live && state.cur && state.live.key === state.cur.key);
  const b = state.bible;
  return {
    lang: S().lang || 'en',
    screens: { audience: !!state.outputOpen, stage: !!state.stageOpen },
    live: {
      label: state.lastPayload?.label || (state.media ? state.media.name : ''),
      black: !!state.black, hidden: !!state.hidden,
      media: state.media ? { name: state.media.name, type: state.media.type, logo: !!state.media.logo } : null,
      key: state.live?.key || null
    },
    cur: state.cur ? { key: state.cur.key, kind: state.cur.kind, title: state.cur.title, sub: state.cur.sub || '' } : null,
    slides: state.slides.map(s => ({ label: s.label || '', text: s.media ? '' : (s.text || ''), notes: s.notes || '', media: s.media ? s.media.name : null })),
    liveIdx: onCur ? state.live.idx : -1,
    playlists: state.store.playlists.map(p => ({ id: p.id, name: p.name, count: p.items.length })),
    plId: pl.id,
    items: pl.items.map(it => ({ id: it.id, title: itemTitle(it), type: it.type })),
    itemIdx: state.itemIdx,
    songs: state.store.songs.map(s => ({ id: s.id, title: s.title, author: s.author || '' })).sort((a, c) => a.title.localeCompare(c.title)),
    media: state.store.media.map(f => ({ id: f.id, name: f.name, mode: f.mode || 'foreground', files: f.files.map(m => ({ id: m.id, name: m.name, type: m.type })) })),
    bibles: state.bibles.map(x => ({ id: x.id, name: x.name })),
    bible: b ? { id: b.id, name: state.bibles.find(x => x.id === b.id)?.name || b.name || b.id, books: b.books.map(k => ({ name: k.name, chapters: k.chapters.length })) } : null,
    bv: { book: state.bv.book, chapter: state.bv.chapter },
    timers: T().map(t => ({ id: t.id, name: t.name, mode: t.mode, running: !!t.running, duration: t.duration, target: t.target, overrun: t.overrun !== false })),
    stageTimerId: state.store.stageTimerId || null,
    message: { ...stageMsg },
    macros: state.store.macros.map(m => ({ id: m.id, name: m.name, color: m.color })),
    stage: cfg().stage.map(s => ({ id: s.id, name: s.name, layout: s.layout })),
    layouts: LAYOUTS
  };
}
function remoteRect() {
  const r = $('#livePreview')?.getBoundingClientRect();
  // Inset a little to leave out the yellow "live" frame
  return r && r.width > 8 ? { x: Math.round(r.x) + 3, y: Math.round(r.y) + 3, width: Math.round(r.width) - 6, height: Math.round(r.height) - 6 } : null;
}
let remoteLast = '', remoteLastAt = 0;
function remoteSync(force) {
  if (!remoteCfg()?.enabled || !state.store) return;
  try {
    const snap = remoteSnapshot(), j = JSON.stringify(snap);
    // Send when something changed, and every few seconds so timer values stay fresh for new phones
    if (!force && j === remoteLast && Date.now() - remoteLastAt < 5000) return;
    remoteLast = j; remoteLastAt = Date.now();
    const timerValues = {};
    for (const t of T()) timerValues[t.id] = StageTimer.value(t);
    api.remoteState(snap, { timerValues }, remoteRect());
  } catch (e) { console.error(e); }
}

// ---------- commands ----------
function findSong(id) { const s = state.store.songs.find(x => x.id === id); if (!s) throw new Error('Song not found'); return s; }
function findTimer(id) { const t = T().find(x => x.id === id); if (!t) throw new Error('Timer not found'); return t; }
function goLiveVerse(book, chapter, verse) {
  showChapter(book, chapter, [verse, verse]); state.bv.anchor = verse;
  openPassage(book, chapter, null, null, { browse: true });
  const i = state.slides.findIndex(s => verse >= s.v1 && verse <= s.v2); goLive(Math.max(0, i));
}
async function runRemote(c) {
  switch (c.cmd) {
    case 'next': case 'prev': nav(c.cmd); return {};
    case 'slide': {
      const i = c.i | 0;
      if (!state.cur || i < 0 || i >= state.slides.length) throw new Error('No such slide');
      goLive(i); return {};
    }
    case 'black': if (c.on == null || !!c.on !== state.black) toggleBlack(); return {};
    case 'hide': if (c.on == null || !!c.on !== state.hidden) toggleHide(); return {};
    case 'logo': if (!state.media?.logo && !S().logo) throw new Error('Choose a logo in PulpitShow Settings first.'); toggleLogo(); return {};
    case 'clearAll': clearAll(); return {};
    case 'clearMedia': setMedia(null); return {};
    case 'mediaCtl': if (['toggle', 'restart'].includes(c.action)) { api.mediaCtl(c.action); preview.mediaCtl(c.action); } return {};
    case 'screen': if (['audience', 'stage'].includes(c.group)) api.screenGroup(c.group, c.on == null ? !(c.group === 'audience' ? state.outputOpen : state.stageOpen) : !!c.on); return {};

    case 'playlist': {
      if (!state.store.playlists.some(p => p.id === c.id)) throw new Error('Playlist not found');
      state.plId = c.id; state.store.currentPlaylist = c.id; state.itemIdx = -1; save(); renderPlaylists(); renderItems(); return {};
    }
    case 'item': {
      if (c.plId && c.plId !== state.plId && state.store.playlists.some(p => p.id === c.plId)) { state.plId = c.plId; state.store.currentPlaylist = c.plId; save(); renderPlaylists(); }
      const i = c.i | 0; if (!playlist().items[i]) throw new Error('No such item');
      openItem(i); if (c.live) goLive(0); return {};
    }
    case 'song': findSong(c.id); openSong(c.id); if (c.live) goLive(0); return {};
    case 'addToPlaylist': addCurToPlaylist(); return {};

    case 'media': {
      const f = state.store.media.find(x => x.id === c.folder); const m = f?.files.find(x => x.id === c.file);
      if (!m) throw new Error('Media not found');
      triggerMedia(m, f); return {};
    }

    case 'bibleSelect': {
      if (!state.bibles.some(b => b.id === c.id)) throw new Error('Translation not found');
      S().defaultBible = c.id; save(); $('#bibleSelect').value = c.id; await loadBible(c.id); return {};
    }
    case 'bibleRef': {
      // Same as typing in the Bible drawer and pressing Enter
      const q = String(c.q || '').trim(); if (!q) throw new Error('Type a reference');
      $('#bibleSearch').value = q; setDrawer('bible');
      handleBibleQuery(true);
      if (!lastParsed) {
        const hint = $('#refHint');
        if (hint.classList.contains('bad')) throw new Error(hint.textContent);
        throw Object.assign(new Error('Not a Bible reference. Try “John 3:16” or search words instead.'), { code: 'notRef' });
      }
      return { label: state.cur?.title || '' };
    }
    case 'bibleSearch': {
      const q = String(c.q || '').trim(); if (!q) return { results: [], total: 0 };
      const { out, total } = findVerses(q, Math.min(200, c.limit || 100));
      const books = state.bible.books;
      return { total, results: out.map(([bk, ch, v]) => ({ book: bk, chapter: ch, verse: v, ref: `${books[bk].name} ${ch}:${v}`, text: books[bk].chapters[ch - 1][v - 1] })) };
    }
    case 'chapter': {
      const bk = state.bible.books[c.book | 0]; if (!bk) throw new Error('Book not found');
      const ch = bk.chapters[(c.chapter | 0) - 1]; if (!ch) throw new Error('Chapter not found');
      return { book: c.book | 0, chapter: c.chapter | 0, name: bk.name, verses: ch };
    }
    case 'verse': {
      const bk = state.bible.books[c.book | 0]; const ch = bk?.chapters[(c.chapter | 0) - 1];
      if (!ch || !ch[(c.verse | 0) - 1]) throw new Error('Verse not found');
      setDrawer('bible'); goLiveVerse(c.book | 0, c.chapter | 0, c.verse | 0); return {};
    }

    case 'timer': {
      const t = findTimer(c.id);
      if (c.action === 'start') timerStart(t);
      else if (c.action === 'stop') timerStop(t);
      else if (c.action === 'toggle') t.running ? timerStop(t) : timerStart(t);
      else if (c.action === 'reset') timerReset(t);
      else if (c.action === 'restart') { timerReset(t); timerStart(t); }
      else if (c.action === 'stage') { state.store.stageTimerId = state.store.stageTimerId === t.id ? null : t.id; save(); sendStage(); renderTimers(); }
      else throw new Error('Unknown timer action');
      return {};
    }
    case 'message': {
      const text = String(c.text || '').trim();
      Object.assign(stageMsg, { text, on: !!text, flash: !!c.flash });
      $('#stageMsg').value = text; $('#stageFlash').checked = !!c.flash; sendStage(); return {};
    }
    case 'messageHide': stageMsg.on = false; sendStage(); return {};
    case 'macro': {
      const m = state.store.macros.find(x => x.id === c.id); if (!m) throw new Error('Macro not found');
      runMacro(m); return {};
    }
    case 'stageLayout': {
      if (!LAYOUTS[c.layout]) throw new Error('Unknown layout');
      setStageLayout(c.screen || 'all', c.layout); renderStageScreens(); return {};
    }
    case 'ping': return {};
  }
  throw new Error('Unknown command: ' + c.cmd);
}

// ---------- settings window ----------
async function renderRemoteInfo(info) {
  info = info || await api.remoteInfo();
  $('#btnRemote').classList.toggle('on', !!(info.enabled && info.running));
  $('#btnRemote span').textContent = I18N.t(info.clients ? `Remote (${info.clients})` : 'Remote');
  if ($('#remoteModal').classList.contains('hidden')) return;
  $('#remEnabled').checked = !!remoteCfg().enabled;
  $('#remPort').value = remoteCfg().port;
  $('#remPin').textContent = remoteCfg().pin;
  const st = $('#remStatus');
  if (!remoteCfg().enabled) { st.className = 'hint'; st.textContent = I18N.t('Remote control is off.'); }
  else if (info.error) { st.className = 'hint bad'; st.textContent = info.error; }
  else if (info.running) { st.className = 'hint good'; st.textContent = I18N.t(info.clients === 1 ? '1 device connected' : `${info.clients} devices connected`); }
  else { st.className = 'hint'; st.textContent = I18N.t('Starting…'); }
  const addrs = info.addresses || [];
  $('#remAddrs').innerHTML = addrs.length
    ? addrs.map(a => `<div class="remaddr"><b>${esc(a.address)}:${esc(remoteCfg().port)}</b><span>${esc(a.name)}</span></div>`).join('')
    : `<div class="hint bad">${esc(I18N.t('This computer is not on a network.'))}</div>`;
}
function applyRemote() { api.remoteConfig(remoteCfg()); save(); setTimeout(() => remoteSync(true), 50); }
function wireRemote() {
  $('#btnRemote').onclick = () => { $('#remoteModal').classList.remove('hidden'); renderRemoteInfo(); };
  $('#remDone').onclick = () => $('#remoteModal').classList.add('hidden');
  $('#remEnabled').onchange = e => { remoteCfg().enabled = e.target.checked; applyRemote(); };
  $('#remPort').onchange = e => {
    const p = parseInt(e.target.value, 10);
    if (!(p >= 1024 && p <= 65535)) { e.target.value = remoteCfg().port; return toast('Choose a port from 1024 to 65535.'); }
    remoteCfg().port = p; applyRemote();
  };
  $('#remNewPin').onclick = () => { remoteCfg().pin = newPin(); applyRemote(); renderRemoteInfo(); toast('New PIN made. Connected phones need the new PIN.'); };

  api.on('remote-info', info => renderRemoteInfo(info));
  api.on('remote', async c => {
    let result;
    try { result = { ok: true, ...(await runRemote(c)) }; } catch (err) { result = { ok: false, error: err.message || String(err), code: err.code || null }; }
    api.remoteReply(c.rid, result);
    remoteSync(true);
  });
  api.remoteConfig(remoteCfg());
  // The snapshot is only sent when it changes, so checking often is cheap.
  setInterval(remoteSync, 400);
  renderRemoteInfo();
}
