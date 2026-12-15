// The Companion connection (instance) for one Pillar: Stream Deck buttons for Pillar, the worship presentation program.
// It connects to Pillar Remote (turn it on in Pillar: Remote ▸ Allow phones to control Pillar).
'use strict'

const { InstanceBase, InstanceStatus, Regex } = require('@companion-module/base')
const { PillarConnection } = require('./pillar')
const { actionDefinitions } = require('./actions')
const { feedbackDefinitions } = require('./feedbacks')
const { presetDefinitions } = require('./presets')
const logic = require('./logic')

class PillarInstance extends InstanceBase {
	constructor(internal) {
		super(internal)
		this.pillar = null
		this._choicesKey = null
		this._counts = null
		this._values = null
	}

	async init(config) {
		this.config = config
		this._define(null)
		this._label = this.label
		this.setPresetDefinitions(presetDefinitions(this.label))
		this._connect()
	}

	async destroy() {
		if (this.pillar) this.pillar.stop()
		this.pillar = null
	}

	async configUpdated(config) {
		this.config = config
		if (this.label !== this._label) {
			this._label = this.label
			this.setPresetDefinitions(presetDefinitions(this.label))
		}
		this._connect()
	}

	getConfigFields() {
		return [
			{
				type: 'static-text',
				id: 'info',
				width: 12,
				label: '',
				value:
					'In Pillar, open <b>Remote</b> and tick <b>Allow phones to control Pillar</b> (or use File ▸ Companion and Stream Deck ▸ Turn on Pillar Remote). ' +
					'Enter the address, port and PIN it shows. Use 127.0.0.1 when Pillar runs on this computer.',
			},
			{ type: 'textinput', id: 'host', label: 'Pillar computer address', width: 6, default: '127.0.0.1', regex: Regex.HOSTNAME },
			{ type: 'number', id: 'port', label: 'Port', width: 3, min: 1, max: 65535, default: 1789 },
			{ type: 'textinput', id: 'pin', label: 'PIN', width: 3, default: '', regex: '/^\\d{4}$/' },
		]
	}

	_connect() {
		if (this.pillar) this.pillar.stop()
		const c = this.config || {}
		this.pillar = new PillarConnection({ host: c.host, port: c.port, pin: c.pin })
		this.pillar.on('status', (status, message) => {
			const map = {
				ok: InstanceStatus.Ok,
				connecting: InstanceStatus.Connecting,
				bad_pin: InstanceStatus.BadConfig,
				locked: InstanceStatus.ConnectionFailure,
				error: InstanceStatus.ConnectionFailure,
			}
			this.updateStatus(map[status] || InstanceStatus.UnknownError, status === 'ok' ? null : message)
			if (status !== 'ok' && status !== 'connecting') this.log('warn', message)
			this.checkFeedbacks('connected')
		})
		this.pillar.on('state', (s) => this._onState(s))
		if (!/^\d{4}$/.test(String(c.pin || '').trim())) {
			this.updateStatus(InstanceStatus.BadConfig, 'Enter the 4-digit PIN shown in Pillar ▸ Remote')
			return
		}
		this.pillar.start()
	}

	/** (Re)define actions, feedbacks and variables when Pillar's lists change */
	_define(state) {
		const key = logic.choicesKey(state)
		if (key !== this._choicesKey) {
			this._choicesKey = key
			this.setActionDefinitions(actionDefinitions(this))
			this.setFeedbackDefinitions(feedbackDefinitions(this))
		}
		const counts = JSON.stringify(logic.counts(state))
		if (counts !== this._counts) {
			this._counts = counts
			this._values = null
			this.setVariableDefinitions(logic.variableDefinitions(state))
		}
	}

	_onState(state) {
		this._define(state)
		const values = logic.variableValues(state)
		const changed = logic.changedValues(this._values, values)
		this._values = values
		if (Object.keys(changed).length) this.setVariableValues(changed)
		this.checkFeedbacks()
	}

	/** Send a command to Pillar; Pillar's answer, when it says no, goes to the log */
	async send(cmd) {
		if (!this.pillar || this.pillar.status !== 'ok') {
			this.log('warn', `Not connected to Pillar, so "${cmd.cmd}" wasn't sent`)
			return
		}
		const r = await this.pillar.command(cmd)
		if (!r.ok) this.log('warn', `Pillar: ${r.error || 'that didn’t work'}`)
	}
}

module.exports = { PillarInstance }
