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

// ---------- pieces ----------
function monthGrid(m) {
  let h = `<div class="weekdays">${(wide ? WEEKDAYS : SHORT).map(w => `<span>${w}</span>`).join('')}</div><div class="grid" style="grid-template-rows:repeat(${wide ? m.rows : 6},1fr)">`;
  const offset = m.cells[0].column;
  for (let i = 0; i < offset; i++) h += `<div class="day blank"></div>`;
  for (const c of m.cells) {
    const cls = ['day', c.today && 'today', c.day === state.day && 'selected', c.holiday && 'holiday', c.column === 6 && 'fri'].filter(Boolean).join(' ');
    let inner = `<span class="n">${c.number}</span>`;
    if (wide) {
      // as many events as fit; the last line says how many more
      const slots = Math.max(1, Math.floor((cellHeight(m.rows) - 42) / 19));
      const fit = c.chips.length > slots ? slots - 1 : slots;
      inner += c.chips.slice(0, fit).map(x => `<div class="chip ${['', 'holiday', 'reminder'][x.role]}" title="${esc(x.text)}">${esc(x.text)}</div>`).join('');
      if (c.chips.length > fit) inner += `<div class="chip more">${fa(c.chips.length - fit)} مورد دیگر</div>`;
    } else if (c.reminder) inner += `<span class="dot"></span>`;
    h += `<div class="${cls}" data-day="${c.day}" role="button" tabindex="-1" aria-label="${c.number}">${inner}</div>`;
  }
  // the small window always shows six weeks, so nothing under the grid moves from month to month
  if (!wide) for (let i = offset + m.cells.length; i < 42; i++) h += `<div class="day blank"></div>`;
  return h + '</div>';
}
function cellHeight(rows) {
  const room = innerHeight - 20 - 20 - 64 - 30;
  return room / rows;
}

async function weekList() {
  const start = state.day - (state.day + 2) % 7;
  const days = await Promise.all([...Array(7)].map((_, k) => invoke('day', { day: start + k })));
  return `<div class="week">${days.map((d, k) => {
    const items = d.groups.filter(g => g.title !== 'آسمان').flatMap(g => g.items);
    const cls = ['row', d.today && 'today', d.day === state.day && 'selected', d.holiday && 'holiday'].filter(Boolean).join(' ');
    return `<div class="${cls}" data-day="${d.day}" role="button" tabindex="-1"><span class="d">${esc(fa(d.date.split(' ')[0]))} ـ ${WEEKDAYS[k]}</span>
      <span class="first">${items[0] ? esc(items[0].text) : ''}</span>${items.length > 1 ? `<span class="more">${fa(items.length - 1)}+</span>` : ''}</div>`;
  }).join('')}</div>`;
}

function dayCard(d) {
  let h = `<section class="card daycard"><div class="top"><h2 class="heading">${esc(d.weekday)}، ${esc(d.date)}</h2>
    <span class="rel ${d.today ? 'now' : ''}">${esc(d.relative)}</span></div>
    <div class="dates">${d.dates.map(x => esc(x[1])).join(' ـ ')}</div><hr class="rule">`;
  const groups = d.groups.filter(g => g.items.length);
  if (!groups.some(g => g.title !== 'آسمان')) h += `<div class="empty">رویدادی برای این روز ثبت نشده است.</div>`;
  for (const g of groups) {
    h += `<div class="group">${g.title ? `<h3>${esc(g.title)}</h3>` : ''}<ul>${g.items.map(i =>
      i.phase != null ? `<li class="moon">${moon(i.phase)}${esc(i.text)}</li>` : `<li>${esc(i.text)}</li>`).join('')}</ul></div>`;
  }
  return h + '</section>';
}

function viewSwitch() {
  return `<div class="segment" role="tablist"><button data-view="month" class="${state.week ? '' : 'on'}">ماه</button><button data-view="week" class="${state.week ? 'on' : ''}">هفته</button></div>`;
}

function clockText() {
  const t = new Date();
  return fa(`${String(t.getHours()).padStart(2, '0')}:${String(t.getMinutes()).padStart(2, '0')}`);
}

// ---------- pages ----------
async function render() {
  const [m, d] = await Promise.all([invoke('month', { day: state.day, wide }), invoke('day', { day: state.day })]);
  applyTheme(state.todayMonth);
  const unit = state.week ? 'هفته' : 'ماه';
  const title = state.week ? weekTitle() : m.title;
  const body = state.week ? await weekList() : monthGrid(m);
  const app = document.getElementById('app');
  if (wide) {
    app.innerHTML = `${sidebar()}<div class="main">
      <div class="month"><div class="month-head" data-tauri-drag-region><div><div class="heading">${esc(await title)}</div><div class="sub">${esc(m.subtitle)}</div></div>
        <span class="spacer"></span>${viewSwitch()}
        <div class="arrows"><button class="btn round" data-go="-1" title="${unit} قبل" aria-label="${unit} قبل">${icon('chevron_right')}</button>
        <button class="btn" data-go="0">امروز</button>
        <button class="btn round" data-go="1" title="${unit} بعد" aria-label="${unit} بعد">${icon('chevron_left')}</button></div></div>
        ${body}</div>
      <div class="dayside">${dayCard(d)}</div></div>`;
  } else {
    app.innerHTML = `<div class="board-top"><span class="clock">تهران  ${clockText()}</span>
      <span class="tools"><button class="btn round" data-act="settings" title="تنظیمات" aria-label="تنظیمات">${icon('settings')}</button>
      <button class="btn round" data-act="full" title="پنجرهٔ بزرگ" aria-label="پنجرهٔ بزرگ">${icon('arrow_maximize')}</button>
      <button class="btn round" data-act="hide" title="بستن" aria-label="بستن">${icon('subtract')}</button></span></div>
      <div class="board-title heading">${esc(await title)}</div>
      <div class="nav3"><button class="btn" data-go="-1">${icon('chevron_right')}<span style="flex:1">${unit} قبل</span></button>
        <button class="btn prominent" data-go="0">امروز</button>
        <button class="btn" data-go="1"><span style="flex:1">${unit} بعد</span>${icon('chevron_left')}</button></div>
      <div class="views">${viewSwitch()}</div>
      ${body}${dayCard(d)}`;
    requestAnimationFrame(() => invoke('fit_board', { height: Math.ceil(document.getElementById('app').getBoundingClientRect().height) }));
  }
}
async function weekTitle() {
  const s = state.day - (state.day + 2) % 7;
  const [a, b] = await Promise.all([invoke('day', { day: s }), invoke('day', { day: s + 6 })]);
  const [ad, am, ay] = a.date.split(' '), last = b.date;
  if (am === b.date.split(' ')[1]) return `${ad} تا ${last}`;
  return `${ay === b.date.split(' ')[2] ? `${ad} ${am}` : a.date} تا ${last}`;
}

function sidebar() {
  const rows = [['search', 'جست‌وجو', 'search'], ['month', 'تقویم', 'calendar_rtl'], ['upcoming', 'پیش رو', 'calendar_week_start'],
    ['reminders', 'یادآور', 'alert'], ['notes', 'یادداشت', 'note'], ['tools', 'ابزار', 'toolbox']];
  return `<aside class="sidebar"><div class="brand" data-tauri-drag-region><span class="heading" data-tauri-drag-region>روزپاد</span>
    <button class="btn round" data-act="hide" title="بستن" aria-label="بستن">${icon('dismiss')}</button></div>
    ${rows.map(([id, name, ic]) => `<button class="side-row ${state.page === id ? 'on' : id === 'month' ? '' : 'soon'}" data-page="${id}">${icon(ic, state.page === id)}${name}</button>`).join('')}
    <div class="grow" data-tauri-drag-region></div>
    <div class="card today-card"><div class="k">امروز</div><div class="v">${esc(state.todayLabel || '')}</div><div class="k">تهران ${clockText()}</div></div>
    <button class="side-row soon" data-page="settings">${icon('settings')}تنظیمات</button></aside>`;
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
  const t = e.target.closest('[data-day],[data-go],[data-view],[data-act],[data-page]');
  if (!t) return;
  if (t.dataset.day) { state.day = Number(t.dataset.day); render(); }
  else if (t.dataset.go) go(Number(t.dataset.go));
  else if (t.dataset.view) { state.week = t.dataset.view === 'week'; render(); }
  else if (t.dataset.act === 'hide') invoke('hide_window', { label });
  else if (t.dataset.act === 'full') invoke('switch_window', { toFull: true });
});

document.addEventListener('keydown', e => {
  const k = e.key;
  if (k === 'Escape') invoke('hide_window', { label });
  // arrows move the selection; right is back in time in a right-to-left calendar
  else if (k === 'ArrowLeft') { state.day += 1; render(); }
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
if (wide) addEventListener('resize', () => { clearTimeout(window.rs); window.rs = setTimeout(render, 60); });

async function refreshToday() {
  state.today = await invoke('today');
  const d = await invoke('day', { day: state.today });
  state.todayLabel = `${d.weekday}، ${d.date.split(' ').slice(0, 2).join(' ')}`;
  const m = await invoke('month', { day: state.today, wide: false });
  state.todayMonth = m.month;
}

(async () => {
  state.settings = await invoke('get_settings');
  await refreshToday();
  state.day = state.today;
  await render();
  tauri.event.listen('shown', () => render());
  tauri.event.listen('new-day', async () => { const was = state.day === state.today; await refreshToday(); if (was) state.day = state.today; render(); });
  tauri.event.listen('settings', async () => { state.settings = await invoke('get_settings'); render(); });
  setInterval(() => { for (const c of document.querySelectorAll('.clock')) c.textContent = `تهران  ${clockText()}`; }, 15000);
})();
