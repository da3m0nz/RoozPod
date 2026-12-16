// RoozPod 2's interface. The Rust side (app/src-tauri) builds each view from the
// calendar engine; this file only draws them and handles input.
'use strict';

const tauri = window.__TAURI__;
const invoke = (cmd, args) => tauri.core.invoke(cmd, args);
const label = new URLSearchParams(location.search).get('window') || 'board';
const wide = label === 'full';
document.body.className = wide ? 'full' : 'board';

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

// ---------- colours: the season's palette, as in RoozPod 1 (src/theme.h) ----------
const hex = n => '#' + n.toString(16).padStart(6, '0');
const rgba = (n, a) => `rgb(${n >> 16} ${(n >> 8) & 255} ${n & 255} / ${(a / 255).toFixed(3)})`;
function palette(season, dark) {
  const lightAccent = [0x3d7f55, 0x9a6a12, 0xc4623f, 0x3f6ea6];
  const darkAccent = [0x86cf9f, 0xe7bb5a, 0xe0896a, 0x93b9ec];
  const fields = [[0x8fd3a4, 0xf2c6d8], [0xf6cf72, 0xf3a76b], [0xf09a6c, 0xf5cf8e], [0x93bdf0, 0xc6b9ee]];
  const accent = (dark ? darkAccent : lightAccent)[season];
  const p = dark ? {
    paper: hex(0x1f1e1c), ink: hex(0xede9e1), muted: hex(0xa39d94), faint: hex(0x6f6a63),
    card: rgba(0x302e2b, 150), edge: rgba(0xffffff, 22), control: rgba(0xffffff, 18), 'control-hover': rgba(0xffffff, 30),
    raised: rgba(0xffffff, 36), red: hex(0xef8070), 'on-accent': hex(0x1f1e1c), 'field-alpha': 80 / 255,
    veil: rgba(0x1f1e1c, 205), sidebar: rgba(0x1f1e1c, 150), friday: rgba(0xffffff, 8), 'hover-cell': rgba(0xffffff, 10),
    tint: rgba(accent, 60), 'tint-soft': rgba(accent, 26),
  } : {
    paper: hex(0xf4f1ea), ink: hex(0x2b2824), muted: hex(0x7a7369), faint: hex(0xafa89e),
    card: rgba(0xffffff, 140), edge: rgba(0x2b2824, 24), control: rgba(0xffffff, 105), 'control-hover': rgba(0xffffff, 190),
    raised: rgba(0xffffff, 230), red: hex(0xc0432f), 'on-accent': hex(0xfffdf8), 'field-alpha': 125 / 255,
    veil: rgba(0xf4f1ea, 215), sidebar: rgba(0xf4f1ea, 165), friday: rgba(0x2b2824, 8), 'hover-cell': rgba(0x2b2824, 6),
    tint: rgba(accent, 40), 'tint-soft': rgba(accent, 22),
  };
  // notes: yellow, pink, blue, green
  (dark ? [0x584a1f, 0x5a2f3b, 0x263b57, 0x2e4a2c] : [0xfbe9a6, 0xf8cdd6, 0xcfe0f6, 0xd3ecc9]).forEach((c, k) => { p['note' + k] = hex(c); });
  p.accent = hex(accent);
  p.field1 = hex(fields[season][0]);
  p.field2 = hex(fields[season][1]);
  return p;
}
const darkQuery = matchMedia('(prefers-color-scheme: dark)');
function applyTheme(month) {
  const a = state.settings?.appearance || 0;
  const dark = a === 2 || (a === 0 && darkQuery.matches);
  const p = palette(Math.floor((month - 1) / 3) & 3, dark);
  for (const [k, v] of Object.entries(p)) document.documentElement.style.setProperty('--' + k, v);
  document.documentElement.style.colorScheme = dark ? 'dark' : 'light';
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
    if (state.page !== 'month' && state.page !== 'settings') state.page = 'month';
    app.innerHTML = '';
    const main = document.createElement('div');
    app.append(main);
    await page(main);
    requestAnimationFrame(() => invoke('fit_board', { height: Math.ceil(app.getBoundingClientRect().height) }));
  }
}
/** Re-renders, keeping the page where it was scrolled to. */
function refresh() { state.keepScroll = true; return render(); }
function open(page) { state.page = page; if (wide) { state.settings.page = page; } return render(); }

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

document.addEventListener('keydown', e => {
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
addEventListener('blur', () => { if (!wide) idle = setTimeout(() => { state.day = state.today; invoke('hide_window', { label }); }, 90000); });
addEventListener('focus', () => clearTimeout(idle));
if (wide) addEventListener('resize', () => { if (state.page !== 'month') return; clearTimeout(window.rs); window.rs = setTimeout(render, 60); });

async function refreshToday() {
  state.today = await invoke('today');
  const d = await invoke('day', { day: state.today });
  state.todayLabel = `${d.weekday}، ${d.date.split(' ').slice(0, 2).join(' ')}`;
  const m = await invoke('month', { day: state.today, wide: false });
  state.todayMonth = m.month;
}

