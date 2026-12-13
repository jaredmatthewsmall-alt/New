// Shared timer maths for the control window and the stage display.
// timer = { mode: 'countdown'|'countup'|'totime', base: seconds, running, startedAt: ms, target: 'HH:MM' }
(function (root) {
  function value(t, now = Date.now()) {
    if (!t) return 0;
    if (t.mode === 'totime') {
      const [h, m] = String(t.target || '00:00').split(':').map(Number);
      const d = new Date(now); d.setHours(h || 0, m || 0, 0, 0);
      const v = Math.round((d.getTime() - now) / 1000);
      return t.overrun === false ? Math.max(0, v) : v;
    }
    const run = t.running && t.startedAt ? (now - t.startedAt) / 1000 : 0;
    const v = Math.round(t.mode === 'countup' ? t.base + run : t.base - run);
    return t.overrun === false && t.mode !== 'countup' ? Math.max(0, v) : v;
  }
  // Countdowns go negative when over time; count-up never is.
  function format(sec) {
    const neg = sec < 0; sec = Math.abs(sec);
    const h = Math.floor(sec / 3600), m = Math.floor((sec % 3600) / 60), s = sec % 60;
    const mm = h ? String(m).padStart(2, '0') : String(m);
    return (neg ? '−' : '') + (h ? h + ':' : '') + mm + ':' + String(s).padStart(2, '0');
  }
  function clock(date, h24, locale) {
    return date.toLocaleTimeString(locale || [], { hour: 'numeric', minute: '2-digit', hour12: !h24 });
  }
  root.StageTimer = { value, format, clock };
})(window);
