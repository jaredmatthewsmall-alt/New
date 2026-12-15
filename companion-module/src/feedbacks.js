'use strict'

const { choices, is, slideColor, hexToNumber, defaultGroupColor } = require('./logic')

const RED = 0xcc0000
const GREEN = 0x1f7a33
const AMBER = 0xb36b00
const WHITE = 0xffffff
const BLACK = 0x000000

function feedbackDefinitions(self) {
	const ch = choices(self.pillar && self.pillar.state)
	const st = () => self.pillar && self.pillar.state
	const first = (list) => (list.length ? list[0].id : '')
	const bool = (name, description, defaultStyle, options, test) => ({
		type: 'boolean',
		name,
		description,
		defaultStyle,
		options,
		callback: (fb) => test(st(), fb.options),
	})
	return {
		black: bool('Black screen is on', '', { bgcolor: RED, color: WHITE }, [], (s) => is.black(s)),
		logo: bool('Logo is on', '', { bgcolor: RED, color: WHITE }, [], (s) => is.logo(s)),
		clear: bool('Slide words are cleared', '', { bgcolor: RED, color: WHITE }, [], (s) => is.clear(s)),
		media_live: bool('A picture or video is live', '', { bgcolor: RED, color: WHITE }, [], (s) => is.mediaLive(s)),
		slide_live: bool(
			'Slide is live',
			'This slide of what is open is on the screens',
			{ bgcolor: RED, color: WHITE },
			[{ type: 'number', id: 'n', label: 'Slide number', min: 1, max: 999, default: 1 }],
			(s, o) => is.slideLive(s, Number(o.n)),
		),
		group_live: bool(
			'Group is live',
			'The live slide is in this group (Chorus, Verse 2, …)',
			{ bgcolor: RED, color: WHITE },
			[{ type: 'dropdown', id: 'name', label: 'Group', choices: ch.groups, default: 'Chorus', allowCustom: true }],
			(s, o) => is.groupLive(s, o.name),
		),
		item_current: bool(
			'Playlist item is open',
			'',
			{ bgcolor: GREEN, color: WHITE },
			[{ type: 'number', id: 'n', label: 'Item number', min: 1, max: 999, default: 1 }],
			(s, o) => is.itemCurrent(s, Number(o.n)),
		),
		timer_running: bool(
			'Timer is running',
			'',
			{ bgcolor: GREEN, color: WHITE },
			[{ type: 'dropdown', id: 'id', label: 'Timer', choices: ch.timers, default: first(ch.timers) }],
			(s, o) => is.timerRunning(s, o.id),
		),
		timer_running_n: bool(
			'Timer is running (by number)',
			'The timer in that place in Pillar’s timer list (1 is the top one)',
			{ bgcolor: GREEN, color: WHITE },
			[{ type: 'number', id: 'n', label: 'Timer number', min: 1, max: 99, default: 1 }],
			(s, o) => {
				const t = ((s && s.timers) || [])[Number(o.n) - 1]
				return !!t && is.timerRunning(s, t.id)
			},
		),
		timer_over: bool(
			'Timer is over time',
			'A countdown has gone past zero',
			{ bgcolor: RED, color: WHITE },
			[{ type: 'dropdown', id: 'id', label: 'Timer', choices: ch.timers, default: first(ch.timers) }],
			(s, o) => is.timerOver(s, o.id),
		),
		timer_on_stage: bool(
			'Timer is on the stage display',
			'',
			{ bgcolor: AMBER, color: WHITE },
			[{ type: 'dropdown', id: 'id', label: 'Timer', choices: ch.timers, default: first(ch.timers) }],
			(s, o) => is.timerOnStage(s, o.id),
		),
		message_on: bool('Stage message is showing', '', { bgcolor: AMBER, color: WHITE }, [], (s) => is.messageOn(s)),
		screen_on: bool(
			'Screens are on',
			'',
			{ bgcolor: GREEN, color: WHITE },
			[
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
			],
			(s, o) => is.screenOn(s, o.group),
		),
		connected: {
			type: 'boolean',
			name: 'Connected to Pillar',
			description: 'Pillar is answering (use it inverted to warn when it is not)',
			defaultStyle: { bgcolor: GREEN, color: WHITE },
			options: [],
			callback: () => !!self.pillar && self.pillar.status === 'ok',
		},
		slide_color: {
			type: 'advanced',
			name: 'Slide group colour',
			description: 'Colours the button like the slide’s group in Pillar (Verse blue, Chorus red, …); live slides turn red',
			options: [
				{ type: 'number', id: 'n', label: 'Slide number', min: 1, max: 999, default: 1 },
				{ type: 'checkbox', id: 'live', label: 'Red when live', default: true },
			],
			callback: (fb) => {
				const s = st()
				const n = Number(fb.options.n)
				const slides = (s && s.slides) || []
				if (!slides[n - 1]) return { bgcolor: BLACK, color: 0x555555 }
				if (fb.options.live && is.slideLive(s, n)) return { bgcolor: RED, color: WHITE }
				const c = hexToNumber(slideColor(s, n - 1), 0x333333)
				return { bgcolor: slides[n - 1].disabled ? 0x222222 : c, color: slides[n - 1].disabled ? 0x777777 : WHITE }
			},
		},
		group_color: {
			type: 'advanced',
			name: 'Group colour',
			description: 'Colours the button like this group in Pillar; red while it is live',
			options: [
				{ type: 'dropdown', id: 'name', label: 'Group', choices: ch.groups, default: 'Chorus', allowCustom: true },
				{ type: 'checkbox', id: 'live', label: 'Red when live', default: true },
			],
			callback: (fb) => {
				const s = st()
				const name = String(fb.options.name || '')
				if (fb.options.live && is.groupLive(s, name)) return { bgcolor: RED, color: WHITE }
				const slides = (s && s.slides) || []
				const k = slides.findIndex((x) => (x.label || '').toLowerCase() === name.toLowerCase())
				const hex = k >= 0 ? slideColor(s, k) : defaultGroupColor(name)
				return hex ? { bgcolor: hexToNumber(hex), color: WHITE } : {}
			},
		},
		macro_color: {
			type: 'advanced',
			name: 'Macro colour',
			description: 'Colours the button like the macro in Pillar’s Macros panel',
			options: [{ type: 'number', id: 'n', label: 'Macro number', min: 1, max: 200, default: 1 }],
			callback: (fb) => {
				const m = ((st() && st().macros) || [])[Number(fb.options.n) - 1]
				return m ? { bgcolor: hexToNumber(m.color, 0x0b3275), color: WHITE } : { bgcolor: BLACK, color: 0x555555 }
			},
		},
	}
}

module.exports = { feedbackDefinitions }
