// The connection to Pillar: Pillar Remote's HTTP API, the same one the PillarRemote phone app uses.
//   GET  /api/events  text/event-stream: "event: state" + the whole state as JSON whenever it changes
//   POST /api/cmd     {"cmd": "next", ...} -> {"ok": true} or {"ok": false, "error": "..."}
// Every request carries the PIN in an X-PIN header. Five wrong PINs lock this computer out for a minute.
'use strict'

const http = require('node:http')
const { EventEmitter } = require('node:events')

const RETRY_MS = 2000
const STALE_MS = 40000 // Pillar sends ": ping" every 15 s, so silence this long means the link is dead

class PillarConnection extends EventEmitter {
	/**
	 * @param {{host: string, port: number, pin: string}} cfg
	 * events: 'state' (state object), 'status' (status, message)
	 *   status: 'connecting' | 'ok' | 'bad_pin' | 'locked' | 'error'
	 */
	constructor(cfg) {
		super()
		this.host = String(cfg.host || '127.0.0.1').trim() || '127.0.0.1'
		this.port = Number(cfg.port) || 1789
		this.pin = String(cfg.pin || '').trim()
		this.state = null
		this.status = 'connecting'
		this._req = null
		this._retry = null
		this._stale = null
		this._stopped = true
	}

	start() {
		this._stopped = false
		this._open()
	}

	stop() {
		this._stopped = true
		clearTimeout(this._retry)
		clearTimeout(this._stale)
		this._retry = this._stale = null
		if (this._req) {
			this._req.destroy()
			this._req = null
		}
	}

	_setStatus(status, message) {
		if (status === this.status && message === this._message) return
		this.status = status
		this._message = message
		this.emit('status', status, message)
	}

	_later(ms) {
		if (this._stopped) return
		clearTimeout(this._retry)
		this._retry = setTimeout(() => this._open(), ms)
	}

	_touch() {
		clearTimeout(this._stale)
		this._stale = setTimeout(() => {
			if (this._req) this._req.destroy(new Error('Pillar stopped answering'))
		}, STALE_MS)
	}

	_open() {
		if (this._stopped) return
		if (this._req) this._req.destroy()
		if (this.status !== 'ok') this._setStatus('connecting', `Connecting to ${this.host}:${this.port}`)
		const req = http.request({
			host: this.host,
			port: this.port,
			path: '/api/events',
			method: 'GET',
			headers: { 'X-PIN': this.pin, Accept: 'text/event-stream' },
			timeout: 8000,
		})
		this._req = req
		let ended = false
		const finish = (status, message, retryMs) => {
			if (ended || req !== this._req) return
			ended = true
			this._req = null
			clearTimeout(this._stale)
			this._setStatus(status, message)
			this._later(retryMs)
		}
		req.on('timeout', () => req.destroy(new Error('No answer')))
		req.on('error', (e) => {
			const msg =
				e.code === 'ECONNREFUSED'
					? `Pillar isn't answering at ${this.host}:${this.port}. Is Pillar open, with Pillar Remote turned on?`
					: e.code === 'ENOTFOUND' || e.code === 'EAI_AGAIN'
						? `Can't find the computer "${this.host}"`
						: `Lost Pillar: ${e.message}`
			finish('error', msg, RETRY_MS)
		})
		req.on('response', (res) => {
			if (res.statusCode !== 200) {
				let body = ''
				res.setEncoding('utf8')
				res.on('data', (d) => (body += d))
				res.on('end', () => {
					let err = ''
					try {
						err = JSON.parse(body).error || ''
					} catch {
						/* not JSON */
					}
					if (res.statusCode === 401) finish('bad_pin', 'Wrong PIN: enter the PIN shown in Pillar ▸ Remote', 15000)
					else if (res.statusCode === 429) finish('locked', 'Too many wrong PINs: Pillar will listen again in a minute', 61000)
					else finish('error', `Pillar answered ${res.statusCode} ${err}`.trim(), RETRY_MS * 2)
				})
				return
			}
			res.setEncoding('utf8')
			this._setStatus('ok', `Connected to Pillar at ${this.host}:${this.port}`)
			this._touch()
			let buf = ''
			res.on('data', (chunk) => {
				this._touch()
				buf += chunk.replace(/\r\n/g, '\n')
				let end
				while ((end = buf.indexOf('\n\n')) >= 0) {
					const block = buf.slice(0, end)
					buf = buf.slice(end + 2)
					this._event(block)
				}
				if (buf.length > 64 * 1024 * 1024) buf = '' // never keep a broken stream forever
			})
			res.on('end', () => finish('error', 'Pillar closed the connection', RETRY_MS))
			res.on('error', () => finish('error', 'Pillar closed the connection', RETRY_MS))
		})
		req.end()
	}

	_event(block) {
		let event = 'message'
		const data = []
		for (const line of block.split('\n')) {
			if (line.startsWith(':')) continue // ping
			const c = line.indexOf(':')
			const field = c < 0 ? line : line.slice(0, c)
			let value = c < 0 ? '' : line.slice(c + 1)
			if (value.startsWith(' ')) value = value.slice(1)
			if (field === 'event') event = value
			else if (field === 'data') data.push(value)
		}
		if (event !== 'state' || !data.length) return
		try {
			const s = JSON.parse(data.join('\n'))
			if (!s || typeof s !== 'object') return
			this.state = s
			this.emit('state', s)
		} catch {
			/* a broken message: the next one replaces it */
		}
	}

	/**
	 * Send a command. Resolves {ok: true, ...} or {ok: false, error}; never rejects.
	 * @param {object} cmd e.g. {cmd: 'next'}
	 */
	command(cmd) {
		return new Promise((resolve) => {
			const body = Buffer.from(JSON.stringify(cmd))
			const req = http.request(
				{
					host: this.host,
					port: this.port,
					path: '/api/cmd',
					method: 'POST',
					headers: { 'X-PIN': this.pin, 'Content-Type': 'application/json', 'Content-Length': body.length },
					timeout: 5000,
				},
				(res) => {
					let text = ''
					res.setEncoding('utf8')
					res.on('data', (d) => (text += d))
					res.on('end', () => {
						try {
							const r = JSON.parse(text)
							resolve(r && typeof r === 'object' ? r : { ok: false, error: 'Bad answer from Pillar' })
						} catch {
							resolve({ ok: false, error: `Pillar answered ${res.statusCode}` })
						}
					})
				},
			)
			req.on('timeout', () => req.destroy(new Error('Pillar did not answer')))
			req.on('error', (e) => resolve({ ok: false, error: e.message }))
			req.end(body)
		})
	}
}

module.exports = { PillarConnection }
