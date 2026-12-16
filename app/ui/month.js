// The calendar: the month or week and the selected day's card, in both windows.
'use strict';

// ---------- pieces ----------
function monthGrid(m) {
  let h = `<div class="weekdays">${(wide ? WEEKDAYS : SHORT).map(w => `<span>${w}</span>`).join('')}</div><div class="grid">`;
  const offset = m.cells[0].column;
  for (let i = 0; i < offset; i++) h += `<div class="day blank"></div>`;
  for (const c of m.cells) {
    const cls = ['day', c.today && 'today', c.day === state.day && 'selected', c.holiday && 'holiday', c.column === 6 && 'fri'].filter(Boolean).join(' ');
    let inner = `<span class="n">${c.number}</span>`;
    if (wide) {
      inner = `<div class="tile-top"><span class="n">${c.number}</span><span class="alt">${esc(c.gregorian)}</span></div>`;
      // a dot for each event (up to four): red for a holiday, the accent for a reminder
      if (c.chips.length) inner += `<div class="dots" title="${esc(c.chips.map(x => x.text).join('\n'))}">${c.chips.slice(0, 4).map(x =>
        `<i class="${['', 'holiday', 'reminder'][x.role]}"></i>`).join('')}</div>`;
    } else if (c.reminder) inner += `<span class="dot"></span>`;
    h += `<div class="${cls}" data-day="${c.day}" role="button" tabindex="-1" aria-label="${c.number}">${inner}</div>`;
  }
  // the small window always shows six weeks, so nothing under the grid moves from month to month
  if (!wide) for (let i = offset + m.cells.length; i < 42; i++) h += `<div class="day blank"></div>`;
  h += '</div>';
  if (wide) {
    // under the grid: this month's holidays and reminders, in order
    const list = m.cells.flatMap(c => c.chips.filter(x => x.role).map(x => [c, x]));
    if (list.length) h += `<div class="month-list"><h2 class="section">تعطیلات و یادآورهای این ماه</h2><div class="card rows">${list.map(([c, x]) =>
      `<button class="item month-item ${c.day === state.day ? 'on' : ''}" data-day="${c.day}"><b class="${x.role === 1 ? 'red' : 'accent'}">${c.number}</b><span class="text">${esc(x.text)}</span></button>`).join('')}</div></div>`;
  }
  return h;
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

const weatherIcon = (name, size = 28) => `<img class="wx-icon" src="assets/weather/${name}.svg" width="${size}" height="${size}" alt="">`;

/** The day's weather: now (today) or the forecast, then the next hours and the air (today, in the full window). */
function weatherBlock(w) {
  if (!w?.day) return '';
  const d = w.day, now = state.day === state.today;
  let h = `<h3 class="wx-title">آب‌وهوا ـ ${esc(w.city)}</h3><div class="wx">${weatherIcon(d.icon, 46)}
    <div class="wx-main"><b class="wx-temp">${d.temp}</b><span class="wx-words">${esc(d.words)}</span></div>
    <div class="wx-range"><span>بیشینه <b>${d.high}</b></span><span>کمینه <b>${d.low}</b></span></div>
    ${now && w.aqi ? `<div class="wx-aqi" style="--aqi:${w.aqi[2]}" title="شاخص کیفیت هوا"><b>${w.aqi[0]}</b><span>${esc(w.aqi[1])}</span></div>` : ''}</div>`;
  if (wide && now && w.hours.length) {
    h += `<div class="wx-hours">${w.hours.map((x, i) => `<div><span class="muted">${i ? x.hour : 'اکنون'}</span>${weatherIcon(x.icon, 26)}<b>${x.temp}</b></div>`).join('')}</div>`;
  }
  return h;
}

/** The day's prayer times, in a grid; today's next one in the accent. */
function prayerGroup(p) {
  if (!p) return '';
  return `<div class="group"><h3>اوقات شرعی ـ ${esc(p.city)}</h3><div class="prayers">${p.rows.map(([n, t, next]) =>
    `<div class="${next ? 'next' : ''}"><span>${esc(n)}</span><b>${t}</b></div>`).join('')}</div></div>`;
}

function dayCard(d, w, p) {
  let h = `<section class="card daycard"><div class="top"><h2 class="heading">${esc(d.weekday)}، ${esc(d.date)}</h2>
    <span class="rel ${d.today ? 'now' : ''}">${esc(d.relative)}</span></div>
    <div class="dates">${d.dates.map(x => esc(x[1])).join(' ـ ')}</div>${weatherBlock(w)}<hr class="rule">`;
  const groups = d.groups.filter(g => g.items.length);
  if (!groups.some(g => g.title !== 'آسمان')) h += `<div class="empty">رویدادی برای این روز ثبت نشده است.</div>`;
  for (const g of groups) {
    if (g.title === 'آسمان') { h += prayerGroup(p); p = null; }
    h += `<div class="group">${g.title ? `<h3>${esc(g.title)}</h3>` : ''}<ul>${g.items.map(i =>
      i.phase != null ? `<li class="moon">${moon(i.phase)}${esc(i.text)}</li>` : `<li>${esc(i.text)}</li>`).join('')}</ul></div>`;
  }
  const cal = state.copyCal || 0;
  return h + prayerGroup(p) + `<hr class="rule"><div class="copy-row"><span class="muted">کپی تاریخ</span>
    ${segmented('copycal', [[0, 'شمسی'], [1, 'میلادی'], [2, 'قمری']], cal)}
    <button class="btn" data-copy="0">متنی</button><button class="btn" data-copy="1">عددی</button></div></section>`;
}
document.addEventListener('pick', e => { if (e.target.dataset?.seg === 'copycal') state.copyCal = e.detail; });
document.addEventListener('click', async e => {
  const b = e.target.closest('[data-copy]');
  if (!b) return;
  const text = await invoke('date_text', { day: state.day, cal: state.copyCal || 0, numeric: b.dataset.copy === '1' });
  try { await navigator.clipboard.writeText(text); toast(`کپی شد: ${text}`); } catch (_) { toast('کپی تاریخ انجام نشد.'); }
});

function viewSwitch() {
  return `<div class="segment" role="tablist"><button data-view="month" class="${state.week ? '' : 'on'}">ماه</button><button data-view="week" class="${state.week ? 'on' : ''}">هفته</button></div>`;
}

// ---------- the page ----------
pages.month = async function (main) {
  const [m, d, w, p] = await Promise.all([invoke('month', { day: state.day, wide }), invoke('day', { day: state.day }),
    invoke('weather', { day: state.day }), state.settings.prayers ? invoke('prayers', { day: state.day }) : null]);
  const unit = state.week ? 'هفته' : 'ماه';
  const title = state.week ? weekTitle() : m.title;
  const body = state.week ? await weekList() : monthGrid(m);
  if (wide) {
    main.classList.add('calendar');
    main.innerHTML = `
      <div class="month"><div class="month-head" data-tauri-drag-region><div><div class="heading">${esc(await title)}</div><div class="sub">${esc(m.subtitle)}</div></div>
        <span class="spacer"></span>${viewSwitch()}
        <div class="arrows"><button class="btn round" data-go="-1" title="${unit} قبل" aria-label="${unit} قبل">${icon('chevron_right')}</button>
        <button class="btn" data-go="0">امروز</button>
        <button class="btn round" data-go="1" title="${unit} بعد" aria-label="${unit} بعد">${icon('chevron_left')}</button></div></div>
        ${body}</div>
      <div class="dayside">${dayCard(d, w, p)}</div>`;
  } else {
    main.innerHTML = `<div class="board-top"><span class="clock">${clockText()}</span>
      <span class="tools"><button class="btn round" data-act="settings" title="تنظیمات" aria-label="تنظیمات">${icon('settings')}</button>
      <button class="btn round" data-act="full" title="پنجرهٔ بزرگ" aria-label="پنجرهٔ بزرگ">${icon('arrow_maximize')}</button>
      <button class="btn round" data-act="hide" title="بستن" aria-label="بستن">${icon('subtract')}</button></span></div>
      <div class="board-title heading">${esc(await title)}</div>
      <div class="nav3"><button class="btn" data-go="-1">${icon('chevron_right')}<span style="flex:1">${unit} قبل</span></button>
        <button class="btn prominent" data-go="0">امروز</button>
        <button class="btn" data-go="1"><span style="flex:1">${unit} بعد</span>${icon('chevron_left')}</button></div>
      <div class="views">${viewSwitch()}</div>
      ${body}${dayCard(d, w, p)}
      <div class="nav3 quick"><button class="btn" data-open="reminders">یادآور تازه</button><button class="btn" data-open="notes">یادداشت تازه</button><button class="btn" data-open="search">جست‌وجو</button></div>`;
  }
};
async function weekTitle() {
  const s = state.day - (state.day + 2) % 7;
  const [a, b] = await Promise.all([invoke('day', { day: s }), invoke('day', { day: s + 6 })]);
  const [ad, am, ay] = a.date.split(' '), last = b.date;
  if (am === b.date.split(' ')[1]) return `${ad} تا ${last}`;
  return `${ay === b.date.split(' ')[2] ? `${ad} ${am}` : a.date} تا ${last}`;
}


/** The card that shows while the pointer rests on the tray icon: today in short. */
async function hoverCard() {
  const d = await invoke('day', { day: state.today });
  const w = state.wx;
  const items = [];
  for (const g of d.groups) for (const i of g.items) if (items.length < 7) items.push([g.title, i]);
  const clocks = state.settings.show_clocks ? clockText() : '';
  return `<div class="hovercard"><div class="hc-top">
      <div class="hc-text"><h2 class="heading">${esc(d.weekday)}، ${esc(d.date)}</h2>
        <div class="muted">${d.dates.map(x => esc(x[1])).join(' ـ ')}</div>
        ${clocks ? `<div class="hc-clocks">${esc(clocks)}</div>` : ''}</div>
      ${w ? `<div class="hc-wx">${weatherIcon(w.icon, 40)}<div><b>${w.temp}</b><span class="muted">${esc(w.words)}</span></div></div>` : ''}</div>
    ${items.length ? `<hr class="rule"><ul class="hc-list">${items.map(([t, i]) =>
      `<li>${i.phase != null ? moon(i.phase) : '<i></i>'}<span>${esc(i.text)}</span></li>`).join('')}</ul>` : ''}</div>`;
}
