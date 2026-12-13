// PulpitShow - remote control server (main process)
//
// Lets the PulpitShow Remote Android app (or anything that speaks HTTP) drive the
// control window over the local network. No extra npm packages are needed.
//
//   GET  /api/info                      name and version (no PIN needed; used by discovery)
//   GET  /api/state                     the latest state snapshot (JSON)
//   GET  /api/events                    Server-Sent Events: "state" every time something changes
//   POST /api/cmd   {"cmd": "...", ...} run a command in the control window, returns {ok, ...}
//   GET  /api/preview.jpg               a small picture of what the audience sees
//
// Every /api call except /api/info needs the PIN, as the X-PIN header or ?pin=.
// UDP port DISCOVERY_PORT answers "PULPITSHOW_DISCOVER" so the app can find computers.
const http = require('http');
const dgram = require('dgram');
const os = require('os');
const crypto = require('crypto');

const DISCOVERY_PORT = 1790;
const DISCOVER_MSG = 'PULPITSHOW_DISCOVER';
const MAX_BODY = 64 * 1024;

function createRemote({ version, sendToControl, capturePreview }) {
  let server = null, udp = null, cfg = { enabled: false, port: 1789, pin: '' };
  let status = { running: false, error: null };
  let snapshot = null, snapshotJson = 'null';
  const clients = new Set();            // open SSE responses
  const pending = new Map();            // request id -> { resolve, timer }
  const failures = new Map();           // ip -> { n, until }
  let seq = 0, onChange = () => {};

  // ---------- helpers ----------
  function addresses() {
    const out = [];
    for (const [name, list] of Object.entries(os.networkInterfaces())) {
      for (const a of list || []) if (a.family === 'IPv4' && !a.internal) out.push({ name, address: a.address });
    }
    return out;
  }
  function info() {
    return { ...status, enabled: !!cfg.enabled, port: cfg.port, pin: cfg.pin, clients: clients.size, addresses: addresses() };
  }
  function pinOk(req, url) {
    const given = String(req.headers['x-pin'] || url.searchParams.get('pin') || '');
    const want = String(cfg.pin || '');
    if (!want) return false;
    const a = Buffer.from(given), b = Buffer.from(want);
    return a.length === b.length && crypto.timingSafeEqual(a, b);
  }
  function locked(ip) {
    const f = failures.get(ip);
    return f && f.until > Date.now();
  }
  function fail(ip) {
    const f = failures.get(ip) || { n: 0, until: 0 };
    f.n++;
    if (f.n >= 8) { f.until = Date.now() + 60_000; f.n = 0; }
    failures.set(ip, f);
  }
  function json(res, code, obj) {
    const body = JSON.stringify(obj);
    res.writeHead(code, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
    res.end(body);
  }
  function readBody(req) {
    return new Promise((resolve, reject) => {
      let size = 0; const chunks = [];
      req.on('data', c => { size += c.length; if (size > MAX_BODY) { reject(new Error('Too large')); req.destroy(); } else chunks.push(c); });
      req.on('end', () => resolve(Buffer.concat(chunks).toString('utf8')));
      req.on('error', reject);
    });
  }
  function runCommand(body) {
    return new Promise(resolve => {
      const id = ++seq;
      const timer = setTimeout(() => { pending.delete(id); resolve({ ok: false, error: 'PulpitShow did not answer' }); }, 8000);
      pending.set(id, { resolve, timer });
      if (!sendToControl('remote', { ...body, rid: id })) { clearTimeout(timer); pending.delete(id); resolve({ ok: false, error: 'PulpitShow is not ready' }); }
    });
  }

  // ---------- HTTP ----------
  async function handle(req, res) {
    const url = new URL(req.url, 'http://x');
    const ip = req.socket.remoteAddress || '';
    if (url.pathname === '/api/info') return json(res, 200, { app: 'PulpitShow', version, name: os.hostname() });
    if (!url.pathname.startsWith('/api/')) {
      res.writeHead(200, { 'Content-Type': 'text/plain; charset=utf-8' });
      return res.end('PulpitShow remote control is running. Use the PulpitShow Remote app to connect.\n');
    }
    if (locked(ip)) return json(res, 429, { ok: false, error: 'Too many wrong PINs. Wait a minute and try again.' });
    if (!pinOk(req, url)) { fail(ip); return json(res, 401, { ok: false, error: 'Wrong PIN' }); }
    failures.delete(ip);

    if (url.pathname === '/api/state' && req.method === 'GET') {
      res.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8', 'Cache-Control': 'no-store' });
      return res.end(stamped());
    }
    if (url.pathname === '/api/events' && req.method === 'GET') {
      res.writeHead(200, { 'Content-Type': 'text/event-stream; charset=utf-8', 'Cache-Control': 'no-store', Connection: 'keep-alive', 'X-Accel-Buffering': 'no' });
      res.write('retry: 2000\n\n');
      res.write(`event: state\ndata: ${stamped()}\n\n`);
      clients.add(res);
      req.socket.setNoDelay(true);
      req.on('close', () => { clients.delete(res); onChange(); });
      onChange();
      return;
    }
    if (url.pathname === '/api/cmd' && req.method === 'POST') {
      let body;
      try { body = JSON.parse(await readBody(req) || '{}'); } catch { return json(res, 400, { ok: false, error: 'Bad JSON' }); }
      if (!body || typeof body.cmd !== 'string') return json(res, 400, { ok: false, error: 'Missing cmd' });
      return json(res, 200, await runCommand(body));
    }
    if (url.pathname === '/api/preview.jpg' && req.method === 'GET') {
      const w = Math.max(160, Math.min(1280, parseInt(url.searchParams.get('w'), 10) || 640));
      const jpg = await capturePreview(w).catch(() => null);
      if (!jpg) { res.writeHead(204); return res.end(); }
      res.writeHead(200, { 'Content-Type': 'image/jpeg', 'Content-Length': jpg.length, 'Cache-Control': 'no-store' });
      return res.end(jpg);
    }
    json(res, 404, { ok: false, error: 'Not found' });
  }

  // Timer values move every second, so they are added when sent rather than compared.
  let volatile = () => ({});
  function stamped() {
    if (!snapshot) return JSON.stringify({ ready: false, now: Date.now() });
    return JSON.stringify({ ...snapshot, ...volatile(), ready: true, now: Date.now() });
  }
  function broadcast() {
    const msg = `event: state\ndata: ${stamped()}\n\n`;
    for (const res of clients) res.write(msg);
  }
  const ping = setInterval(() => { for (const res of clients) res.write(': ping\n\n'); }, 15000);
  ping.unref?.();

  // ---------- discovery ----------
  function startUdp() {
    if (udp) return;
    udp = dgram.createSocket({ type: 'udp4', reuseAddr: true });
    udp.on('error', () => { try { udp.close(); } catch {} udp = null; });
    udp.on('message', (msg, rinfo) => {
      if (!cfg.enabled || msg.toString('utf8').trim() !== DISCOVER_MSG) return;
      const reply = Buffer.from(JSON.stringify({ app: 'PulpitShow', name: os.hostname(), port: cfg.port, version }));
      udp.send(reply, rinfo.port, rinfo.address);
    });
    udp.bind(DISCOVERY_PORT);
  }
  function stopUdp() { if (udp) { try { udp.close(); } catch {} udp = null; } }

  // ---------- lifecycle ----------
  function stop() {
    for (const res of clients) { try { res.end(); } catch {} }
    clients.clear();
    if (server) { server.close(); server = null; }
    stopUdp();
    status = { running: false, error: null };
  }
  function start() {
    stop();
    if (!cfg.enabled) return onChange();
    server = http.createServer((req, res) => handle(req, res).catch(err => { try { json(res, 500, { ok: false, error: err.message }); } catch {} }));
    server.on('error', err => {
      status = { running: false, error: err.code === 'EADDRINUSE' ? `Port ${cfg.port} is already in use. Choose another port.` : err.message };
      server = null; onChange();
    });
    server.listen(cfg.port, '0.0.0.0', () => { status = { running: true, error: null }; onChange(); });
    startUdp();
  }

  return {
    configure(next) {
      next = { enabled: !!next?.enabled, port: Math.max(1024, Math.min(65535, parseInt(next?.port, 10) || 1789)), pin: String(next?.pin || '') };
      const restart = next.enabled !== cfg.enabled || next.port !== cfg.port || (next.enabled && !server);
      const pinChanged = next.pin !== cfg.pin;
      cfg = next;
      if (restart) start();
      else if (pinChanged) { for (const res of clients) { try { res.end(); } catch {} } clients.clear(); onChange(); }
    },
    setState(s, vol) {
      snapshot = s;
      if (vol) volatile = () => vol;
      const j = JSON.stringify(s);
      if (j !== snapshotJson) { snapshotJson = j; broadcast(); }
    },
    reply(id, result) {
      const p = pending.get(id); if (!p) return;
      clearTimeout(p.timer); pending.delete(id); p.resolve(result);
    },
    info,
    onChange(fn) { onChange = fn; },
    stop
  };
}

module.exports = { createRemote, DISCOVERY_PORT };
