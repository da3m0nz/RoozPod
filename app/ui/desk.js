// On the desktop: sticky notes (one window for each pinned note) and the three widgets
// (the month, today, prayer times). Each window draws itself, then asks Rust for its height.
// Drag one anywhere to move it; a double click opens the note, or the calendar.
'use strict';

const deskKind = label.startsWith('sticky-') ? 'sticky' : label.replace('widget-', '');
const noteIndex = deskKind === 'sticky' ? Number(label.slice(7)) : -1;
if (desk) document.documentElement.style.setProperty('--desk-w', ({ sticky: 230, month: 272, today: 220, prayer: 236 }[deskKind] || 230) + 'px');

// ---------- a note, read-only ----------
const INLINE_TAGS = { bold: 'b', italic: 'i', underline: 'u', strike: 's', highlight: 'mark' };
function inlineHtml(text) {
  return inlineNodes(text).map(n => {
    let h = esc(n.text);
    for (const m of n.marks || []) {
      if (m.type === 'link') h = `<a data-href="${esc(m.attrs.href)}" title="${esc(m.attrs.href)}">${h}</a>`;
      else if (INLINE_TAGS[m.type]) h = `<${INLINE_TAGS[m.type]}>${h}</${INLINE_TAGS[m.type]}>`;
    }
    return h;
  }).join('');
}

/** A note's lines, as on the page: headings, lists, checkboxes you can tick, quotes and links. */
function noteHtml(text) {
  return text.split('\n').map((raw, k) => {
    const spaces = raw.match(/^ */)[0].length, line = raw.slice(spaces), pad = `style="padding-inline-start:${Math.floor(spaces / 2) * 16}px"`;
    let m;
    if (!line.trim()) return '<div class="gap"></div>';
    if (line === '---') return '<hr class="rule">';
    if ((m = line.match(/^(#{1,3}) (.*)$/))) return `<div class="h${m[1].length} heading">${inlineHtml(m[2])}</div>`;
    if ((m = line.match(/^\[([ xX])\] (.*)$/))) {
      const on = m[1] !== ' ';
      return `<div class="li check ${on ? 'done' : ''}" ${pad}><button class="box" data-line="${k}" role="checkbox" aria-checked="${on}" aria-label="تیک">${on ? icon('checkmark') : ''}</button><span>${inlineHtml(m[2])}</span></div>`;
    }
    if ((m = line.match(/^- (.*)$/))) return `<div class="li" ${pad}><i class="bullet">•</i><span>${inlineHtml(m[1])}</span></div>`;
    if ((m = line.match(/^(\d+)[.)] (.*)$/))) return `<div class="li" ${pad}><i class="bullet">${fa(m[1])}.</i><span>${inlineHtml(m[2])}</span></div>`;
    if ((m = line.match(/^> (.*)$/))) return `<blockquote>${inlineHtml(m[1])}</blockquote>`;
    return `<div class="p">${inlineHtml(line)}</div>`;
  }).join('');
}

async function stickyHtml() {
  const n = (await invoke('notes'))[noteIndex];
  if (!n) return '';
  document.body.style.background = `var(--note${n.color & 3})`;
  return `<div class="sticky">
    <div class="sticky-bar"><i class="pin-dot" style="--dot:${NOTE_COLORS[n.color & 3][1]}"></i><span class="grow"></span>
      <button class="btn plain-icon" data-unpin title="برداشتن از دسکتاپ" aria-label="برداشتن از دسکتاپ">${icon('dismiss')}</button></div>
    <div class="sticky-body" dir="auto">${noteHtml(n.text)}</div></div>`;
}

// ---------- the widgets ----------
async function monthWidget() {
  const [m, d] = await Promise.all([invoke('month', { day: state.today, wide: false }), invoke('day', { day: state.today })]);
  const clock = (state.clocks || [])[0];
  let grid = SHORT.map((w, i) => `<span class="wd ${i === 6 ? 'red' : ''}">${w}</span>`).join('');
  for (let i = 0; i < m.cells[0].column; i++) grid += '<span></span>';
  for (const c of m.cells) grid += `<span class="${[c.today && 'today', (c.holiday || c.column === 6) && 'red'].filter(Boolean).join(' ')}">${c.number}</span>`;
  const w = state.wx;
  return `<div class="widget w-month"><div class="w-head"><b class="heading">${esc(m.title)}</b>${clock ? `<span class="muted">${esc(clock[0])} <b class="accent">${clock[1]}</b></span>` : ''}</div>
    <div class="w-grid">${grid}</div>
    <div class="w-foot"><span class="${d.holiday ? 'red' : ''}">${esc(d.weekday)}، ${esc(d.date)}</span>${w ? `<span class="w-wx">${weatherIcon(w.icon, 22)}<b>${w.temp}</b></span>` : ''}</div></div>`;
}

async function todayWidget() {
  const [d, y] = await Promise.all([invoke('day', { day: state.today }), invoke('ymd', { day: state.today, cal: 0 })]);
  const w = state.wx;
  const red = d.holiday || (state.today + 2) % 7 === 6;
  return `<div class="widget w-today"><div class="w-weekday heading ${red ? 'red' : 'accent'}">${esc(d.weekday)}</div>
    <div class="w-num">${fa(String(y.d).padStart(2, '0'))}</div>
    <div class="w-month muted">${esc(y.months[y.m - 1])} ${fa(y.y)}</div>
    ${w ? `<hr class="rule"><div class="w-wx">${weatherIcon(w.icon, 30)}<b>${w.temp}</b><span class="muted">${esc(w.words)}</span></div>` : ''}</div>`;
}

async function prayerWidget() {
  const p = await invoke('prayers', { day: state.today });
  return `<div class="widget w-prayer"><div class="w-head"><b>اوقات شرعی ـ ${esc(p.city)}</b></div>
    ${p.rows.map(([n, t, next]) => `<div class="w-row ${next ? 'next' : ''}"><span>${esc(n)}</span><b>${t}</b></div>`).join('')}</div>`;
}

// ---------- drawing, moving, clicking ----------
let deskBusy = false, deskAgain = false;
async function drawDesk() {
  if (deskBusy) { deskAgain = true; return; }
  deskBusy = true;
  try {
    state.settings = await invoke('get_settings');
    await refreshToday();
    await refreshClocks();
    state.wx = state.settings.weather ? (await invoke('weather', { day: state.today }))?.today : null;
    applyTheme(state.todayMonth);
    const app = document.getElementById('app');
    const html = deskKind === 'sticky' ? await stickyHtml() : deskKind === 'month' ? await monthWidget() : deskKind === 'today' ? await todayWidget() : await prayerWidget();
    if (!html) return;
    app.innerHTML = html;
    // a hidden window gets no animation frames: measure now (the width is fixed), and again once shown
    const height = () => Math.ceil(app.firstElementChild.getBoundingClientRect().height);
    await invoke('desk_ready', { height: height() });
    requestAnimationFrame(() => invoke('desk_ready', { height: height() }));
  } finally {
    deskBusy = false;
    if (deskAgain) { deskAgain = false; drawDesk(); }
  }
}

function startDesk() {
  drawDesk();
  for (const e of ['desk', 'data', 'settings', 'weather', 'new-day', 'sync']) tauri.event.listen(e, () => drawDesk());
  // the clocks, and which prayer comes next
  if (deskKind !== 'sticky') setInterval(drawDesk, 30000);
  const win = tauri.window.getCurrentWindow();
  let last = 0;
  document.addEventListener('mousedown', e => {
    if (e.button !== 0 || e.target.closest('button,a')) return;
    // two presses in a row are a double click (dragging would swallow the second one)
    if (e.timeStamp - last < 400) {
      last = 0;
      if (deskKind === 'sticky') invoke('open_note', { index: noteIndex }); else invoke('open_calendar');
      return;
    }
    last = e.timeStamp;
    win.startDragging();
  });
  document.addEventListener('click', e => {
    const a = e.target.closest('a[data-href]');
    if (a) return invoke('plugin:opener|open_url', { url: a.dataset.href });
    const box = e.target.closest('[data-line]');
    if (box) return invoke('toggle_check', { index: noteIndex, line: Number(box.dataset.line) });
    if (e.target.closest('[data-unpin]')) invoke('unpin_note', { index: noteIndex });
  });
}
