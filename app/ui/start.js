// Starts the interface once every page file is loaded.
'use strict';

(async () => {
  state.settings = await invoke('get_settings');
  await refreshClocks();
  state.wx = (await invoke('weather', { day: state.today }))?.today;
  await refreshToday();
  state.day = state.today;
  if (wide && pages[state.settings.page]) state.page = state.settings.page;
  await render();
  tauri.event.listen('goto', e => open(e.payload));
  // a change this window just saved itself (a note) needs no new drawing
  tauri.event.listen('data', () => { if (Date.now() < (state.quietUntil || 0)) return; if (!document.activeElement?.closest('input,textarea,[contenteditable]')) refresh(); });
  tauri.event.listen('shown', () => render());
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
