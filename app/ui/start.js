// Starts the interface once every page file is loaded.
'use strict';

// The hover card only draws today's summary when Rust asks, then asks to be shown.
async function startHover() {
  const draw = async () => {
    state.settings = await invoke('get_settings');
    await refreshToday();
    await refreshClocks();
    state.wx = (await invoke('weather', { day: state.today }))?.today;
    applyTheme(state.todayMonth);
    const app = document.getElementById('app');
    app.innerHTML = await hoverCard();
    // a hidden window gets no animation frames, so measure now (the card has a fixed width),
    // then once more when it shows, in case the fonts changed the height
    const height = () => Math.ceil(app.firstElementChild.getBoundingClientRect().height);
    await invoke('show_hover', { height: height() });
    requestAnimationFrame(() => invoke('show_hover', { height: height() }));
  };
  tauri.event.listen('hover-show', draw);
}

// A notification card: today's day in a tile, what it is, the title and the detail.
// It stays 8 seconds (longer while the pointer is on it); a click opens the calendar,
// «۱۰ دقیقهٔ بعد» brings a reminder back.
async function startNotice() {
  const app = document.getElementById('app');
  let timer = 0, current = null;
  const done = action => {
    clearTimeout(timer);
    app.classList.remove('in');
    setTimeout(() => invoke('notice_done', { action }), action === 'close' ? 300 : 0);
  };
  const wait = () => { clearTimeout(timer); timer = setTimeout(() => done('close'), 8000); };
  tauri.event.listen('notice', async e => {
    const n = current = e.payload;
    state.settings = await invoke('get_settings');
    await refreshToday();
    applyTheme(state.todayMonth);
    const day = (await invoke('ymd', { day: state.today, cal: 0 })).d;
    app.innerHTML = `<div class="notice-card" role="alert">
      <div class="tile heading">${fa(String(day).padStart(2, '0'))}</div>
      <div class="body"><div class="kind"><i></i>${esc(n.kind)}</div><div class="title">${esc(n.title)}</div>
        ${n.detail ? `<div class="detail">${esc(n.detail).replace(/\n/g, '<br>')}</div>` : ''}
        ${n.snooze ? '<button class="btn snooze" data-snooze>۱۰ دقیقهٔ بعد</button>' : ''}</div></div>`;
    const height = () => Math.ceil(app.firstElementChild.getBoundingClientRect().height);
    await invoke('notice_ready', { height: height() });
    requestAnimationFrame(() => { app.classList.add('in'); invoke('notice_ready', { height: height() }); });
    wait();
  });
  app.addEventListener('mouseenter', () => clearTimeout(timer));
  app.addEventListener('mouseleave', () => { if (current) wait(); });
  app.addEventListener('click', e => { if (!current) return; current = null; done(e.target.closest('[data-snooze]') ? 'snooze' : 'open'); });
}

(async () => {
  if (label === 'hover') return startHover();
  if (label === 'notice') return startNotice();
  if (desk) return startDesk();
  state.settings = await invoke('get_settings');
  await refreshClocks();
  state.wx = (await invoke('weather', { day: state.today }))?.today;
  await refreshToday();
  state.day = state.today;
  if (wide && pages[state.settings.page]) state.page = state.settings.page;
  if (!wide && !state.settings.onboarded) state.page = 'welcome';
  await render();
  tauri.event.listen('goto', e => open(e.payload));
  tauri.event.listen('open-note', e => { state.openNote = e.payload; open('notes'); });
  // a change this window just saved itself (a note) needs no new drawing
  tauri.event.listen('data', () => { if (Date.now() < (state.quietUntil || 0)) return; if (!document.activeElement?.closest('input,textarea,[contenteditable]')) refresh(); });
  tauri.event.listen('shown', () => render());
  tauri.event.listen('sync', () => { if (state.page === 'settings') refresh(); });
  tauri.event.listen('update', () => { if (state.page === 'settings' && state.pref?.section === 'about') refresh(); });
  tauri.event.listen('closing', () => flushNote().catch(() => {}));
  // switching windows: draw the page while hidden, then ask to be shown
  tauri.event.listen('prepare', async e => {
    try {
      state.wx = (await invoke('weather', { day: state.today }))?.today;   // it may have come before this window was listening
      await refreshClocks();
      if (e.payload) await open(e.payload); else await render();
    }
    finally { requestAnimationFrame(() => invoke('reveal', { label: wide ? 'full' : 'board' })); }
  });
  tauri.event.listen('new-day', async () => { const was = state.day === state.today; await refreshToday(); if (was) state.day = state.today; render(); });
  tauri.event.listen('settings', async () => { state.settings = await invoke('get_settings'); await refreshClocks(); state.wx = (await invoke('weather', { day: state.today }))?.today; render(); });
  setInterval(refreshClocks, 15000);
  tauri.event.listen('weather', async () => { state.wx = (await invoke('weather', { day: state.today }))?.today; if (!document.activeElement?.closest('input,textarea,[contenteditable]')) refresh(); });
})();
