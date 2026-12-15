'use strict'

const test = require('node:test')
const assert = require('node:assert')
const L = require('../src/logic')
const { presetDefinitions } = require('../src/presets')
const { actionDefinitions } = require('../src/actions')
const { feedbackDefinitions } = require('../src/feedbacks')

const state = {
	ready: true,
	live: { key: 'song:1', label: 'Amazing Grace', black: false, hidden: false, logo: true, media: null },
	cur: { key: 'song:1', kind: 'song', title: 'Amazing Grace', sub: 'John Newton' },
	slides: [
		{ label: 'Verse 1', text: 'Amazing grace\nhow sweet', group: 'Verse 1', color: '#2a5cb4', tag: '' },
		{ label: '', text: 'I once was lost', group: 'Verse 1', color: '#2a5cb4', tag: 'Repeat' },
		{ label: 'Chorus', text: 'My chains are gone', group: 'Chorus', color: '#ff00ff', tag: '', disabled: true },
		{ label: 'Bridge', text: 'The earth shall soon', group: 'Bridge', color: null, tag: '' },
	],
	liveIdx: 1,
	playlists: [{ id: 'p1', name: 'Sunday', count: 2 }],
	plId: 'p1',
	items: [
		{ id: 'i1', title: 'Welcome', type: 'text' },
		{ id: 'i2', title: 'Amazing Grace', type: 'song' },
	],
	itemIdx: 1,
	songs: [{ id: 's1', title: 'Amazing Grace', author: 'John Newton' }],
	timers: [
		{ id: 't1', name: 'Sermon', running: true },
		{ id: 't2', name: 'Countdown', running: false },
	],
	timerValues: { t1: 3725, t2: -65 },
	stageTimerId: 't2',
	message: { text: 'Wrap up', on: true },
	macros: [{ id: 'm1', name: 'Walk-in', color: '#7a4a00' }],
	stage: [{ id: 'st1', name: 'Confidence' }],
	layouts: { lyrics: 'Lyrics (large)' },
	screens: { audience: true, stage: false },
	version: '1.3.0',
}

test('variables', () => {
	const v = L.variableValues(state)
	assert.strictEqual(v.title, 'Amazing Grace')
	assert.strictEqual(v.slide_number, '2')
	assert.strictEqual(v.slide_count, '4')
	assert.strictEqual(v.slide_text, 'I once was lost')
	assert.strictEqual(v.slide_group, 'Verse 1')
	assert.strictEqual(v.slide_tag, 'Repeat')
	assert.strictEqual(v.next_slide_text, 'The earth shall soon', 'skips the disabled slide')
	assert.strictEqual(v.next_slide_group, 'Bridge')
	assert.strictEqual(v.item, 'Amazing Grace')
	assert.strictEqual(v.item_number, '2')
	assert.strictEqual(v.next_item, '')
	assert.strictEqual(v.logo, 'on')
	assert.strictEqual(v.black, 'off')
	assert.strictEqual(v.timer_1_time, '1:02:05')
	assert.strictEqual(v.timer_2_time, '-1:05')
	assert.strictEqual(v.stage_timer, '-1:05')
	assert.strictEqual(v.stage_timer_name, 'Countdown')
	assert.strictEqual(v.slide_3_group, 'Chorus')
	assert.strictEqual(v.slide_5_text, '')
	assert.strictEqual(v.macro_1_name, 'Walk-in')
	assert.strictEqual(v.macro_12_name, '')
	const ids = new Set(L.variableDefinitions(state).map((d) => d.variableId))
	for (const k of Object.keys(v)) assert.ok(ids.has(k), `${k} is defined`)
	for (const id of ids) assert.match(id, /^[a-zA-Z0-9_-]+$/)
	assert.deepStrictEqual(L.changedValues(v, { ...v, slide_number: '3' }), { slide_number: '3' })
})

test('variables with nothing open, or no state at all', () => {
	const v = L.variableValues({ ready: true, cur: null, slides: [], liveIdx: -1, live: {} })
	assert.strictEqual(v.slide_text, '')
	assert.strictEqual(v.slide_count, '')
	assert.doesNotThrow(() => L.variableValues(null))
	assert.doesNotThrow(() => L.variableDefinitions(null))
})

test('feedback answers', () => {
	assert.ok(L.is.slideLive(state, 2))
	assert.ok(!L.is.slideLive(state, 1))
	assert.ok(L.is.groupLive(state, 'verse 1'))
	assert.ok(!L.is.groupLive(state, 'Chorus'))
	assert.ok(L.is.itemCurrent(state, 2))
	assert.ok(L.is.timerRunning(state, 't1'))
	assert.ok(L.is.timerOver(state, 't2'))
	assert.ok(L.is.timerOnStage(state, 't2'))
	assert.ok(L.is.logo(state) && !L.is.black(state))
	assert.ok(L.is.screenOn(state, 'audience') && !L.is.screenOn(state, 'stage'))
	assert.strictEqual(L.slideColor(state, 2), '#ff00ff', "Pillar's chosen colour wins")
	assert.strictEqual(L.slideColor(state, 3), '#7440b0', 'default bridge colour')
	assert.strictEqual(L.hexToNumber('#2a5cb4'), 0x2a5cb4)
	assert.strictEqual(L.defaultGroupColor('Pre-Chorus'), '#c0661c')
})

test('definitions are well formed', () => {
	const self = { pillar: { state, status: 'ok' }, send: () => {}, log: () => {} }
	const acts = actionDefinitions(self)
	const fbs = feedbackDefinitions(self)
	for (const [id, a] of Object.entries(acts)) {
		assert.ok(a.name && Array.isArray(a.options) && typeof a.callback === 'function', id)
		for (const o of a.options) if (o.type === 'dropdown') assert.ok(Array.isArray(o.choices), `${id}.${o.id}`)
	}
	for (const [id, f] of Object.entries(fbs)) assert.ok(['boolean', 'advanced'].includes(f.type) && typeof f.callback === 'function', id)
	const presets = presetDefinitions('pillar')
	for (const [id, p] of Object.entries(presets)) {
		assert.strictEqual(p.type, 'button', id)
		for (const st of p.steps) for (const a of st.down) assert.ok(acts[a.actionId], `${id} uses action ${a.actionId}`)
		for (const f of p.feedbacks) assert.ok(fbs[f.feedbackId], `${id} uses feedback ${f.feedbackId}`)
		for (const m of p.style.text.matchAll(/\$\(pillar:([^)]+)\)/g))
			assert.ok(L.variableDefinitions(null).some((d) => d.variableId === m[1]), `${id} shows variable ${m[1]}`)
	}
	assert.match(presetDefinitions('pillar2').slide_1.style.text, /^\$\(pillar2:slide_1_text\)$/)
	// the advanced feedbacks answer with colours
	assert.deepStrictEqual(fbs.slide_color.callback({ options: { n: 2, live: true } }), { bgcolor: 0xcc0000, color: 0xffffff })
	assert.strictEqual(fbs.slide_color.callback({ options: { n: 1, live: true } }).bgcolor, 0x2a5cb4)
	assert.strictEqual(fbs.macro_color.callback({ options: { n: 1 } }).bgcolor, 0x7a4a00)
	assert.strictEqual(fbs.group_color.callback({ options: { name: 'Bridge', live: true } }).bgcolor, 0x7440b0)
})

test('actions send the right commands', async () => {
	const sent = []
	const self = { pillar: { state, status: 'ok' }, send: (c) => sent.push(c), log: () => {} }
	const acts = actionDefinitions(self)
	const ctx = { parseVariablesInString: async (s) => s.replace('$(internal:x)', '3') }
	await acts.slide.callback({ options: { n: '$(internal:x)' } }, ctx)
	await acts.black.callback({ options: { mode: 'on' } }, ctx)
	await acts.logo.callback({ options: { mode: 'toggle' } }, ctx)
	await acts.group.callback({ options: { name: 'Chorus', n: 2 } }, ctx)
	await acts.macro_n.callback({ options: { n: 1 } }, ctx)
	await acts.timer_n.callback({ options: { n: 2, action: 'start' } }, ctx)
	await acts.screens.callback({ options: { group: 'stage', mode: 'toggle' } }, ctx)
	await acts.item.callback({ options: { n: '2', live: true } }, ctx)
	await acts.bible.callback({ options: { ref: 'John 3:16' } }, ctx)
	assert.deepStrictEqual(sent, [
		{ cmd: 'slide', i: 2 },
		{ cmd: 'black', on: true },
		{ cmd: 'logo' },
		{ cmd: 'group', name: 'Chorus', n: 2 },
		{ cmd: 'macro', id: 'm1' },
		{ cmd: 'timer', id: 't2', action: 'start' },
		{ cmd: 'screen', group: 'stage', on: true },
		{ cmd: 'item', i: 1, live: true },
		{ cmd: 'bibleRef', q: 'John 3:16' },
	])
})
