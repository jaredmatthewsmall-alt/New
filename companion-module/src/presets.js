'use strict'

const { defaultGroupColor, hexToNumber } = require('./logic')

const WHITE = 0xffffff
const BLACK = 0x000000
const GREY = 0x262a30
const RED = 0xcc0000
const GREEN = 0x1f7a33

function button(category, name, text, actionId, options = {}, feedbacks = [], extra = {}) {
	return {
		type: 'button',
		category,
		name,
		style: { text, size: extra.size || 'auto', color: WHITE, bgcolor: extra.bgcolor ?? GREY, show_topbar: false },
		feedbacks,
		steps: [{ down: actionId ? [{ actionId, options }] : [], up: [] }],
	}
}

function presetDefinitions(label = 'pillar') {
	const p = {}
	const fb = (feedbackId, options = {}, style) => (style ? { feedbackId, options, style } : { feedbackId, options })
	const red = { bgcolor: RED, color: WHITE }

	// Navigation
	p.next = button('Navigation', 'Next slide', 'NEXT ▶', 'next', {}, [], { size: '18' })
	p.prev = button('Navigation', 'Previous slide', '◀ PREV', 'prev', {}, [], { size: '18' })
	p.first = button('Navigation', 'First slide', '⏮ FIRST', 'first', {}, [], { size: '14' })
	p.last = button('Navigation', 'Last slide', 'LAST ⏭', 'last', {}, [], { size: '14' })
	p.next_item = button('Navigation', 'Next playlist item', 'NEXT ITEM\\n$(pillar:next_item)', 'next_item', { live: true })
	p.prev_item = button('Navigation', 'Previous playlist item', 'PREV ITEM', 'prev_item', { live: true })

	// Clear
	p.clear_all = button('Clear', 'Clear all', 'CLEAR ALL', 'clear_all', {}, [], { bgcolor: 0x5a1a16 })
	p.black = button('Clear', 'Black screen', 'BLACK', 'black', { mode: 'toggle' }, [fb('black', {}, red)])
	p.logo = button('Clear', 'Logo', 'LOGO', 'logo', { mode: 'toggle' }, [fb('logo', {}, red)])
	p.clear_text = button('Clear', 'Clear slide words', 'CLEAR TEXT', 'clear_text', { mode: 'toggle' }, [fb('clear', {}, red)])
	p.clear_media = button('Clear', 'Clear media', 'CLEAR MEDIA', 'clear_media', {}, [fb('media_live', {}, { bgcolor: 0x5a1a16, color: WHITE })])

	// Slides of what's open: words on the button, coloured by group, red when live
	for (let n = 1; n <= 32; n++)
		p[`slide_${n}`] = button('Slides', `Slide ${n}`, `$(pillar:slide_${n}_text)`, 'slide', { n: String(n) }, [fb('slide_color', { n, live: true })], {
			size: '7',
			bgcolor: BLACK,
		})

	// Song groups
	for (const g of ['Verse 1', 'Verse 2', 'Verse 3', 'Verse 4', 'Pre-Chorus', 'Chorus', 'Bridge', 'Tag', 'Intro', 'Ending'])
		p[`group_${g.replace(/\W/g, '_')}`] = button('Song groups', g, g.toUpperCase(), 'group', { name: g, n: 1 }, [fb('group_color', { name: g, live: true })], {
			size: '14',
			bgcolor: hexToNumber(defaultGroupColor(g), GREY),
		})

	// Playlist items
	for (let n = 1; n <= 12; n++)
		p[`item_${n}`] = button('Playlist', `Item ${n}`, `ITEM ${n}`, 'item', { n: String(n), live: true }, [fb('item_current', { n }, { bgcolor: GREEN, color: WHITE })], {
			size: '14',
		})

	// Macros (named and coloured as in Pillar)
	for (let n = 1; n <= 12; n++)
		p[`macro_${n}`] = button('Macros', `Macro ${n}`, `$(pillar:macro_${n}_name)`, 'macro_n', { n }, [fb('macro_color', { n })], { size: '14' })

	// Timers: name and time; green while running
	for (let n = 1; n <= 4; n++)
		p[`timer_${n}`] = button('Timers', `Timer ${n}`, `$(pillar:timer_${n}_name)\\n$(pillar:timer_${n}_time)`, 'timer_n', { n, action: 'toggle' }, [
			fb('timer_running_n', { n }, { bgcolor: GREEN, color: WHITE }),
		], { size: '14' })
	p.stage_message_hide = button('Stage', 'Hide stage message', 'HIDE\\nMESSAGE', 'message_hide', {}, [fb('message_on', {}, { bgcolor: 0xb36b00, color: WHITE })])
	p.stage_message = button('Stage', 'Wrap up message', 'WRAP UP', 'message', { text: 'Please wrap up', flash: true }, [], { size: '14' })
	p.audience = button('Stage', 'Audience screens on/off', 'AUDIENCE\\nSCREENS', 'screens', { group: 'audience', mode: 'toggle' }, [
		fb('screen_on', { group: 'audience' }, { bgcolor: GREEN, color: WHITE }),
	])
	p.stage = button('Stage', 'Stage screens on/off', 'STAGE\\nSCREENS', 'screens', { group: 'stage', mode: 'toggle' }, [
		fb('screen_on', { group: 'stage' }, { bgcolor: GREEN, color: WHITE }),
	])
	p.video = button('Stage', 'Video play/pause', 'PLAY /\\nPAUSE', 'media_control', { action: 'toggle' }, [fb('media_live', {}, { bgcolor: 0x0b3275, color: WHITE })])

	// What's on: no action, just words
	p.info_live = button('Info', 'Live slide', '$(pillar:slide_group)\\n$(pillar:slide_text)', null, {}, [], { size: '7', bgcolor: 0x401010 })
	p.info_next = button('Info', 'Next slide', 'NEXT:\\n$(pillar:next_slide_text)', null, {}, [], { size: '7' })
	p.info_title = button('Info', 'Title', '$(pillar:title)\\n$(pillar:slide_number)/$(pillar:slide_count)', null, {}, [], { size: '14' })
	p.info_stage_timer = button('Info', 'Stage timer', '$(pillar:stage_timer_name)\\n$(pillar:stage_timer)', null, {}, [], { size: '14' })
	p.info_connection = button('Info', 'Connection to Pillar', 'PILLAR', null, {}, [{ feedbackId: 'connected', options: {}, style: { bgcolor: GREEN, color: WHITE }, isInverted: false }], {
		size: '14',
		bgcolor: RED,
	})

	// variables are named after the connection's label ("pillar" unless it was renamed)
	const v = (t) => t.replace(/\$\(pillar:/g, `$(${label}:`)
	for (const x of Object.values(p)) x.style.text = v(x.style.text)
	return p
}

module.exports = { presetDefinitions }
