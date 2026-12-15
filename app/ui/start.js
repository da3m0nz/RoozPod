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
  tauri.event.listen('data', () => { if (!document.activeElement?.closest('input,textarea,[contenteditable]')) refresh(); });
  tauri.event.listen('shown', () => render());
  tauri.event.listen('new-day', async () => { const was = state.day === state.today; await refreshToday(); if (was) state.day = state.today; render(); });
  tauri.event.listen('settings', async () => { state.settings = await invoke('get_settings'); await refreshClocks(); render(); });
  setInterval(refreshClocks, 15000);
  tauri.event.listen('weather', async () => { state.wx = (await invoke('weather', { day: state.today }))?.today; if (!document.activeElement?.closest('input,textarea,[contenteditable]')) refresh(); });
})();
