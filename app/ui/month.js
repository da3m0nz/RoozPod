// The calendar: the month or week and the selected day's card, in both windows.
'use strict';

// ---------- pieces ----------
function monthGrid(m) {
  let h = `<div class="weekdays" aria-hidden="true">${(wide ? WEEKDAYS : SHORT).map(w => `<span>${w}</span>`).join('')}</div><div class="grid" role="group" aria-label="${esc(m.title)}">`;
  const offset = m.cells[0].column;
  for (let i = 0; i < offset; i++) h += `<div class="day blank" aria-hidden="true"></div>`;
  // the selected day is the one stop for Tab; arrows move from day to day. A screen reader hears
  // the whole date and what the day holds.
  const month = String(m.title || '').split(' ')[0];
  for (const c of m.cells) {
    const cls = ['day', c.today && 'today', c.day === state.day && 'selected', c.holiday && 'holiday', c.column === 6 && 'fri'].filter(Boolean).join(' ');
    let inner = `<span class="n">${c.number}</span>`;
    if (wide) {
      inner = `<div class="tile-top"><span class="n">${c.number}</span><span class="alt">${esc(latin(c.gregorian))}</span></div>`;
      // a dot for each event (up to four): red for a holiday, the accent for a reminder
      if (c.chips.length) inner += `<div class="dots" title="${esc(c.chips.map(x => x.text).join('\n'))}">${c.chips.slice(0, 4).map(x =>
        `<i class="${['', 'holiday', 'reminder'][x.role]}"></i>`).join('')}</div>`;
    } else {
      // the small window's tile: the day, the Gregorian day under it, a short line for a reminder
      inner += `<span class="alt">${esc(c.gregorian)}</span>`;
      if (c.reminder) inner += `<span class="dot"></span>`;
    }
    const said = [`${WEEKDAYS[c.column]} ${c.number} ${month}`, c.today && 'امروز', c.holiday && 'تعطیل', c.reminder && 'یادآور دارد',
      c.chips.length && c.chips.map(x => x.text).join('، ')].filter(Boolean).join('، ');
    h += `<div class="${cls}" data-day="${c.day}" role="button" tabindex="${c.day === state.day ? 0 : -1}" aria-label="${esc(said)}" ${c.day === state.day ? 'aria-current="date"' : ''}>${inner}</div>`;
  }
  h += '</div>';
  if (wide) h += monthList(m, 'in-month');
  return h;
}
/** This month's holidays and reminders, in order. The large window draws it in three places and
 *  its size picks one (style.css): under the month, under the day card, or in a pane of its own. */
function monthList(m, where) {
  const list = m.cells.flatMap(c => c.chips.filter(x => x.role).map(x => [c, x]));
  if (!list.length) return '';
  return `<div class="month-list ${where}"><h2 class="section">تعطیلات و یادآورهای این ماه</h2><div class="card rows">${list.map(([c, x]) =>
    `<button class="item month-item" data-day="${c.day}"><b class="${x.role === 1 ? 'red' : 'accent'}">${c.number}</b><span class="text">${esc(x.text)}</span></button>`).join('')}</div></div>`;
}

// the third column of a very wide window stays even in a month with nothing in it, so the month
// and its arrows never move sideways from one month to the next
const emptyMonthList = `<div class="month-list in-pane"><h2 class="section">تعطیلات و یادآورهای این ماه</h2>
  <div class="card pad"><p class="muted">این ماه تعطیلی یا یادآوری ندارد.</p></div></div>`;

async function weekList() {
  const start = state.day - (state.day + 2) % 7;
  const days = await Promise.all([...Array(7)].map((_, k) => invoke('day', { day: start + k })));
  return `<div class="week">${days.map((d, k) => {
    // the holiday's own event first: it is the one the row shows
    const all = d.groups.filter(g => g.title !== 'آسمان').flatMap(g => g.items);
    const items = [...all.filter(i => i.holiday), ...all.filter(i => !i.holiday)];
    const cls = ['row', d.today && 'today', d.day === state.day && 'selected', d.holiday && 'holiday'].filter(Boolean).join(' ');
    return `<div class="${cls}" data-day="${d.day}" role="button" tabindex="-1"><span class="d">${esc(d.date.split(' ').slice(0, 2).join(' '))}، ${WEEKDAYS[k]}</span>
      <span class="first${items[0]?.holiday ? ' hol' : ''}">${items[0] ? esc(items[0].text) : ''}</span>${items.length > 1 ? `<span class="more">${fa(items.length - 1)}+</span>` : ''}</div>`;
  }).join('')}</div>`;
}

// still copies in the light mode (tools/weather_still.py): the icons' own animation can't be stopped from CSS
const weatherIcon = (name, size = 28) => `<img class="wx-icon" src="assets/${isLite() ? 'weather-still' : 'weather'}/${name}.svg" width="${size}" height="${size}" alt="">`;

/** A bar for a day's lowest to highest, placed between the week's lowest and highest (cold blue to warm orange). */
function rangeBar(d, week) {
  const all = (week || []).map(([, x]) => x).concat([d]);
  const min = Math.min(...all.map(x => x.lo)), max = Math.max(...all.map(x => x.hi)), span = Math.max(1, max - min);
  const from = (d.lo - min) / span * 100, to = (d.hi - min) / span * 100;
  return `<span class="range" aria-hidden="true"><i style="left:${from.toFixed(1)}%;right:${(100 - to).toFixed(1)}%;--from:${from.toFixed(1)};--to:${to.toFixed(1)}"></i></span>`;
}

/** The day's weather, after هواشهر: a card in the colours of the sky, the temperature large, the
 *  day's range on a bar, the chance of rain, and (today) how it feels, the humidity, the wind and the
 *  next hours on glass; then the air quality. */
function weatherBlock(w) {
  if (!w?.day) return '';
  const d = w.day, now = state.day === state.today;
  const stat = (ic, k, v, unit = '') => v ? `<div class="wx-stat"><span>${icon(ic)}${k}</span><b>${esc(v)}</b>${unit ? `<small>${unit}</small>` : ''}</div>` : '';
  let h = `<h3 class="wx-title">آب‌وهوا ـ ${esc(w.city)}</h3><div class="wx-card mood-${d.kind}">
    <div class="wx-hero"><div class="wx-main"><b class="wx-temp">${d.temp}</b>
      <span class="wx-words">${d.normal ? `هوای معمول این روز${d.rain ? `، در ${esc(d.rain)} سال‌ها بارشی` : ''}` : `${esc(d.words)}${d.rain ? `، احتمال بارش ${esc(d.rain)}` : ''}`}</span></div>${weatherIcon(d.icon, 72)}</div>
    <div class="wx-range"><span>کمینه <b>${d.low}</b></span>${rangeBar(d, w.week)}<span>بیشینه <b>${d.high}</b></span></div>`;
  if (now && w.now) h += `<div class="wx-stats">${stat('temperature', 'احساس', w.now.feels)}${stat('drop', 'رطوبت', w.now.humidity)}${stat('weather_squalls', 'باد', w.now.wind, 'کیلومتر بر ساعت')}</div>`;
  if (now && w.hours.length) h += `<div class="wx-hours">${w.hours.map((x, i) => `<div><span>${i ? x.hour : 'اکنون'}</span>${weatherIcon(x.icon, 28)}<b>${x.temp}</b></div>`).join('')}</div>`;
  h += '</div>';
  if (d.normal) h += `<p class="caption wx-note">پیش‌بینی این روز هنوز نیامده؛ این میانگین پنج سال گذشته است.</p>`;
  else if (now && w.stale) h += `<p class="caption wx-note">${esc(w.stale)}</p>`;
  if (now && w.aqi) h += airCard(w.aqi, w.city);
  return h;
}

/** The weather in one row, for the day card: the sky, the temperature, the range and the chance of
 *  rain, and today the air in its band's colour. A click opens the weather page. */
function weatherRow(w) {
  if (!w?.day) return '';
  const d = w.day, now = state.day === state.today, a = now ? w.aqi : null;
  const target = wide ? 'data-page="weather"' : 'data-open="weather"';
  return `<button class="wx-row" ${target} title="آب‌وهوای ${esc(w.city)} با جزئیات">
    ${weatherIcon(d.icon, 40)}<b class="wx-row-temp">${d.temp}</b>
    <span class="wx-row-text"><b>${esc(d.normal ? 'معمولاً در این روز' : d.words)}، ${esc(w.city)}</b><span><span class="deg">${d.high}</span> / <span class="deg">${d.low}</span>${d.rain && !d.normal ? `<span class="sep-bar">|</span>باران ${esc(d.rain)}` : ''}${now && w.stale ? `<span class="sep-bar">|</span>آفلاین` : ''}</span></span>
    ${a ? `<span class="aqi-pill lvl${a.level}" title="کیفیت هوا: ${esc(a.words)}"><i></i>هوا ${esc(a.value)}</span>` : ''}</button>`;
}

const AQI_BANDS = ['پاک', 'قابل قبول', 'حساس‌ها', 'ناسالم', 'بسیار ناسالم', 'خطرناک'];
const AQI_COLORS = ['#3fb950', '#d6a01d', '#f0883e', '#e5534b', '#a371f7', '#8b1a3a'];
/** The air quality, short and in lines: the index and its band on one line, a continuous bar of the
 *  six bands with a marker, what to do, and the next 24 hours as a curve (right to left, now first). */
function airCard(a, city) {
  return `<div class="aqi-card lvl${a.level}" role="group" aria-label="کیفیت هوای ${esc(city)}: ${esc(a.value)}، ${esc(a.words)}">
    <div class="aqi-head"><b class="aqi-n">${esc(a.value)}</b><span class="aqi-w">${esc(a.words)}</span><span class="caption aqi-city">هوای ${esc(city)}</span></div>
    <div class="aqi-bar" aria-hidden="true"><span class="aqi-mark" style="right:${(a.at * 100).toFixed(1)}%"></span></div>
    <div class="aqi-labels caption" aria-hidden="true">${AQI_BANDS.map((n, i) => `<span class="${i === a.level ? 'on' : ''}">${n}</span>`).join('')}</div>
    <p class="aqi-advice">${esc(a.advice)}</p>
    ${airCurve(a.hours || [])}
    <div class="caption aqi-src">منبع: ${esc(a.source)}</div></div>`;
}

/** The next hours' index as a line over a soft fill, coloured by band where it passes. */
function airCurve(hours) {
  if (hours.length < 6) return '';
  const W = 480, H = 64, v = hours.map(h => h[1]);
  const lo = Math.max(0, Math.min(...v) - 10), hi = Math.max(...v) + 10, span = Math.max(20, hi - lo);
  const x = i => W - i * W / (v.length - 1), y = a => H - 4 - (a - lo) / span * (H - 10);
  const pts = v.map((a, i) => `${x(i).toFixed(1)},${y(a).toFixed(1)}`).join(' ');
  // the line takes each band's colour between its limits
  const stops = [];
  [[0, 50], [51, 100], [101, 150], [151, 200], [201, 300], [301, 999]].forEach(([b0, b1], k) => {
    const top = Math.min(1, Math.max(0, y(b1) / H)), bottom = Math.min(1, Math.max(0, y(b0) / H));
    stops.push(`<stop offset="${top.toFixed(3)}" stop-color="${AQI_COLORS[k]}"/><stop offset="${bottom.toFixed(3)}" stop-color="${AQI_COLORS[k]}"/>`);
  });
  const id = 'aq' + Math.random().toString(36).slice(2, 7);
  const line100 = lo < 100 && hi > 100 ? `<line x1="0" x2="${W}" y1="${y(100).toFixed(1)}" y2="${y(100).toFixed(1)}" class="aqi-limit"/>` : '';
  const marks = [0, 6, 12, 18, v.length - 1];
  return `<div class="aqi-curve"><div class="caption">۲۴ ساعت آینده</div>
    <svg viewBox="0 0 ${W} ${H}" preserveAspectRatio="none" aria-hidden="true"><defs>
      <linearGradient id="${id}" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="0" y2="${H}">${stops.reverse().join('')}</linearGradient>
      <linearGradient id="${id}f" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="currentColor" stop-opacity=".28"/><stop offset="1" stop-color="currentColor" stop-opacity="0"/></linearGradient></defs>
      ${line100}<polygon points="${W},${H} ${pts} 0,${H}" fill="url(#${id}f)"/>
      <polyline points="${pts}" fill="none" stroke="url(#${id})" stroke-width="2.5" stroke-linejoin="round" vector-effect="non-scaling-stroke"/></svg>
    <div class="aqi-hours caption">${marks.map((m, k) => `<span>${k ? esc(hours[m][0]) : 'اکنون'}</span>`).join('')}</div></div>`;
}

/** The day's prayer times, in a grid; today's next one in the accent. */
function prayerGroup(p) {
  if (!p) return '';
  return `<div class="group"><h3>اوقات شرعی ـ ${esc(p.city)}</h3><div class="prayers">${p.rows.map(([n, t, next]) =>
    `<div class="${next ? 'next' : ''}"><span>${esc(n)}</span><b>${t}</b></div>`).join('')}</div></div>`;
}

function dayCard(d, w, p, noWeather) {
  let h = `<section class="card daycard"><div class="top"><h2 class="heading">${esc(d.weekday)}، ${esc(d.date)}</h2>
    <span class="rel ${d.today ? 'now' : ''}">${esc(d.relative)}</span></div>
    <div class="dates">${d.dates.map(x => esc(x[1])).join('  |  ')}</div>${noWeather ? '' : weatherRow(w)}<hr class="rule">`;
  const groups = d.groups.filter(g => g.items.length);
  if (!groups.some(g => g.title !== 'آسمان')) h += `<div class="empty">رویدادی برای این روز ثبت نشده است.</div>`;
  for (const g of groups) {
    if (g.title === 'آسمان') { h += prayerGroup(p); p = null; }
    h += `<div class="group">${g.title ? `<h3>${esc(g.title)}</h3>` : ''}<ul>${g.items.map(i =>
      i.phase != null ? `<li class="moon">${moon(i.phase)}${esc(i.text)}</li>`
        // the event the day is off for, among the day's other events
        : i.holiday ? `<li class="holiday">${esc(i.text)} <span class="hol-tag">تعطیل</span></li>` : `<li>${esc(i.text)}</li>`).join('')}</ul></div>`;
  }
  // only the calendars that are shown can be copied; with one, there is nothing to choose
  const m = state.settings.mask, cals = [[0, 'شمسی'], [1, 'میلادی'], [2, 'قمری']].filter(([i]) => m >> i & 1);
  if (!cals.length) cals.push([0, 'شمسی']);
  if (!cals.some(([i]) => i === state.copyCal)) state.copyCal = cals[0][0];
  const single = cals.length === 1;
  return h + prayerGroup(p) + `<hr class="rule"><div class="copy-row${single ? ' single' : ''}"><span class="muted copy-label">کپی تاریخ${single ? ` ${cals[0][1]}` : ''}</span>
    <div class="copy-tools">${single ? '' : segmented('copycal', cals, state.copyCal)}
    <button class="btn" data-copy="0">متنی</button><button class="btn" data-copy="1">عددی</button></div></div></section>`;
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
      ${state.week ? '' : `<div class="month-side">${monthList(m, 'in-pane') || emptyMonthList}</div>`}
      <div class="dayside">${dayCard(d, w, p)}${state.week ? '' : monthList(m, 'in-side')}</div>`;
  } else {
    // the clocks and the window's buttons; the month and its Gregorian and Hijri months; month or
    // week with the arrows and «امروز»; the days as tiles; the weather in its own box; the day
    const clocks = (state.clocks || []).length ? `<div class="mini-clocks">${miniClocks()}</div>` : '';
    main.innerHTML = `<div class="board-top">${clocks}${windowControls()}</div>
      <div class="board-head"><div class="board-title heading"><span>${esc(await title).replace(' تا ', ' تا</span> <span>')}</span></div>
        ${state.week ? '' : `<div class="sub">${esc(m.subtitle)}</div>`}</div>
      <div class="board-nav">${viewSwitch()}<span class="spacer"></span>
        <button class="btn round" data-go="-1" title="${unit} قبل" aria-label="${unit} قبل">${icon('chevron_right')}</button>
        <button class="btn" data-go="0">امروز</button>
        <button class="btn round" data-go="1" title="${unit} بعد" aria-label="${unit} بعد">${icon('chevron_left')}</button></div>
      ${body}${weatherRow(w).replace('class="wx-row"', 'class="wx-row boxed"')}${dayCard(d, w, p, true)}
      <div class="nav3 quick"><button class="btn" data-open="reminders">یادآور تازه</button><button class="btn" data-open="notes">یادداشت تازه</button><button class="btn" data-open="search">جست‌وجو</button></div>`;
    // a long week («۲۹ اسفند ۱۴۰۵ تا ۶ فروردین ۱۴۰۶») gets smaller, then takes two lines
    const bt = main.querySelector('.board-title');
    const over = () => bt.scrollWidth > bt.clientWidth + 1;
    if (bt && over()) { bt.classList.add('long'); if (over()) bt.classList.add('wrap'); }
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
      </div>
    ${w ? `<div class="hc-wxrow">${weatherIcon(w.icon, 32)}<b class="deg">${w.temp}</b><span>${esc(w.words)}</span>${state.aqi ? `<span class="aqi-pill lvl${state.aqi.level}"><i></i>هوا ${esc(state.aqi.value)}</span>` : ''}</div>` : ''}
    ${items.length ? `<hr class="rule"><ul class="hc-list">${items.map(([t, i]) =>
      `<li${i.holiday ? ' class="holiday"' : ''}>${i.phase != null ? moon(i.phase) : '<i></i>'}<span>${esc(i.text)}${i.holiday ? ' <span class="hol-tag">تعطیل</span>' : ''}</span></li>`).join('')}</ul>` : ''}</div>`;
}
