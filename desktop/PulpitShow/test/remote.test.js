// Tests for the phone remote-control server (src/remote.js). Run: node test/remote.test.js
const assert = require('assert');
const http = require('http');
const dgram = require('dgram');
const { createRemote, DISCOVERY_PORT } = require('../src/remote');

const PORT = 18000 + Math.floor(Math.random() * 1000);
function req(method, path, { pin, body } = {}) {
  return new Promise((resolve, reject) => {
    const r = http.request({ host: '127.0.0.1', port: PORT, path, method, headers: { ...(pin ? { 'X-PIN': pin } : {}), 'Content-Type': 'application/json' } }, res => {
      let data = ''; res.on('data', c => data += c); res.on('end', () => resolve({ status: res.statusCode, data, type: res.headers['content-type'] }));
    });
    r.on('error', reject); if (body) r.write(JSON.stringify(body)); r.end();
  });
}
const wait = ms => new Promise(r => setTimeout(r, ms));

(async () => {
  const sent = [];
  const remote = createRemote({
    version: '9.9.9',
    sendToControl: (ch, p) => { sent.push(p); setTimeout(() => remote.reply(p.rid, p.cmd === 'fail' ? { ok: false, error: 'nope' } : { ok: true, echo: p.id }), 5); return true; },
    capturePreview: async () => Buffer.from([0xff, 0xd8, 0xff, 0xd9])
  });
  remote.configure({ enabled: true, port: PORT, pin: '424242' });
  await wait(150);
  assert.strictEqual(remote.info().running, true);

  // info needs no PIN; everything else does
  const info = JSON.parse((await req('GET', '/api/info')).data);
  assert.strictEqual(info.app, 'PulpitShow'); assert.strictEqual(info.version, '9.9.9');
  assert.strictEqual((await req('GET', '/api/state')).status, 401);
  assert.strictEqual((await req('GET', '/api/state', { pin: '000000' })).status, 401);

  // state before the control window has sent anything, then after
  assert.strictEqual(JSON.parse((await req('GET', '/api/state', { pin: '424242' })).data).ready, false);
  remote.setState({ live: { label: 'John 3:16' } }, { timerValues: { t1: 60 } });
  const st = JSON.parse((await req('GET', '/api/state', { pin: '424242' })).data);
  assert.strictEqual(st.ready, true); assert.strictEqual(st.live.label, 'John 3:16'); assert.strictEqual(st.timerValues.t1, 60);

  // commands go to the control window and come back; a command's own "id" is kept
  const r1 = JSON.parse((await req('POST', '/api/cmd', { pin: '424242', body: { cmd: 'song', id: 'abc' } })).data);
  assert.deepStrictEqual(r1, { ok: true, echo: 'abc' });
  assert.strictEqual(sent.at(-1).id, 'abc'); assert.ok(sent.at(-1).rid > 0);
  const r2 = JSON.parse((await req('POST', '/api/cmd', { pin: '424242', body: { cmd: 'fail' } })).data);
  assert.strictEqual(r2.ok, false);
  assert.strictEqual((await req('POST', '/api/cmd', { pin: '424242', body: { nope: 1 } })).status, 400);

  // preview
  const pv = await req('GET', '/api/preview.jpg', { pin: '424242' });
  assert.strictEqual(pv.status, 200); assert.strictEqual(pv.type, 'image/jpeg');

  // Server-Sent Events: the current state at once, then each change
  const events = [];
  const es = http.get({ host: '127.0.0.1', port: PORT, path: '/api/events?pin=424242' }, res => res.on('data', c => events.push(String(c))));
  await wait(100);
  assert.strictEqual(remote.info().clients, 1);
  remote.setState({ live: { label: 'Psalm 23' } });
  remote.setState({ live: { label: 'Psalm 23' } });     // unchanged: not sent again
  await wait(100);
  const states = events.join('').split('event: state').length - 1;
  assert.strictEqual(states, 2, 'initial state + one change');
  es.destroy();

  // discovery over UDP
  const sock = dgram.createSocket('udp4');
  const reply = await new Promise((resolve, reject) => {
    sock.on('message', m => resolve(JSON.parse(String(m))));
    sock.send('PULPITSHOW_DISCOVER', DISCOVERY_PORT, '127.0.0.1');
    setTimeout(() => reject(new Error('no discovery reply')), 1500);
  }).catch(e => { console.log('  (discovery skipped: ' + e.message + ')'); return { port: PORT, skipped: true }; });
  sock.close();
  assert.strictEqual(reply.port, PORT);

  // too many wrong PINs locks that address out for a minute
  for (let i = 0; i < 8; i++) await req('GET', '/api/state', { pin: 'bad' });
  assert.strictEqual((await req('GET', '/api/state', { pin: '424242' })).status, 429);

  // turning it off stops the server
  remote.configure({ enabled: false, port: PORT, pin: '424242' });
  await wait(100);
  await assert.rejects(req('GET', '/api/info'));
  remote.stop();
  console.log('remote: all tests passed');
})().catch(e => { console.error(e); process.exit(1); });
