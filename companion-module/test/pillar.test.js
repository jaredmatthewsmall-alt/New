// The connection to Pillar, against a small stand-in for Pillar Remote's HTTP API
'use strict'

const test = require('node:test')
const assert = require('node:assert')
const http = require('node:http')
const { PillarConnection } = require('../src/pillar')

function fakePillar(pin) {
	const clients = new Set()
	const received = []
	let state = { ready: true, app: 'Pillar', liveIdx: -1, slides: [] }
	const server = http.createServer((req, res) => {
		if (req.headers['x-pin'] !== pin) {
			res.writeHead(401, { 'Content-Type': 'application/json' })
			return res.end(JSON.stringify({ ok: false, error: 'Wrong PIN' }))
		}
		if (req.url === '/api/events') {
			res.writeHead(200, { 'Content-Type': 'text/event-stream' })
			res.write('retry: 2000\n\nevent: state\ndata: ' + JSON.stringify(state) + '\n\n')
			clients.add(res)
			req.on('close', () => clients.delete(res))
			return
		}
		if (req.url === '/api/cmd' && req.method === 'POST') {
			let body = ''
			req.on('data', (d) => (body += d))
			req.on('end', () => {
				const c = JSON.parse(body)
				received.push(c)
				res.writeHead(200, { 'Content-Type': 'application/json' })
				res.end(JSON.stringify(c.cmd === 'bad' ? { ok: false, error: 'Nope' } : { ok: true }))
			})
			return
		}
		res.writeHead(404)
		res.end()
	})
	return {
		server,
		received,
		clients,
		push(s) {
			state = s
			// split the message in two writes, as TCP may
			const msg = 'event: state\r\ndata: ' + JSON.stringify(s) + '\r\n\r\n: ping\n\n'
			for (const c of clients) {
				c.write(msg.slice(0, 7))
				c.write(msg.slice(7))
			}
		},
		listen: () => new Promise((r) => server.listen(0, '127.0.0.1', () => r(server.address().port))),
		close: () => {
			for (const c of clients) c.destroy()
			return new Promise((r) => server.close(r))
		},
	}
}

const once = (em, ev) => new Promise((r) => em.once(ev, (...a) => r(a)))

test('connects, receives state, sends commands', async () => {
	const fake = fakePillar('1234')
	const port = await fake.listen()
	const p = new PillarConnection({ host: '127.0.0.1', port, pin: '1234' })
	const first = once(p, 'state')
	p.start()
	const [s0] = await first
	assert.strictEqual(s0.app, 'Pillar')
	assert.strictEqual(p.status, 'ok')
	const next = once(p, 'state')
	fake.push({ ready: true, liveIdx: 1, slides: [{ text: 'a' }, { text: 'b\nc' }] })
	const [s1] = await next
	assert.strictEqual(s1.slides[1].text, 'b\nc')
	assert.deepStrictEqual(await p.command({ cmd: 'next' }), { ok: true })
	assert.deepStrictEqual(await p.command({ cmd: 'bad' }), { ok: false, error: 'Nope' })
	assert.deepStrictEqual(fake.received.map((c) => c.cmd), ['next', 'bad'])
	p.stop()
	await fake.close()
})

test('wrong PIN is reported', async () => {
	const fake = fakePillar('1234')
	const port = await fake.listen()
	const p = new PillarConnection({ host: '127.0.0.1', port, pin: '9999' })
	const st = new Promise((r) => p.on('status', (s, m) => s === 'bad_pin' && r(m)))
	p.start()
	assert.match(await st, /Wrong PIN/)
	p.stop()
	await fake.close()
})

test('reconnects after Pillar restarts', async () => {
	const fake = fakePillar('1234')
	const port = await fake.listen()
	const p = new PillarConnection({ host: '127.0.0.1', port, pin: '1234' })
	p.start()
	await once(p, 'state')
	const lost = new Promise((r) => p.on('status', (s) => s === 'error' && r()))
	await fake.close()
	await lost
	const fake2 = fakePillar('1234')
	await new Promise((r) => fake2.server.listen(port, '127.0.0.1', r))
	const back = await once(p, 'state')
	assert.strictEqual(back[0].app, 'Pillar')
	assert.strictEqual(p.status, 'ok')
	p.stop()
	await fake2.close()
})

test('nothing there: a clear message and no exception', async () => {
	const p = new PillarConnection({ host: '127.0.0.1', port: 1, pin: '1234' })
	const st = new Promise((r) => p.on('status', (s, m) => s === 'error' && r(m)))
	p.start()
	assert.match(await st, /isn't answering/)
	const r = await p.command({ cmd: 'next' })
	assert.strictEqual(r.ok, false)
	p.stop()
})
