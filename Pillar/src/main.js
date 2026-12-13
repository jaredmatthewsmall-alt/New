// Pillar - main process
const { app, BrowserWindow, ipcMain, screen, dialog, Menu, powerSaveBlocker } = require('electron');
const path = require('path');
const fs = require('fs');

const BUILTIN_BIBLES = [
  { id: 'KJV', name: 'King James Version', lang: 'en' },
  { id: 'KRV', name: '개역한글 (Korean Revised, 1961)', lang: 'ko' },
  { id: 'JA1955', name: '口語訳 (Japanese Colloquial, 1955)', lang: 'ja' }
];
let control = null;
const IS_MAC = process.platform === 'darwin';

const dataDir = () => app.getPath('userData');
const storeFile = () => path.join(dataDir(), 'library.json');
const bibleDir = () => path.join(dataDir(), 'bibles');

const DEFAULT_STORE = {
  songs: [],
  schedule: [],
  settings: {
    outputDisplay: null,
    fontFamily: IS_MAC ? 'Helvetica Neue' : 'Segoe UI',
    fontWeight: 600,
    textColor: '#ffffff',
    maxFontSize: 110,
    textAlign: 'center',
    textShadow: true,
    background: { type: 'color', color: '#000000', file: null, dim: 0.35 },
    transition: 400,
    showReference: true,
    referencePosition: 'bottom',
    lowerThird: false,
    defaultBible: 'KJV',
    resolution: '1920x1080',
    stageDisplay: null,
    stageLayout: 'standard',
    clock24: false,
    logo: null,
    versesPerSlide: 1
  }
};

// The app used to be called PulpitShow: bring its songs, playlists and settings across once
function migrateOldData() {
  try {
    const old = path.join(app.getPath('appData'), 'PulpitShow');
    if (!fs.existsSync(storeFile()) && fs.existsSync(path.join(old, 'library.json'))) {
      fs.mkdirSync(dataDir(), { recursive: true });
      fs.copyFileSync(path.join(old, 'library.json'), storeFile());
      if (fs.existsSync(path.join(old, 'bibles'))) fs.cpSync(path.join(old, 'bibles'), bibleDir(), { recursive: true });
    }
  } catch (e) { console.error('Could not copy PulpitShow data:', e); }
}

function readStore() {
  try {
    const s = JSON.parse(fs.readFileSync(storeFile(), 'utf8'));
    return { ...DEFAULT_STORE, ...s, settings: { ...DEFAULT_STORE.settings, ...(s.settings || {}) } };
  } catch {
    return JSON.parse(JSON.stringify(DEFAULT_STORE));
  }
}
function writeStore(s) {
  fs.mkdirSync(dataDir(), { recursive: true });
  const tmp = storeFile() + '.tmp';
  fs.writeFileSync(tmp, JSON.stringify(s, null, 2));
  fs.renameSync(tmp, storeFile());
}

// ================= SCREENS =================
// settings.screens = { audience: [{ id, name, display, resolution }], stage: [{ id, name, display, layout }] }
// display: null = automatic, 'window' = a normal window (for testing), or an Electron display id.
let cur = null;                       // latest settings (from control, else from disk)
const groupOn = { audience: false, stage: false };
const wins = new Map();               // screenId -> { win, kind, target }
const settingsNow = () => cur || (cur = readStore().settings);

function defaultScreens(s) {
  return {
    audience: [{ id: 'aud1', name: 'Main Projector', display: s.outputDisplay ?? null, resolution: s.resolution || 'auto' }],
    stage: [{ id: 'stg1', name: 'Stage Screen 1', display: s.stageDisplay ?? null, layout: s.stageLayout || 'standard' }]
  };
}
const screensCfg = () => { const s = settingsNow(); return s.screens || (s.screens = defaultScreens(s)); };
function controlDisplay() {
  try { if (control) return screen.getDisplayMatching(control.getBounds()); } catch {}
  return screen.getPrimaryDisplay();
}
// Work out which display (or 'window') every active screen goes to
function resolveTargets() {
  const cfg = screensCfg(), all = screen.getAllDisplays(), ctl = controlDisplay();
  const used = new Set(), out = new Map();
  const groups = ['audience', 'stage'];
  for (const g of groups) for (const sc of cfg[g]) {
    const d = all.find(x => x.id === sc.display);
    if (d) { out.set(sc.id, d); used.add(d.id); } else if (sc.display === 'window') out.set(sc.id, 'window');
  }
  for (const g of groups) for (const sc of cfg[g]) {
    if (out.has(sc.id)) continue;
    const free = all.find(d => d.id !== ctl.id && !used.has(d.id));
    if (free) { out.set(sc.id, free); used.add(free.id); } else out.set(sc.id, 'window');
  }
  return out;
}
function physSize(d) { return { w: Math.round(d.size.width * d.scaleFactor), h: Math.round(d.size.height * d.scaleFactor) }; }
function mainAudienceSize() {
  const cfg = screensCfg(), t = resolveTargets().get(cfg.audience[0]?.id);
  return t && t !== 'window' ? physSize(t) : { w: 1920, h: 1080 };
}
function settingsFor(id) {
  const cfg = screensCfg(), s = settingsNow();
  const aud = cfg.audience.find(x => x.id === id) || cfg.audience[0];
  const t = resolveTargets().get(aud?.id);
  return { ...s, resolution: aud?.resolution || s.resolution || 'auto', autoSize: t && t !== 'window' ? physSize(t) : { w: 1920, h: 1080 } };
}
function stageFor(id) {
  const sc = screensCfg().stage.find(x => x.id === id);
  return lastStage ? { ...lastStage, layout: sc?.layout || 'standard', screenName: sc?.name } : { layout: sc?.layout || 'standard' };
}
function applyScreens() {
  const cfg = screensCfg(), targets = resolveTargets();
  const want = new Map();
  if (groupOn.audience) cfg.audience.forEach(sc => want.set(sc.id, { sc, kind: 'audience' }));
  if (groupOn.stage) cfg.stage.forEach(sc => want.set(sc.id, { sc, kind: 'stage' }));
  for (const [id, w] of wins) {
    const t = targets.get(id), key = t === 'window' ? 'window' : t?.id;
    if (!want.has(id) || w.target !== key) { w.closing = true; w.win.destroy(); wins.delete(id); }
  }
  let n = 0;
  for (const [id, { sc, kind }] of want) {
    const w = wins.get(id);
    if (w) { w.win.setTitle(`${sc.name} — Pillar`); pushTo(id); continue; }
    createScreenWin(sc, kind, targets.get(id), n++);
  }
  keepAwake(groupOn.audience || groupOn.stage);
  notifyState();
}
// Stop the computer and displays sleeping while screens are on
let awakeId = null;
function keepAwake(on) {
  if (on && awakeId == null) awakeId = powerSaveBlocker.start('prevent-display-sleep');
  else if (!on && awakeId != null) { powerSaveBlocker.stop(awakeId); awakeId = null; }
}
function createScreenWin(sc, kind, target, n) {
  const isWin = target === 'window';
  const asp = (() => { const m = String(settingsFor(sc.id).resolution).match(/^(\d+)x(\d+)$/); return m ? +m[2] / +m[1] : 9 / 16; })();
  // On macOS, native full screen would move the window into its own Space (with an
  // animation, and only one per display). Instead, cover the display with a borderless
  // window above the menu bar and Dock, like other presentation apps do.
  const macCover = IS_MAC && !isWin;
  const win = new BrowserWindow({
    x: isWin ? undefined : target.bounds.x, y: isWin ? undefined : target.bounds.y,
    width: isWin ? 960 : target.bounds.width, height: isWin ? Math.round(960 * asp) : target.bounds.height,
    frame: isWin, fullscreen: !isWin && !IS_MAC, autoHideMenuBar: true, backgroundColor: '#000000',
    title: `${sc.name} — Pillar`,
    ...(macCover ? { fullscreenable: false, enableLargerThanScreen: true, hasShadow: false, roundedCorners: false, movable: false, resizable: false, minimizable: false } : {}),
    webPreferences: { preload: path.join(__dirname, 'preload.js'), contextIsolation: true, backgroundThrottling: false }
  });
  if (macCover) {
    win.setAlwaysOnTop(true, 'screen-saver');
    win.setVisibleOnAllWorkspaces(true, { visibleOnFullScreen: true });
    win.setBounds(target.bounds);
  }
  if (isWin && n) { const [x, y] = win.getPosition(); win.setPosition(x + 40 * n, y + 40 * n); }
  win.setMenu(null);
  win.on('page-title-updated', e => e.preventDefault());   // keep the screen's own name as the title
  win.loadFile(path.join(__dirname, kind === 'audience' ? 'output.html' : 'stage.html'));
  const rec = { win, kind, target: isWin ? 'window' : target.id, id: sc.id };
  wins.set(sc.id, rec);
  win.on('closed', () => {
    if (rec.closing) return;
    wins.delete(sc.id);
    // Closing the last window of a group turns that group off
    if (![...wins.values()].some(w => w.kind === kind)) groupOn[kind] = false;
    keepAwake(groupOn.audience || groupOn.stage);
    notifyState();
  });
}
function pushTo(id) {
  const w = wins.get(id); if (!w) return;
  send(w.win, 'settings', settingsFor(w.kind === 'audience' ? id : null));
  if (w.kind === 'stage') send(w.win, 'stage', stageFor(id));
}
function notifyState() {
  send(control, 'output-state', groupOn.audience);
  send(control, 'stage-state', groupOn.stage);
}
function broadcast(ch, payload, kinds = ['audience', 'stage']) {
  for (const w of wins.values()) if (kinds.includes(w.kind)) send(w.win, ch, payload);
}
function identify() {
  const cfg = screensCfg(), targets = resolveTargets(), ctl = controlDisplay();
  screen.getAllDisplays().forEach((d, i) => {
    const names = [...cfg.audience, ...cfg.stage].filter(sc => targets.get(sc.id) !== 'window' && targets.get(sc.id)?.id === d.id).map(sc => sc.name);
    if (d.id === ctl.id) names.push('Pillar controls');
    const html = `<html><body style="margin:0;height:100vh;display:flex;align-items:center;justify-content:center;background:rgba(1,31,83,.85);color:#fff;font-family:-apple-system,BlinkMacSystemFont,Segoe UI,Arial,sans-serif;flex-direction:column;border:10px solid #fdc906;box-sizing:border-box">
      <div style="font-size:30vh;font-weight:800;color:#fdc906;line-height:1">${i + 1}</div>
      <div style="font-size:5vh;font-weight:600">${physSize(d).w} × ${physSize(d).h}${d.id === screen.getPrimaryDisplay().id ? ' · primary' : ''}</div>
      <div style="font-size:4vh;margin-top:2vh">${names.map(n => n.replace(/[<&]/g, '')).join(' · ') || 'Not used'}</div></body></html>`;
    const w = new BrowserWindow({ x: d.bounds.x, y: d.bounds.y, width: d.bounds.width, height: d.bounds.height, frame: false, transparent: true,
      alwaysOnTop: true, focusable: false, skipTaskbar: true, hasShadow: false, webPreferences: { javascript: false } });
    w.setIgnoreMouseEvents(true);
    w.loadURL('data:text/html;charset=utf-8,' + encodeURIComponent(html));
    setTimeout(() => { if (!w.isDestroyed()) w.destroy(); }, 3000);
  });
}

// ================= APPLICATION MENU =================
const MENU_TEXT = {
  en: { file: '&File', newPl: 'New Playlist', openPl: 'Open Playlist…', savePl: 'Save Playlist…', newSong: 'New Song', newText: 'New Text Slides',
    screens: 'Screen Configuration…', settings: 'Settings…', language: 'Language', exit: 'Exit', edit: '&Edit', undo: 'Undo', redo: 'Redo', cut: 'Cut',
    copy: 'Copy', paste: 'Paste', selectAll: 'Select All', view: '&View', audience: 'Audience Screens On/Off', stage: 'Stage Screens On/Off', bible: 'Bible Search',
    theme: 'Shape & Text Editor…', zoomIn: 'Zoom In', zoomOut: 'Zoom Out', zoomReset: 'Actual Size', full: 'Full Screen', help: '&Help', about: 'About Pillar',
    addMedia: 'Add media', chooseFile: 'Choose file', imgVid: 'Images & Video', saveSvc: 'Save playlist', openSvc: 'Open playlist', importBible: 'Import Bible (JSON)', aboutText: 'Church presentation software with a built-in searchable Bible.' },
  ko: { file: '파일(&F)', newPl: '새 재생목록', openPl: '재생목록 열기…', savePl: '재생목록 저장…', newSong: '새 찬양', newText: '새 텍스트 슬라이드',
    screens: '화면 구성…', settings: '설정…', language: '언어 (Language)', exit: '끝내기', edit: '편집(&E)', undo: '실행 취소', redo: '다시 실행', cut: '잘라내기',
    copy: '복사', paste: '붙여넣기', selectAll: '모두 선택', view: '보기(&V)', audience: '청중 화면 켜기/끄기', stage: '무대 화면 켜기/끄기', bible: '성경 검색',
    theme: '도형 및 텍스트 편집기…', zoomIn: '확대', zoomOut: '축소', zoomReset: '실제 크기', full: '전체 화면', help: '도움말(&H)', about: 'Pillar 정보',
    addMedia: '미디어 추가', chooseFile: '파일 선택', imgVid: '이미지 및 동영상', saveSvc: '재생목록 저장', openSvc: '재생목록 열기', importBible: '성경 가져오기 (JSON)', aboutText: '검색 가능한 성경이 들어 있는 교회 프레젠테이션 프로그램입니다.' },
  ja: { file: 'ファイル(&F)', newPl: '新しいプレイリスト', openPl: 'プレイリストを開く…', savePl: 'プレイリストを保存…', newSong: '新しい曲', newText: '新しいテキストスライド',
    screens: 'スクリーン構成…', settings: '設定…', language: '言語 (Language)', exit: '終了', edit: '編集(&E)', undo: '元に戻す', redo: 'やり直し', cut: '切り取り',
    copy: 'コピー', paste: '貼り付け', selectAll: 'すべて選択', view: '表示(&V)', audience: 'オーディエンス画面のオン/オフ', stage: 'ステージ画面のオン/オフ', bible: '聖書を検索',
    theme: '図形とテキストのエディター…', zoomIn: '拡大', zoomOut: '縮小', zoomReset: '実際のサイズ', full: '全画面表示', help: 'ヘルプ(&H)', about: 'Pillar について',
    addMedia: 'メディアを追加', chooseFile: 'ファイルを選択', imgVid: '画像と動画', saveSvc: 'プレイリストを保存', openSvc: 'プレイリストを開く', importBible: '聖書を読み込む (JSON)', aboutText: '検索できる聖書を内蔵した教会向けプレゼンテーションソフトです。' }
};
let appMenu = null;
module.exports.getMenu = () => appMenu;
const L = () => MENU_TEXT[settingsNow().lang] || MENU_TEXT.en;
function buildMenu() {
  const m = L(), cmd = c => () => send(control, 'menu', c), lang = settingsNow().lang || 'en';
  const template = [
    { label: m.file, submenu: [
      { label: m.newPl, accelerator: 'CmdOrCtrl+N', click: cmd('newPlaylist') },
      { label: m.openPl, accelerator: 'CmdOrCtrl+O', click: cmd('openPlaylist') },
      { label: m.savePl, accelerator: 'CmdOrCtrl+S', click: cmd('savePlaylist') },
      { type: 'separator' },
      { label: m.newSong, click: cmd('newSong') },
      { label: m.newText, click: cmd('newText') },
      { type: 'separator' },
      { label: m.screens, click: cmd('screens') },
      { label: m.settings, accelerator: 'CmdOrCtrl+,', click: cmd('settings') },
      { label: m.language, submenu: [['en', 'English'], ['ko', '한국어 (Korean)'], ['ja', '日本語 (Japanese)']].map(([code, label]) => ({
        label, type: 'radio', checked: lang === code, click: () => send(control, 'menu', 'lang:' + code) })) },
      ...(IS_MAC ? [] : [{ type: 'separator' }, { label: m.exit, role: 'quit' }])
    ] },
    { label: m.edit, submenu: [
      { label: m.undo, role: 'undo' }, { label: m.redo, role: 'redo' }, { type: 'separator' },
      { label: m.cut, role: 'cut' }, { label: m.copy, role: 'copy' }, { label: m.paste, role: 'paste' }, { label: m.selectAll, role: 'selectAll' }
    ] },
    { label: m.view, submenu: [
      { label: m.audience, accelerator: 'F5', registerAccelerator: false, click: cmd('audience') },
      { label: m.stage, click: cmd('stage') },
      { type: 'separator' },
      { label: m.bible, accelerator: 'CmdOrCtrl+F', registerAccelerator: false, click: cmd('bible') },
      { label: m.theme, click: cmd('theme') },
      { type: 'separator' },
      { label: m.zoomIn, role: 'zoomIn' }, { label: m.zoomOut, role: 'zoomOut' }, { label: m.zoomReset, role: 'resetZoom' },
      { type: 'separator' }, { label: m.full, role: 'togglefullscreen' }
    ] },
    ...(IS_MAC ? [{ role: 'windowMenu' }] : []),
    { label: m.help, submenu: [{ label: m.about, click: showAbout }] }
  ];
  if (IS_MAC) {
    // macOS: the first menu is the app menu, and labels have no &-mnemonics.
    // Settings lives here (⌘,) as Mac users expect, instead of under File.
    const file = template[0].submenu, i = file.findIndex(x => x.label === m.settings);
    if (i >= 0) file.splice(i, 1);
    template.unshift({ label: app.name, submenu: [
      { label: m.about, click: showAbout },
      { type: 'separator' },
      { label: m.settings, accelerator: 'Cmd+,', click: cmd('settings') },
      { type: 'separator' },
      { role: 'services' },
      { type: 'separator' },
      { role: 'hide' }, { role: 'hideOthers' }, { role: 'unhide' },
      { type: 'separator' },
      { role: 'quit' }
    ] });
    const strip = items => items.forEach(it => { if (it.label) it.label = it.label.replace(/\(&\w\)|&/g, ''); if (Array.isArray(it.submenu)) strip(it.submenu); });
    strip(template);
  }
  const menu = Menu.buildFromTemplate(template);
  appMenu = menu;
  if (IS_MAC) Menu.setApplicationMenu(menu);
  else if (control) control.setMenu(menu);
}
function showAbout() {
  dialog.showMessageBox(control, { type: 'info', title: 'Pillar', message: 'Pillar ' + app.getVersion(), detail: L().aboutText });
}

function createControl() {
  control = new BrowserWindow({
    width: 1560, height: 940, minWidth: 1240, minHeight: 740,
    title: 'Pillar', backgroundColor: '#26292e', icon: path.join(__dirname, 'assets', 'icon.png'),
    webPreferences: { preload: path.join(__dirname, 'preload.js'), contextIsolation: true }
  });
  control.loadFile(path.join(__dirname, 'control.html'));
  buildMenu();
  control.on('closed', () => {
    control = null;
    for (const w of wins.values()) { w.closing = true; w.win.destroy(); }
    app.quit();
  });
}

function send(win, ch, payload) {
  if (win && !win.isDestroyed()) win.webContents.send(ch, payload);
}

let lastLive = null;
let lastStage = null;
let lastMedia = null;

app.whenReady().then(() => {
  migrateOldData();
  if (IS_MAC && app.dock) app.dock.setIcon(path.join(__dirname, 'assets', 'icon.png'));
  if (!IS_MAC) Menu.setApplicationMenu(null);   // Windows: the menu lives on the control window
  // Let the theme editor list installed fonts (Local Font Access API)
  const { session } = require('electron');
  session.defaultSession.setPermissionCheckHandler((_wc, perm) => perm === 'local-fonts');
  session.defaultSession.setPermissionRequestHandler((_wc, perm, cb) => cb(perm === 'local-fonts'));
  createControl();

  ipcMain.handle('store:load', () => readStore());
  ipcMain.handle('store:save', (_e, s) => { writeStore(s); return true; });

  ipcMain.handle('bible:list', () => {
    const list = BUILTIN_BIBLES.map(b => ({ ...b, builtin: true }));
    try {
      for (const f of fs.readdirSync(bibleDir())) {
        if (!f.endsWith('.json')) continue;
        try {
          const b = JSON.parse(fs.readFileSync(path.join(bibleDir(), f), 'utf8'));
          list.push({ id: b.id || path.basename(f, '.json'), name: b.name || f, builtin: false });
        } catch {}
      }
    } catch {}
    return list;
  });
  ipcMain.handle('bible:load', (_e, id) => {
    if (BUILTIN_BIBLES.some(b => b.id === id)) return JSON.parse(fs.readFileSync(path.join(__dirname, 'bibles', id + '.json'), 'utf8'));
    for (const f of fs.readdirSync(bibleDir())) {
      const b = JSON.parse(fs.readFileSync(path.join(bibleDir(), f), 'utf8'));
      if ((b.id || path.basename(f, '.json')) === id) return b;
    }
    throw new Error('Bible not found: ' + id);
  });
  ipcMain.handle('bible:import', async () => {
    const r = await dialog.showOpenDialog(control, {
      title: L().importBible, properties: ['openFile'],
      filters: [{ name: 'Bible JSON', extensions: ['json'] }]
    });
    if (r.canceled || !r.filePaths[0]) return null;
    const raw = JSON.parse(fs.readFileSync(r.filePaths[0], 'utf8').replace(/^﻿/, ''));
    const b = normalizeBible(raw, path.basename(r.filePaths[0], '.json'));
    fs.mkdirSync(bibleDir(), { recursive: true });
    fs.writeFileSync(path.join(bibleDir(), b.id + '.json'), JSON.stringify(b));
    return { id: b.id, name: b.name };
  });

  ipcMain.handle('file:pickMedia', async (_e, multi) => {
    const r = await dialog.showOpenDialog(control, {
      title: multi ? L().addMedia : L().chooseFile, properties: multi ? ['openFile', 'multiSelections'] : ['openFile'],
      filters: [{ name: L().imgVid, extensions: ['jpg', 'jpeg', 'png', 'gif', 'webp', 'bmp', 'mp4', 'webm', 'mov', 'm4v'] }]
    });
    return r.canceled ? null : (multi ? r.filePaths : r.filePaths[0]);
  });
  ipcMain.handle('file:exportShow', async (_e, data) => {
    const r = await dialog.showSaveDialog(control, { title: L().saveSvc, defaultPath: 'service.pillar', filters: [{ name: 'Pillar playlist', extensions: ['pillar'] }] });
    if (r.canceled) return false;
    fs.writeFileSync(r.filePath, JSON.stringify(data, null, 2));
    return true;
  });
  ipcMain.handle('file:importShow', async () => {
    const r = await dialog.showOpenDialog(control, { title: L().openSvc, properties: ['openFile'], filters: [{ name: 'Pillar playlist', extensions: ['pillar', 'pulpit', 'json'] }] });
    if (r.canceled) return null;
    return JSON.parse(fs.readFileSync(r.filePaths[0], 'utf8'));
  });

  ipcMain.handle('displays', () => {
    const ctl = controlDisplay(), prim = screen.getPrimaryDisplay();
    return screen.getAllDisplays().map((d, i) => ({ id: d.id, index: i + 1, bounds: d.bounds, size: physSize(d), primary: d.id === prim.id, control: d.id === ctl.id,
      label: `Display ${i + 1} — ${physSize(d).w}×${physSize(d).h}${d.id === prim.id ? ' (primary)' : ''}` }));
  });
  ipcMain.handle('screens:targets', () => {
    const t = resolveTargets(); const out = {};
    for (const [id, d] of t) out[id] = d === 'window' ? 'window' : d.id;
    return out;
  });
  ipcMain.on('screens:apply', (_e, cfg) => { settingsNow().screens = cfg; applyScreens(); });
  ipcMain.on('screens:group', (_e, kind, on) => { groupOn[kind] = !!on; applyScreens(); });
  ipcMain.on('screens:identify', () => identify());
  // Older calls kept for compatibility
  ipcMain.on('output:open', () => { groupOn.audience = true; applyScreens(); });
  ipcMain.on('output:close', () => { groupOn.audience = false; applyScreens(); });
  ipcMain.on('stage:open', () => { groupOn.stage = true; applyScreens(); });
  ipcMain.on('stage:close', () => { groupOn.stage = false; applyScreens(); });
  ipcMain.on('stage:reopen', () => applyScreens());
  ipcMain.on('stage', (_e, st) => { lastStage = st; for (const w of wins.values()) if (w.kind === 'stage') send(w.win, 'stage', stageFor(w.id)); });

  ipcMain.on('live', (_e, payload) => { lastLive = payload; broadcast('live', payload); });
  ipcMain.on('media', (_e, md) => { lastMedia = md; broadcast('media', md); });
  ipcMain.on('media-ctl', (_e, c) => broadcast('media-ctl', c));
  ipcMain.on('settings', (_e, s) => {
    const langChanged = (cur?.lang || 'en') !== (s.lang || 'en');
    cur = s; for (const w of wins.values()) pushTo(w.id);
    if (langChanged) buildMenu();
  });
  ipcMain.handle('output:size', () => mainAudienceSize());
  ipcMain.on('ready', (e) => {
    const w = [...wins.values()].find(x => x.win.webContents === e.sender);
    e.sender.send('settings', settingsFor(w && w.kind === 'audience' ? w.id : null));
    if (lastLive) e.sender.send('live', lastLive);
    if (lastMedia) e.sender.send('media', lastMedia);
    if (w && w.kind === 'stage') e.sender.send('stage', stageFor(w.id));
  });
  // Keyboard on output/stage window forwards navigation to control
  ipcMain.on('nav', (_e, dir) => send(control, 'nav', dir));

  const displaysChanged = () => { applyScreens(); send(control, 'displays-changed'); };
  screen.on('display-added', displaysChanged);
  screen.on('display-removed', displaysChanged);
});

app.on('window-all-closed', () => app.quit());
app.on('will-quit', () => keepAwake(false));

// Accepts several common Bible JSON layouts and converts them to
// { id, name, books: [{ name, chapters: [[verse, ...], ...] }] }
function normalizeBible(raw, fallbackId) {
  const id = (raw.id || raw.abbreviation || raw.translation || fallbackId).toString().toUpperCase().replace(/[^A-Z0-9_-]/g, '');
  const name = raw.name || raw.translation || id;
  // Format A: already ours, or thiagobodruk style [{name, chapters:[[...]]}]
  const arr = Array.isArray(raw) ? raw : raw.books;
  if (Array.isArray(arr) && arr.length && Array.isArray(arr[0].chapters)) {
    return {
      id, name,
      books: arr.map(b => ({
        name: b.name || b.book,
        chapters: b.chapters.map(c => Array.isArray(c) ? c.map(v => typeof v === 'string' ? v : (v.text || '')) :
          (c.verses || []).map(v => typeof v === 'string' ? v : (v.text || '')))
      }))
    };
  }
  // Format B: flat verse list [{book_name|book, chapter, verse, text}]
  const verses = raw.verses || (Array.isArray(raw) ? raw : null);
  if (Array.isArray(verses) && verses.length && verses[0].text != null) {
    const books = [];
    const index = new Map();
    for (const v of verses) {
      const bn = v.book_name || v.book || v.name;
      if (!index.has(bn)) { index.set(bn, { name: String(bn), chapters: [] }); books.push(index.get(bn)); }
      const b = index.get(bn);
      const c = (v.chapter | 0) - 1, n = (v.verse | 0) - 1;
      (b.chapters[c] ||= [])[n] = String(v.text).trim();
    }
    books.forEach(b => { b.chapters = b.chapters.map(c => (c || []).map(x => x || '')); });
    return { id, name, books };
  }
  throw new Error('Unrecognised Bible JSON format');
}

