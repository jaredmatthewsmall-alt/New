'use strict'

const { choices } = require('./logic')

const onOffToggle = [
	{ id: 'toggle', label: 'Toggle' },
	{ id: 'on', label: 'On' },
	{ id: 'off', label: 'Off' },
]

/** The action definitions; `send` sends one command to Pillar and reports a failure */
function actionDefinitions(self) {
	const ch = choices(self.pillar && self.pillar.state)
	const first = (list) => (list.length ? list[0].id : '')
	const send = (cmd) => self.send(cmd)
	const setOrToggle = (cmd, mode) => send(mode === 'toggle' ? { cmd } : { cmd, on: mode === 'on' })
	const text = async (ctx, s) => String(await ctx.parseVariablesInString(String(s ?? '')))
	const number = async (ctx, s) => parseInt(await text(ctx, s), 10)

	return {
		next: { name: 'Next slide', options: [], callback: () => send({ cmd: 'next' }) },
		prev: { name: 'Previous slide', options: [], callback: () => send({ cmd: 'prev' }) },
		first: { name: 'First slide', options: [], callback: () => send({ cmd: 'first' }) },
		last: { name: 'Last slide', options: [], callback: () => send({ cmd: 'last' }) },
		slide: {
			name: 'Go to slide',
			description: 'Shows a slide of what is open (1 is the first slide)',
			options: [{ type: 'textinput', id: 'n', label: 'Slide number', default: '1', useVariables: true }],
			callback: async (a, ctx) => {
				const n = await number(ctx, a.options.n)
				if (!(n >= 1)) return self.log('warn', `Go to slide: "${a.options.n}" isn't a slide number`)
				return send({ cmd: 'slide', i: n - 1 })
			},
		},
		group: {
			name: 'Go to group (Chorus, Verse 2, …)',
			description: 'Shows the first slide of a group in what is open',
			options: [
				{ type: 'dropdown', id: 'name', label: 'Group', choices: ch.groups, default: 'Chorus', allowCustom: true },
				{ type: 'number', id: 'n', label: 'Which time it comes (1 = first)', min: 1, max: 20, default: 1 },
			],
			callback: async (a, ctx) => send({ cmd: 'group', name: await text(ctx, a.options.name), n: Number(a.options.n) || 1 }),
		},
		clear_all: { name: 'Clear all', options: [], callback: () => send({ cmd: 'clearAll' }) },
		clear_media: { name: 'Clear media', options: [], callback: () => send({ cmd: 'clearMedia' }) },
		clear_text: {
			name: 'Clear slide words',
			options: [{ type: 'dropdown', id: 'mode', label: 'Words', choices: onOffToggle.map((c) => ({ ...c, label: c.id === 'on' ? 'Cleared' : c.id === 'off' ? 'Shown' : c.label })), default: 'toggle' }],
			callback: (a) => setOrToggle('hide', a.options.mode),
		},
		black: {
			name: 'Black screen',
			options: [{ type: 'dropdown', id: 'mode', label: 'Black', choices: onOffToggle, default: 'toggle' }],
			callback: (a) => setOrToggle('black', a.options.mode),
		},
		logo: {
			name: 'Logo',
			options: [{ type: 'dropdown', id: 'mode', label: 'Logo', choices: onOffToggle, default: 'toggle' }],
			callback: (a) => setOrToggle('logo', a.options.mode),
		},
		item: {
			name: 'Open playlist item',
			options: [
				{ type: 'textinput', id: 'n', label: 'Item number (1 is the first)', default: '1', useVariables: true },
				{ type: 'checkbox', id: 'live', label: 'Show its first slide', default: true },
			],
			callback: async (a, ctx) => {
				const n = await number(ctx, a.options.n)
				if (!(n >= 1)) return self.log('warn', `Open playlist item: "${a.options.n}" isn't an item number`)
				return send({ cmd: 'item', i: n - 1, live: !!a.options.live })
			},
		},
		next_item: {
			name: 'Next playlist item',
			options: [{ type: 'checkbox', id: 'live', label: 'Show its first slide', default: true }],
			callback: (a) => send({ cmd: 'nextItem', live: !!a.options.live }),
		},
		prev_item: {
			name: 'Previous playlist item',
			options: [{ type: 'checkbox', id: 'live', label: 'Show its first slide', default: true }],
			callback: (a) => send({ cmd: 'prevItem', live: !!a.options.live }),
		},
		playlist: {
			name: 'Choose playlist',
			options: [{ type: 'dropdown', id: 'id', label: 'Playlist', choices: ch.playlists, default: first(ch.playlists) }],
			callback: (a) => send({ cmd: 'playlist', id: a.options.id }),
		},
		song: {
			name: 'Open song',
			options: [
				{ type: 'dropdown', id: 'id', label: 'Song', choices: ch.songs, default: first(ch.songs) },
				{ type: 'checkbox', id: 'live', label: 'Show its first slide', default: false },
			],
			callback: (a) => send({ cmd: 'song', id: a.options.id, live: !!a.options.live }),
		},
		macro: {
			name: 'Run macro',
			options: [{ type: 'dropdown', id: 'id', label: 'Macro', choices: ch.macros, default: first(ch.macros) }],
			callback: (a) => send({ cmd: 'macro', id: a.options.id }),
		},
		macro_n: {
			name: 'Run macro by number',
			description: 'The macro in that place in Pillar’s Macros panel (1 is the top one)',
			options: [{ type: 'number', id: 'n', label: 'Macro number', min: 1, max: 200, default: 1 }],
			callback: (a) => {
				const m = ((self.pillar.state && self.pillar.state.macros) || [])[Number(a.options.n) - 1]
				if (!m) return self.log('warn', `Pillar has no macro ${a.options.n}`)
				return send({ cmd: 'macro', id: m.id })
			},
		},
		timer: {
			name: 'Timer',
			options: [
				{ type: 'dropdown', id: 'id', label: 'Timer', choices: ch.timers, default: first(ch.timers) },
				{
					type: 'dropdown',
					id: 'action',
					label: 'Do',
					choices: [
						{ id: 'toggle', label: 'Start or stop' },
						{ id: 'start', label: 'Start' },
						{ id: 'stop', label: 'Stop' },
						{ id: 'reset', label: 'Reset' },
						{ id: 'restart', label: 'Reset and start' },
						{ id: 'stage', label: 'Show on stage display (or hide)' },
					],
					default: 'toggle',
				},
			],
			callback: (a) => send({ cmd: 'timer', id: a.options.id, action: a.options.action }),
		},
		timer_n: {
			name: 'Timer by number',
			description: 'The timer in that place in Pillar’s timer list (1 is the top one)',
			options: [
				{ type: 'number', id: 'n', label: 'Timer number', min: 1, max: 99, default: 1 },
				{
					type: 'dropdown',
					id: 'action',
					label: 'Do',
					choices: [
						{ id: 'toggle', label: 'Start or stop' },
						{ id: 'start', label: 'Start' },
						{ id: 'stop', label: 'Stop' },
						{ id: 'reset', label: 'Reset' },
						{ id: 'restart', label: 'Reset and start' },
						{ id: 'stage', label: 'Show on stage display (or hide)' },
					],
					default: 'toggle',
				},
			],
			callback: (a) => {
				const t = ((self.pillar.state && self.pillar.state.timers) || [])[Number(a.options.n) - 1]
				if (!t) return self.log('warn', `Pillar has no timer ${a.options.n}`)
				return send({ cmd: 'timer', id: t.id, action: a.options.action })
			},
		},
		message: {
			name: 'Show stage message',
			options: [
				{ type: 'textinput', id: 'text', label: 'Message', default: 'Please wrap up', useVariables: true },
				{ type: 'checkbox', id: 'flash', label: 'Flash', default: false },
			],
			callback: async (a, ctx) => send({ cmd: 'message', text: await text(ctx, a.options.text), flash: !!a.options.flash }),
		},
		message_hide: { name: 'Hide stage message', options: [], callback: () => send({ cmd: 'messageHide' }) },
		stage_layout: {
			name: 'Stage display layout',
			options: [
				{ type: 'dropdown', id: 'screen', label: 'Stage screen', choices: ch.stageScreens, default: 'all' },
				{ type: 'dropdown', id: 'layout', label: 'Layout', choices: ch.layouts, default: first(ch.layouts) },
			],
			callback: (a) => send({ cmd: 'stageLayout', screen: a.options.screen, layout: a.options.layout }),
		},
		screens: {
			name: 'Screens on or off',
			options: [
				{
					type: 'dropdown',
					id: 'group',
					label: 'Screens',
					choices: [
						{ id: 'audience', label: 'Audience screens' },
						{ id: 'stage', label: 'Stage screens' },
					],
					default: 'audience',
				},
				{ type: 'dropdown', id: 'mode', label: 'Turn', choices: onOffToggle, default: 'toggle' },
			],
			callback: (a) => {
				const g = a.options.group === 'stage' ? 'stage' : 'audience'
				const now = !!(self.pillar.state && self.pillar.state.screens && self.pillar.state.screens[g])
				return send({ cmd: 'screen', group: g, on: a.options.mode === 'toggle' ? !now : a.options.mode === 'on' })
			},
		},
		media_control: {
			name: 'Video: play/pause or restart',
			options: [
				{
					type: 'dropdown',
					id: 'action',
					label: 'Do',
					choices: [
						{ id: 'toggle', label: 'Play or pause' },
						{ id: 'restart', label: 'Play from the start' },
					],
					default: 'toggle',
				},
			],
			callback: (a) => send({ cmd: 'mediaCtl', action: a.options.action }),
		},
		bible: {
			name: 'Show Bible passage',
			description: 'Shows a passage from the Bible that is open in Pillar, for example John 3:16 or Psalm 23',
			options: [{ type: 'textinput', id: 'ref', label: 'Reference', default: 'John 3:16', useVariables: true }],
			callback: async (a, ctx) => send({ cmd: 'bibleRef', q: await text(ctx, a.options.ref) }),
		},
	}
}

module.exports = { actionDefinitions }
