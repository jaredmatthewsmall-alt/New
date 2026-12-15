// Pure helpers: Pillar's state → Companion variables, choices and feedback answers.
// Nothing here talks to Companion or Pillar, so it can be tested on its own.
'use strict'

const SLIDE_VARS = 32 // slide_1_text … slide_32_text
const MIN_TIMER_VARS = 4
const MIN_MACRO_VARS = 12

const GROUP_COLORS = [
	[/pre-?chorus|프리코러스|プレコーラス/i, '#c0661c'],
	[/chorus|후렴|コーラス|サビ/i, '#b3302a'],
	[/bridge|브릿지|ブリッジ/i, '#7440b0'],
	[/verse|절|バース|^\d+$/i, '#2a5cb4'],
	[/intro|outro|ending|tag|인트로|아웃트로|エンディング/i, '#24806a'],
]

/** Pillar's default colour for a group name ('' when it has none) */
function defaultGroupColor(name) {
	for (const [re, c] of GROUP_COLORS) if (re.test(String(name || ''))) return c
	return ''
}

/** '#rrggbb' → Companion's 0xRRGGBB number (fallback when it isn't a colour) */
function hexToNumber(hex, fallback = 0) {
	const m = /^#?([0-9a-f]{6})$/i.exec(String(hex || '').trim())
	return m ? parseInt(m[1], 16) : fallback
}

/** Seconds → "-1:05", "12:00", "1:02:03" (as Pillar shows timers) */
function formatTime(sec) {
	if (typeof sec !== 'number' || !isFinite(sec)) return ''
	const neg = sec < 0
	let s = Math.abs(Math.trunc(sec))
	const h = Math.floor(s / 3600)
	s -= h * 3600
	const m = Math.floor(s / 60)
	s -= m * 60
	const mm = h ? String(m).padStart(2, '0') : String(m)
	return (neg ? '-' : '') + (h ? h + ':' : '') + mm + ':' + String(s).padStart(2, '0')
}

const arr = (x) => (Array.isArray(x) ? x : [])
const onOff = (b) => (b ? 'on' : 'off')

/** Index of the live slide in state.slides, or -1 */
function liveIndex(state) {
	const i = state && typeof state.liveIdx === 'number' ? state.liveIdx : -1
	return i >= 0 && i < arr(state && state.slides).length ? i : -1
}

/** The group a slide is in (Pillar sends it; older versions only label a group's first slide) */
function groupOf(state, i) {
	const slides = arr(state && state.slides)
	if (i < 0 || i >= slides.length) return ''
	if (typeof slides[i].group === 'string') return slides[i].group
	for (let k = i; k >= 0; k--) if (slides[k].label) return slides[k].label
	return ''
}

/** The group names in what's open, in order, once each */
function groupNames(state) {
	const out = []
	for (const s of arr(state && state.slides)) if (s.label && !out.includes(s.label)) out.push(s.label)
	return out
}

function slideColor(state, i) {
	const s = arr(state && state.slides)[i]
	if (!s) return ''
	return s.color || defaultGroupColor(groupOf(state, i))
}

/** How many timer and macro variables to define (at least a few, so presets have something to show) */
function counts(state) {
	return {
		timers: Math.max(MIN_TIMER_VARS, arr(state && state.timers).length),
		macros: Math.max(MIN_MACRO_VARS, arr(state && state.macros).length),
	}
}

function variableDefinitions(state) {
	const d = [
		['title', 'Title of what is open (song, presentation, passage)'],
		['kind', 'Kind of what is open (song, text, bible, media)'],
		['live_label', 'What is live (its name or reference)'],
		['slide_number', 'Live slide number'],
		['slide_count', 'Number of slides'],
		['slide_text', 'Live slide words'],
		['slide_group', 'Live slide group (Verse 1, Chorus, …)'],
		['slide_tag', 'Live slide label (Repeat, Key change, …)'],
		['slide_notes', 'Live slide notes'],
		['next_slide_text', 'Next slide words'],
		['next_slide_group', 'Next slide group'],
		['playlist', 'Playlist name'],
		['item', 'Playlist item that is open'],
		['item_number', 'Playlist item number'],
		['item_count', 'Number of items in the playlist'],
		['next_item', 'Next playlist item'],
		['media', 'Picture or video that is live'],
		['black', 'Black screen (on/off)'],
		['logo', 'Logo (on/off)'],
		['clear', 'Slide words cleared (on/off)'],
		['audience', 'Audience screens (on/off)'],
		['stage', 'Stage screens (on/off)'],
		['message', 'Stage message text'],
		['message_on', 'Stage message showing (on/off)'],
		['stage_timer', 'Timer shown on the stage display'],
		['stage_timer_name', 'Name of the timer shown on the stage display'],
		['version', 'Pillar version'],
	].map(([variableId, name]) => ({ variableId, name }))
	for (let n = 1; n <= SLIDE_VARS; n++) {
		d.push({ variableId: `slide_${n}_text`, name: `Slide ${n} words` })
		d.push({ variableId: `slide_${n}_group`, name: `Slide ${n} group` })
	}
	const c = counts(state)
	for (let n = 1; n <= c.timers; n++) {
		d.push({ variableId: `timer_${n}_name`, name: `Timer ${n} name` })
		d.push({ variableId: `timer_${n}_time`, name: `Timer ${n} time` })
	}
	for (let n = 1; n <= c.macros; n++) d.push({ variableId: `macro_${n}_name`, name: `Macro ${n} name` })
	return d
}

function variableValues(state) {
	const s = state || {}
	const slides = arr(s.slides)
	const live = s.live || {}
	const cur = s.cur || null
	const li = liveIndex(s)
	const items = arr(s.items)
	const ii = typeof s.itemIdx === 'number' ? s.itemIdx : -1
	const pl = arr(s.playlists).find((p) => p.id === s.plId)
	const timers = arr(s.timers)
	const tv = s.timerValues || {}
	const stageTimer = timers.find((t) => t.id === s.stageTimerId)
	const msg = s.message || {}
	// "next" is the slide after the live one, or the first slide when nothing here is live yet
	let ni = li >= 0 ? li + 1 : cur ? 0 : -1
	while (ni >= 0 && ni < slides.length && slides[ni].disabled) ni++
	const v = {
		title: cur ? cur.title || '' : '',
		kind: cur ? cur.kind || '' : '',
		live_label: live.label || '',
		slide_number: li >= 0 ? String(li + 1) : '',
		slide_count: cur ? String(slides.length) : '',
		slide_text: li >= 0 ? slides[li].text || slides[li].media || '' : '',
		slide_group: li >= 0 ? groupOf(s, li) : '',
		slide_tag: li >= 0 ? slides[li].tag || '' : '',
		slide_notes: li >= 0 ? slides[li].notes || '' : '',
		next_slide_text: ni >= 0 && ni < slides.length ? slides[ni].text || slides[ni].media || '' : '',
		next_slide_group: ni >= 0 && ni < slides.length ? groupOf(s, ni) : '',
		playlist: pl ? pl.name || '' : '',
		item: ii >= 0 && ii < items.length ? items[ii].title || '' : '',
		item_number: ii >= 0 && ii < items.length ? String(ii + 1) : '',
		item_count: String(items.length),
		next_item: ii + 1 < items.length ? items[ii + 1].title || '' : '',
		media: live.media ? live.media.name || '' : '',
		black: onOff(live.black),
		logo: onOff(live.logo),
		clear: onOff(live.hidden),
		audience: onOff(s.screens && s.screens.audience),
		stage: onOff(s.screens && s.screens.stage),
		message: msg.text || '',
		message_on: onOff(msg.on),
		stage_timer: stageTimer ? formatTime(tv[stageTimer.id]) : '',
		stage_timer_name: stageTimer ? stageTimer.name || '' : '',
		version: s.version || '',
	}
	for (let n = 1; n <= SLIDE_VARS; n++) {
		const sl = slides[n - 1]
		v[`slide_${n}_text`] = sl ? sl.text || sl.media || '' : ''
		v[`slide_${n}_group`] = sl ? groupOf(s, n - 1) : ''
	}
	const c = counts(s)
	for (let n = 1; n <= c.timers; n++) {
		const t = timers[n - 1]
		v[`timer_${n}_name`] = t ? t.name || '' : ''
		v[`timer_${n}_time`] = t ? formatTime(tv[t.id]) : ''
	}
	const macros = arr(s.macros)
	for (let n = 1; n <= c.macros; n++) v[`macro_${n}_name`] = macros[n - 1] ? macros[n - 1].name || '' : ''
	return v
}

/** Only the variables whose value changed since last time */
function changedValues(prev, next) {
	const out = {}
	for (const k of Object.keys(next)) if (!prev || prev[k] !== next[k]) out[k] = next[k]
	return out
}

/** Dropdown choices for the actions; and a key that changes only when one of them does */
function choices(state) {
	const s = state || {}
	const ch = {
		macros: arr(s.macros).map((m) => ({ id: m.id, label: m.name || m.id })),
		timers: arr(s.timers).map((t) => ({ id: t.id, label: t.name || t.id })),
		playlists: arr(s.playlists).map((p) => ({ id: p.id, label: p.name || p.id })),
		songs: arr(s.songs).map((x) => ({ id: x.id, label: x.author ? `${x.title} (${x.author})` : x.title || x.id })),
		stageScreens: [{ id: 'all', label: 'All stage screens' }].concat(arr(s.stage).map((x) => ({ id: x.id, label: x.name || x.id }))),
		layouts: Object.entries(s.layouts || {}).map(([id, label]) => ({ id, label: String(label) })),
		groups: ['Verse 1', 'Verse 2', 'Verse 3', 'Verse 4', 'Pre-Chorus', 'Chorus', 'Chorus 2', 'Bridge', 'Tag', 'Intro', 'Outro', 'Ending']
			.concat(groupNames(s))
			.filter((g, i, a) => a.indexOf(g) === i)
			.map((g) => ({ id: g, label: g })),
	}
	return ch
}

function choicesKey(state) {
	const c = choices(state)
	c.groups = [] // the group list follows what's open; custom values are allowed, so it needn't redefine actions
	return JSON.stringify(c)
}

/** Feedback answers */
const is = {
	black: (s) => !!(s && s.live && s.live.black),
	logo: (s) => !!(s && s.live && s.live.logo),
	clear: (s) => !!(s && s.live && s.live.hidden),
	mediaLive: (s) => !!(s && s.live && s.live.media),
	slideLive: (s, n) => liveIndex(s) === n - 1,
	groupLive: (s, name) => {
		const i = liveIndex(s)
		return i >= 0 && groupOf(s, i).toLowerCase() === String(name || '').trim().toLowerCase()
	},
	itemCurrent: (s, n) => !!s && s.itemIdx === n - 1,
	timerRunning: (s, id) => !!arr(s && s.timers).find((t) => t.id === id && t.running),
	timerOver: (s, id) => !!s && arr(s.timers).some((t) => t.id === id) && (s.timerValues || {})[id] < 0,
	timerOnStage: (s, id) => !!s && s.stageTimerId === id,
	messageOn: (s) => !!(s && s.message && s.message.on),
	screenOn: (s, group) => !!(s && s.screens && s.screens[group === 'stage' ? 'stage' : 'audience']),
}

module.exports = {
	SLIDE_VARS,
	defaultGroupColor,
	hexToNumber,
	formatTime,
	liveIndex,
	groupOf,
	groupNames,
	slideColor,
	counts,
	variableDefinitions,
	variableValues,
	changedValues,
	choices,
	choicesKey,
	is,
}
