const r = SlideRenderer.create(document.getElementById('out'), { audio: true });
api.on('settings', s => r.setSettings(s));
api.on('live', p => r.show(p));
api.on('media', m => r.setMedia(m));
api.on('media-ctl', c => r.mediaCtl(c));
document.addEventListener('keydown', e => {
  if (['ArrowRight', 'ArrowDown', 'PageDown', ' '].includes(e.key)) api.nav('next');
  if (['ArrowLeft', 'ArrowUp', 'PageUp'].includes(e.key)) api.nav('prev');
  if (e.key.toLowerCase() === 'b') api.nav('black');
  if (e.key.toLowerCase() === 'c') api.nav('clear');
});
api.ready();
