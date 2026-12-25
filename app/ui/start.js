// Starts the interface once every page file is loaded.
'use strict';

// The hover card only draws today's summary when Rust asks, then asks to be shown.
async function startHover() {
  const draw = async () => {
    state.settings = await invoke('get_settings');
    await refreshToday();
    await refreshClocks();
    const wv = await invoke('weather', { day: state.today });
    state.wx = wv?.today; state.aqi = wv?.aqi;
    applyTheme(state.todayMonth);
    const app = document.getElementById('app');
    document.body.classList.add('pre');
    app.innerHTML = await hoverCard();
    // a hidden window gets no animation frames, so measure now (the card has a fixed width),
    // then once more when it shows, in case the fonts changed the height
    const height = () => app.firstElementChild.offsetHeight + 1;
    await invoke('show_hover', { height: height() });
    requestAnimationFrame(() => invoke('show_hover', { height: height() }));
    settle();
  };
  own('hover-show', draw);
}

// A notification card: today's day in a tile, what it is, the title and the detail.
// It stays 8 seconds (longer while the pointer is on it); a click opens the calendar,
// «۱۰ دقیقهٔ بعد» brings a reminder back.
async function startNotice() {
  const app = document.getElementById('app');
  let timer = 0, current = null, shown = 0;
  const done = action => {
    clearTimeout(timer);
    // the card's box is the system's glass, which a page can't fade: the window goes as a whole, with its
    // words still in it, and the words are cleared once it is hidden (ready for the next card). When the
    // next card is already waiting it is drawn during notice_done, so it must not be cleared with them.
    const was = shown;
    invoke('notice_done', { action }).finally(() => setTimeout(() => { if (shown === was) app.classList.remove('in'); }, 50));
  };
  const wait = () => { clearTimeout(timer); timer = setTimeout(() => done('close'), 8000); };
  const show = async n => {
    current = n; shown++;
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
  };
  own('notice', e => show(e.payload));
  // a window made for this card: fetch it now that the page listens
  const waiting = await invoke('notice_current');
  if (waiting) show(waiting);
  app.addEventListener('mouseenter', () => clearTimeout(timer));
  app.addEventListener('mouseleave', () => { if (current) wait(); });
  app.addEventListener('click', e => { if (!current) return; current = null; done(e.target.closest('[data-snooze]') ? 'snooze' : 'open'); });
}

// The tray menu: our own small window, so it is in Vazirmatn like the rest of RoozPod.
// Arrow keys move through it, Enter chooses, Escape or a click elsewhere closes it.
async function startMenu() {
  const app = document.getElementById('app');
  const pick = id => invoke('menu_pick', { id });
  const showMenu = async () => {
    state.settings = await invoke('get_settings');
    await refreshToday();
    applyTheme(state.todayMonth);
    const m = await invoke('tray_menu');
    app.innerHTML = `<div class="traymenu" role="menu" aria-label="روزپاد" tabindex="-1"><div class="tm-title">${esc(m.title)}</div>${m.items.map(([id, text, ic]) => id
      ? `<button class="tm-item ${id === 'quit' ? 'quit' : ''}" role="menuitem" data-id="${id}">${icon(ic)}<span>${esc(text)}</span></button>` : '<hr class="tm-sep">').join('')}</div>`;
    const height = () => Math.ceil(app.firstElementChild.getBoundingClientRect().height);
    await invoke('menu_ready', { height: height() });
    requestAnimationFrame(() => { invoke('menu_ready', { height: height() }); app.firstElementChild.focus({ preventScroll: true }); });   // the menu, not its first row: nothing lights up until the pointer or an arrow key comes
  };
  own('menu-show', showMenu);
  if (await invoke('menu_wanted')) showMenu();   // this window was made for a right-click
  app.addEventListener('click', e => { const b = e.target.closest('[data-id]'); if (b) pick(b.dataset.id); });
  app.addEventListener('mousemove', e => { const b = e.target.closest('.tm-item'); if (b && document.activeElement !== b) b.focus({ preventScroll: true }); });
  app.addEventListener('mouseleave', () => app.querySelector('.traymenu')?.focus({ preventScroll: true }));
  document.addEventListener('keydown', e => {
    const items = [...app.querySelectorAll('.tm-item')], i = items.indexOf(document.activeElement);
    if (e.key === 'Escape') { e.preventDefault(); pick(''); }
    else if (e.key === 'ArrowDown') { e.preventDefault(); items[(i + 1) % items.length]?.focus(); }
    else if (e.key === 'ArrowUp') { e.preventDefault(); items[i < 0 ? items.length - 1 : (i - 1 + items.length) % items.length]?.focus(); }
    else if (e.key === 'Home') { e.preventDefault(); items[0]?.focus(); }
    else if (e.key === 'End') { e.preventDefault(); items[items.length - 1]?.focus(); }
  });
}

(async () => {
  if (label === 'menu') return startMenu();
  if (label === 'hover') return startHover();
  if (label === 'notice') return startNotice();
  if (desk) return startDesk();
  state.settings = await invoke('get_settings');
  await refreshClocks();
  state.wx = (await invoke('weather', { day: state.today }))?.today;
  await refreshToday();
  state.day = state.today;
  if (wide) state.page = 'month';   // the large window always opens on the calendar
  if (wide) await skyRefresh();
  if (!wide && !state.settings.onboarded) state.page = 'welcome';
  await render();
  // shown before this page was listening (started with the window open): settle now
  if (await tauri.window.getCurrentWindow().isVisible().catch(() => true)) settle();
  document.addEventListener('visibilitychange', () => { if (document.visibilityState === 'visible' && document.body.classList.contains('pre')) setTimeout(settle, 60); });
  own('goto', e => open(e.payload));
  own('open-note', e => { state.openNote = e.payload; open('notes'); });
  // a change this window just saved itself (a note) needs no new drawing
  tauri.event.listen('data', () => { if (Date.now() < (state.quietUntil || 0)) return; if (!document.activeElement?.closest('input,textarea,[contenteditable]')) refresh(); });
  // drawn while hidden (below), so it shows at once; drawn now only if the day has turned since
  own('shown', async () => { if (state.drawnFor !== state.today) await render(); state.drawnFor = 0; settle(); });
  // switching windows: this one shows as the other fades; hiding puts the page back in its hidden pose
  own('revealed', () => settle());
  own('leaving', () => document.body.classList.add('leaving'));
  own('hidden', async () => { state.refit = true; if (wide && state.page !== 'month') { state.page = 'month'; render.shown = null; } document.body.classList.remove('leaving'); document.body.classList.add('pre');
    await render(); state.drawnFor = state.today; });
  const wallOpen = () => state.page === 'settings' && state.pref?.section === 'wallpaper';
  tauri.event.listen('wall', () => { if (wallOpen()) refresh(); });
  tauri.event.listen('wall-samples', () => { if (wallOpen()) refresh(); });
  if (!wide) tauri.event.listen('wall-date', e => drawWallDate(e.payload).catch(err => console.error('wallpaper date', err)));
  tauri.event.listen('sync', () => { if (state.page === 'settings') refresh(); });
  tauri.event.listen('update', () => { if (state.page === 'settings' && state.pref?.section === 'about') refresh(); });
  own('closing', () => flushNote().catch(() => {}));
  // switching windows: draw the page while hidden, then ask to be shown
  own('prepare', async e => {
    state.refit = true;
    try {
      state.wx = (await invoke('weather', { day: state.today }))?.today;   // it may have come before this window was listening
      await refreshClocks();
      if (e.payload) await open(e.payload); else await render();
    }
    finally { requestAnimationFrame(() => invoke('reveal', { label: wide ? 'full' : 'board' }).then(settle)); }
  });
  tauri.event.listen('new-day', async () => { const was = state.day === state.today; await refreshToday(); if (was) state.day = state.today; render(); });
  tauri.event.listen('settings', async () => { state.refit = true; skyRefresh(); state.settings = await invoke('get_settings'); await refreshClocks(); state.wx = (await invoke('weather', { day: state.today }))?.today; render(); });
  setInterval(refreshClocks, 15000);
  tauri.event.listen('weather', async () => { state.refit = true; skyRefresh(); state.wx = (await invoke('weather', { day: state.today }))?.today; if (!document.activeElement?.closest('input,textarea,[contenteditable]')) refresh(); });
})();
