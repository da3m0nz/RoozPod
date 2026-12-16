// RoozPod 2's interface. The Rust side (app/src-tauri) builds each view from the
// calendar engine; this file only draws them and handles input.
'use strict';

const tauri = window.__TAURI__;
const invoke = (cmd, args) => tauri.core.invoke(cmd, args);
const label = new URLSearchParams(location.search).get('window') || 'board';
const wide = label === 'full';
/** A sticky note or a widget on the desktop. */
const desk = /^(sticky|widget)-/.test(label);
document.body.className = wide ? 'full' : label === 'hover' ? 'board hover' : label === 'notice' ? 'notice' : desk ? 'desk' : 'board';

const state = {
  today: 0,
  day: 0,          // the selected day (Julian Day Number)
  week: false,     // week view
  page: 'month',
  settings: null,
};

// ---------- helpers ----------
const fa = n => String(n).replace(/\d/g, d => '۰۱۲۳۴۵۶۷۸۹'[d]);
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
const icon = (name, filled) => `<span class="icon" style="--src:url(assets/icons/${name}_20_${filled ? 'filled' : 'regular'}.svg)"></span>`;
const WEEKDAYS = ['شنبه', 'یکشنبه', 'دوشنبه', 'سه‌شنبه', 'چهارشنبه', 'پنجشنبه', 'جمعه'];
const SHORT = ['ش', 'ی', 'د', 'س', 'چ', 'پ', 'ج'];

// ---------- colours: eight solid themes, each light and dark ----------
// No blur and no see-through panels: one paper colour, solid surfaces and thin edges.
// Every theme gives the same few colours; the rest are mixed from them in style.css.
//   paper: the window, surface: cards and controls, sunk: the sidebar,
//   edge: hairlines, ink/muted/faint: text, accent and on (text on the accent), red: holidays.
const THEMES = [
  { name: 'فصل', note: 'رنگ تأکید با فصل عوض می‌شود.',
    light: { paper: '#F2F1EC', surface: '#FFFFFF', sunk: '#E9E7E0', edge: '#D9D6CC', ink: '#1F1E1C', muted: '#6E6D66', faint: '#A8A59C', red: '#B04028' },
    dark: { paper: '#14140F', surface: '#1F1E1C', sunk: '#191915', edge: '#34322D', ink: '#EDE9E1', muted: '#A39D94', faint: '#6F6A63', red: '#EF8070' } },
  { name: 'ساده', note: 'سفید و سیاه خالص با یک قرمز تیره.',
    light: { paper: '#FFFFFF', surface: '#FFFFFF', sunk: '#F5F5F5', edge: '#E3E3E3', ink: '#111111', muted: '#666666', faint: '#A6A6A6', accent: '#A4161A', on: '#FFFFFF', red: '#A4161A' },
    dark: { paper: '#0B0B0B', surface: '#161616', sunk: '#111111', edge: '#2A2A2A', ink: '#F2F2F2', muted: '#9A9A9A', faint: '#616161', accent: '#F0625C', on: '#0B0B0B', red: '#F0625C' } },
  { name: 'فیروزه', note: 'لاجوردی و فیروزه‌ای کاشی ایرانی.',
    light: { paper: '#F5F2E9', surface: '#FFFDF7', sunk: '#ECE7DA', edge: '#DCD5C2', ink: '#1B2433', muted: '#5E6675', faint: '#A1A6AE', accent: '#1F4E8C', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#0D1726', surface: '#142236', sunk: '#101C2E', edge: '#24364F', ink: '#E8EEF5', muted: '#93A3B8', faint: '#5D6E86', accent: '#4FC7C0', on: '#0D1726', red: '#F08A78' } },
  { name: 'شب', note: 'سرمه‌ای عمیق با طلایی.',
    light: { paper: '#EEF1F6', surface: '#FFFFFF', sunk: '#E4E8EF', edge: '#D5DAE3', ink: '#18202E', muted: '#5C6577', faint: '#9CA4B3', accent: '#886000', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#0E1422', surface: '#161E30', sunk: '#121929', edge: '#273248', ink: '#EDF0F7', muted: '#97A1B6', faint: '#5D6880', accent: '#E0A23B', on: '#0E1422', red: '#F08A78' } },
  { name: 'باغ', note: 'سبز آرام روی کاغذ مریم‌گلی.',
    light: { paper: '#EEF2EA', surface: '#FBFCF8', sunk: '#E4EADF', edge: '#D3DBCB', ink: '#1C261E', muted: '#5C6A5E', faint: '#9DA89E', accent: '#3D7A4E', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#121814', surface: '#1A221C', sunk: '#161D18', edge: '#2C382F', ink: '#E6EEE7', muted: '#98A79B', faint: '#5F6D62', accent: '#7CC48F', on: '#121814', red: '#EF8070' } },
  { name: 'YoRHa', note: 'خاکی و قهوه‌ای، با گوشه‌های تیز.', sharp: true,
    light: { paper: '#DAD4BB', surface: '#E4DFCA', sunk: '#D1CAAE', edge: '#BDB59A', ink: '#3E3B33', muted: '#6B6656', faint: '#9C957E', accent: '#4E4B42', on: '#E4DFCA', red: '#9C3A26' },
    dark: { paper: '#25241F', surface: '#302E28', sunk: '#2A2924', edge: '#47443A', ink: '#D9D3BA', muted: '#A39C83', faint: '#6E6956', accent: '#CFC7A6', on: '#25241F', red: '#E08A6E' } },
  { name: 'غروب', note: 'هلویی، سرخابی و بنفش.',
    light: { paper: '#FBF1EC', surface: '#FFFAF7', sunk: '#F4E5DE', edge: '#EED8CF', ink: '#2A1723', muted: '#76606B', faint: '#B09DA6', accent: '#B83270', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#170F22', surface: '#21162F', sunk: '#1C1328', edge: '#382848', ink: '#F4E9F2', muted: '#B09BB5', faint: '#6F5D78', accent: '#FF6FA8', on: '#170F22', red: '#FF8A78' } },
  { name: 'کنتراست بالا', note: 'بیشترین خوانایی.', strong: true,
    light: { paper: '#FFFFFF', surface: '#FFFFFF', sunk: '#FFFFFF', edge: '#000000', ink: '#000000', muted: '#1A1A1A', faint: '#4D4D4D', accent: '#0037B3', on: '#FFFFFF', red: '#B00000' },
    dark: { paper: '#000000', surface: '#000000', sunk: '#000000', edge: '#FFFFFF', ink: '#FFFFFF', muted: '#E6E6E6', faint: '#B3B3B3', accent: '#FFD400', on: '#000000', red: '#FF7A7A' } },
];
// «فصل»: spring green, summer gold, autumn coral, winter blue.
const SEASON_ACCENT = { light: ['#3D7F55', '#886000', '#B04F2E', '#3F6EA6'], dark: ['#86CF9F', '#E7BB5A', '#E0896A', '#93B9EC'] };
const NOTE_COLOURS = { light: ['#FBE9A6', '#F8CDD6', '#CFE0F6', '#D3ECC9'], dark: ['#584A1F', '#5A2F3B', '#263B57', '#2E4A2C'] };

/** The colours of a theme for a season (0 spring … 3 winter), light or dark. */
function palette(theme, season, dark) {
  const t = THEMES[theme] || THEMES[0], mode = dark ? 'dark' : 'light';
  const p = { ...t[mode] };
  if (!p.accent) { p.accent = SEASON_ACCENT[mode][season]; p.on = dark ? t.dark.paper : '#FFFFFF'; }
  // the chosen part of a segmented control stands out from the well it sits in
  p.raised = dark && !t.strong ? `color-mix(in srgb, ${p.ink} 16%, ${p.surface})` : p.surface;
  p.link = t.strong ? (dark ? '#9EC1FF' : '#0037B3') : (dark ? '#8AB4F8' : '#2F6FD6');
  NOTE_COLOURS[mode].forEach((c, k) => { p['note' + k] = t.strong ? p.surface : c; });
  return p;
}
const darkQuery = matchMedia('(prefers-color-scheme: dark)');
function applyTheme(month) {
  const a = state.settings?.appearance || 0, theme = state.settings?.theme || 0;
  const dark = a === 2 || (a === 0 && darkQuery.matches);
  const p = palette(theme, Math.floor((month - 1) / 3) & 3, dark);
  const root = document.documentElement;
  for (const [k, v] of Object.entries(p)) root.style.setProperty('--' + k, v);
  root.style.colorScheme = dark ? 'dark' : 'light';
  root.dataset.sharp = THEMES[theme]?.sharp ? 1 : '';
  root.dataset.strong = THEMES[theme]?.strong ? 1 : '';
}
darkQuery.addEventListener('change', () => render());

// ---------- the moon ----------
// A small drawing of the Moon's phase from its elongation (0 new, 180 full).
function moon(e) {
  const r = 8, c = 10, k = Math.cos(e * Math.PI / 180);
  const waxing = e < 180;
  const lit = 'var(--ink)', dark = 'var(--edge)';
  // the lit half, then the terminator as half an ellipse
  const sweepOuter = waxing ? 1 : 0;
  const rx = Math.abs(k) * r;
  const sweepInner = (k > 0) === waxing ? 0 : 1;
  const d = `M${c} ${c - r} A${r} ${r} 0 0 ${sweepOuter} ${c} ${c + r} A${rx} ${r} 0 0 ${sweepInner} ${c} ${c - r}Z`;
  return `<svg width="20" height="20" viewBox="0 0 20 20" aria-hidden="true"><circle cx="${c}" cy="${c}" r="${r}" fill="${dark}"/><path d="${d}" fill="${lit}" opacity=".85"/></svg>`;
}

/** "تهران ۱۹:۰۷ ـ لندن ۱۵:۳۷": your city's clock, then the others chosen in settings. */
function clockText() { return (state.clocks || []).map(([c, t]) => `${c} ${t}`).join(' ـ '); }
/** The same clocks one under another, for the sidebar's narrow card. */
function clockRows() { return (state.clocks || []).map(([c, t]) => `<div><span>${esc(c)}</span><b>${t}</b></div>`).join(''); }
async function refreshClocks() {
  state.clocks = await invoke('clocks');
  for (const c of document.querySelectorAll('.clock')) c.textContent = clockText();
  for (const c of document.querySelectorAll('.clock-rows')) c.innerHTML = clockRows();
}

// ---------- pages ----------
// Each page file adds a function here that fills the page's element.
const pages = {};
const PAGE_TITLES = { month: 'تقویم', upcoming: 'پیش رو', search: 'جست‌وجو', reminders: 'یادآور', notes: 'یادداشت', tools: 'ابزار', settings: 'تنظیمات' };
pages.soon = async main => { main.innerHTML = `<div class="page-head"><h1 class="heading">${PAGE_TITLES[state.page] || ''}</h1></div><p class="muted">این بخش هنوز به روزپاد ۲ منتقل نشده است.</p>`; };

async function render() {
  if (desk) return drawDesk();
  await flushNote().catch(() => {});   // a note being written is saved before the page is drawn again
  applyTheme(state.todayMonth);
  const app = document.getElementById('app');
  const page = pages[state.page] || pages.soon;
  if (wide) {
    const scroll = document.getElementById('main')?.scrollTop || 0;
    app.innerHTML = sidebar() + `<div class="main page-${state.page}" id="main"></div>`;
    const main = document.getElementById('main');
    await page(main);
    if (state.keepScroll) main.scrollTop = scroll;
    state.keepScroll = false;
  } else {
    if (!['month', 'settings', 'welcome'].includes(state.page)) state.page = 'month';
    app.innerHTML = '';
    const main = document.createElement('div');
    app.append(main);
    await page(main);
    requestAnimationFrame(() => invoke('fit_board', { height: Math.ceil(app.getBoundingClientRect().height) }));
  }
}
/** Re-renders, keeping the page where it was scrolled to. */
function refresh() { state.keepScroll = true; return render(); }
function open(page) {
  if (page === 'notes:new') { state.newNote = true; page = 'notes'; }
  state.page = page; if (wide) { state.settings.page = page; } return render(); }

function sidebar() {
  const rows = [['search', 'جست‌وجو', 'search'], ['month', 'تقویم', 'calendar_rtl'], ['upcoming', 'پیش رو', 'calendar_week_start'],
    ['reminders', 'یادآور', 'alert'], ['notes', 'یادداشت', 'note'], ['tools', 'ابزار', 'toolbox']];
  return `<aside class="sidebar"><div class="brand" data-tauri-drag-region><span class="heading" data-tauri-drag-region>روزپاد</span>
    <button class="btn round" data-act="hide" title="بستن" aria-label="بستن">${icon('dismiss')}</button></div>
    ${rows.map(([id, name, ic]) => `<button class="side-row ${state.page === id ? 'on' : pages[id] ? '' : 'soon'}" data-page="${id}">${icon(ic, state.page === id)}${name}</button>`).join('')}
    <div class="grow" data-tauri-drag-region></div>
    <div class="card today-card"><div class="k">امروز</div><div class="v">${esc(state.todayLabel || '')}</div><div class="clock-rows">${clockRows()}</div>${state.wx ? `<div class="today-wx">${weatherIcon(state.wx.icon, 24)}<b>${state.wx.temp}</b><span class="muted">${esc(state.wx.words)}</span></div>` : ''}</div>
    <button class="side-row ${state.page === 'settings' ? 'on' : pages.settings ? '' : 'soon'}" data-page="settings">${icon('settings')}تنظیمات</button></aside>`;
}

/** A short message at the bottom of the window («کپی شد»), gone after a moment. */
function toast(text) {
  let t = document.getElementById('toast');
  if (!t) { t = document.createElement('div'); t.id = 'toast'; t.setAttribute('role', 'status'); document.body.append(t); }
  t.textContent = text;
  t.classList.add('on');
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => t.classList.remove('on'), 2200);
}

// ---------- input ----------
async function go(step) {
  if (step === 0) { state.day = state.today; return render(); }
  if (state.week) { state.day += 7 * step; return render(); }
  // the same day of the next or previous month (or its last day)
  const m = await invoke('month', { day: state.day, wide: false });
  const n = state.day - m.first;
  const other = await invoke('month', { day: step > 0 ? m.first + m.days : m.first - 1, wide: false });
  state.day = other.first + Math.min(n, other.days - 1);
  render();
}

document.addEventListener('click', e => {
  if (desk) return;
  const t = e.target.closest('[data-day],[data-go],[data-view],[data-act],[data-page],[data-open]');
  if (!t) return;
  if (t.dataset.day) { state.day = Number(t.dataset.day); if (state.page !== 'month') state.page = 'month'; render(); }
  else if (t.dataset.page) open(t.dataset.page);
  else if (t.dataset.open) invoke('switch_window', { toFull: true, page: t.dataset.open });
  else if (t.dataset.go) go(Number(t.dataset.go));
  else if (t.dataset.view) { state.week = t.dataset.view === 'week'; render(); }
  else if (t.dataset.act === 'hide') flushNote().finally(() => invoke('hide_window', { label }));
  else if (t.dataset.act === 'full') invoke('switch_window', { toFull: true });
  else if (t.dataset.act === 'settings') open('settings');
});

// Ctrl (⌘ on the Mac) with 1 to 6 for the pages, «,» settings, F search, T today and N a new note.
const SHORTCUT_PAGES = ['month', 'upcoming', 'reminders', 'notes', 'tools', 'search'];
document.addEventListener('keydown', e => {
  if (desk) return;
  if (!(IS_MAC ? e.metaKey : e.ctrlKey) || e.altKey) return;
  const k = e.key.toLowerCase(), code = e.code;
  let page = null;
  if (/^Digit[1-6]$/.test(code)) page = SHORTCUT_PAGES[Number(code.slice(5)) - 1];
  else if (k === ',' || code === 'Comma') page = 'settings';
  else if (code === 'KeyF') page = 'search';
  else if (code === 'KeyN') page = 'notes:new';
  else if (code === 'KeyT') { e.preventDefault(); state.day = state.today; return open('month'); }
  if (!page) return;
  e.preventDefault();
  if (wide || page === 'month' || page === 'settings') open(page);
  else invoke('switch_window', { toFull: true, page });
});

document.addEventListener('keydown', e => {
  if (desk) return;
  const k = e.key;
  if (k === 'Escape') { if (!wide && state.page !== 'month') open('month'); else flushNote().finally(() => invoke('hide_window', { label })); return; }
  // the calendar's keys, when not typing
  if (state.page !== 'month' || e.target.closest('input,textarea,select,[contenteditable]')) return;
  // arrows move the selection; right is back in time in a right-to-left calendar
  if (k === 'ArrowLeft') { state.day += 1; render(); }
  else if (k === 'ArrowRight') { state.day -= 1; render(); }
  else if (k === 'ArrowDown') { state.day += 7; render(); }
  else if (k === 'ArrowUp') { state.day -= 7; render(); }
  else if (k === 'PageDown') go(1);
  else if (k === 'PageUp') go(-1);
  else if (k === 'Home' || k === 't') go(0);
});

// The small window closes itself after 90 seconds in the background.
let idle;
addEventListener('blur', () => { if (!wide && !desk) idle = setTimeout(() => { state.day = state.today; invoke('hide_window', { label }); }, 90000); });
addEventListener('focus', () => clearTimeout(idle));
if (wide) addEventListener('resize', () => { if (state.page !== 'month') return; clearTimeout(window.rs); window.rs = setTimeout(render, 60); });

async function refreshToday() {
  state.today = await invoke('today');
  const d = await invoke('day', { day: state.today });
  state.todayLabel = `${d.weekday}، ${d.date.split(' ').slice(0, 2).join(' ')}`;
  const m = await invoke('month', { day: state.today, wide: false });
  state.todayMonth = m.month;
}

