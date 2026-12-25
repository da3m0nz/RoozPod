// «پیش رو»: a week of releases and world events, by day, and the countdowns beside it.
// «جست‌وجو»: events in the next two years, and notes.
'use strict';

state.up = { start: 0, filter: 0 };
const UP_KINDS = ['همه', 'رویدادها', 'سینما', 'تلویزیون', 'بازی', 'موسیقی'];

pages.upcoming = async function (main) {
  const up = state.up;
  if (!up.start) up.start = state.today;
  const v = await invoke('upcoming', { start: up.start, filter: up.filter });
  let list = '';
  if (v.state === 0 || v.state === 1) {
    list = `<div class="card pad"><p class="muted">${v.state === 0
      ? 'تاریخ انتشار بازی‌ها، فیلم‌ها، سریال‌ها، و آلبوم‌ها، و رویدادهای فناوری، جشنواره‌ها، و مسابقات ورزشی اینجا نشان داده می‌شود. برای شروع، دسته‌های دلخواه را روشن کنید.'
      : 'این دسته در تنظیمات خاموش است.'}</p><button class="btn wide-btn tinted" data-page="settings">تنظیمات دنیای سرگرمی</button></div>`;
  } else if (v.state === 2 || v.state === 4) {
    list = `<p class="muted center">${v.state === 2 ? 'در حال دریافت فهرست…' : 'فهرست هنوز دریافت نشده است. اتصال اینترنت را بررسی کنید.'}</p>`;
  } else if (!v.days.length) {
    list = `<div class="card pad muted">در این هفته چیزی نیست. هفتهٔ بعد را ببینید.</div>`;
  } else {
    list = v.days.map(d => `<section class="card up-day">
      <div class="up-head"><b class="${d.today ? 'accent' : ''}">${esc(d.head)}</b><span class="muted">${esc(d.relative)}</span></div>
      ${d.kinds.map(k => `<div class="up-kind"><h3>${esc(k.label)}</h3>${k.items.map(it => `
        <div class="up-item"><span class="t" dir="auto" title="${esc(it.title)}">${esc(it.title)}</span>
          ${it.status ? `<span class="st ${it.postponed ? 'red' : 'muted'}">${esc(it.status)}</span>` : ''}
          <button class="btn plain-icon bell ${it.reminder ? 'on' : ''}" data-u="bell" data-j="${d.day}" data-t="${esc(it.title)}"
            title="${it.reminder ? 'یادآور گذاشته شده. برداشتن' : 'یادآور برای این روز'}">${icon('alert', it.reminder)}</button></div>`).join('')}</div>`).join('')}
    </section>`).join('');
  }
  const side = await upSide(v);
  main.innerHTML = `<div class="up">
    <section class="up-main">
      <div class="month-head"><div class="heading">${esc(v.title)}</div><span class="spacer"></span>
        <div class="arrows"><button class="btn round" data-u="prev" title="هفتهٔ قبل" aria-label="هفتهٔ قبل">${icon('chevron_right')}</button>
        <button class="btn" data-u="today">امروز</button>
        <button class="btn round" data-u="next" title="هفتهٔ بعد" aria-label="هفتهٔ بعد">${icon('chevron_left')}</button></div></div>
      <div class="filter">${segmented('kind', UP_KINDS.map((k, i) => [i, k]), up.filter)}</div>
      ${list}
    </section>
    <aside class="up-side">${side}</aside></div>`;
  main.querySelector('[data-seg=kind]').addEventListener('pick', e => { up.filter = e.detail; refresh(); });
  main.onclick = async e => {
    const b = e.target.closest('[data-u]');
    if (!b) return;
    e.stopPropagation();
    if (b.dataset.u === 'prev') { up.start -= 7; render(); }
    else if (b.dataset.u === 'next') { up.start += 7; render(); }
    else if (b.dataset.u === 'today') { up.start = state.today; render(); }
    else if (b.dataset.u === 'bell') { await invoke('quick_reminder', { day: Number(b.dataset.j), title: b.dataset.t }); refresh(); }
    else if (b.dataset.u === 'edit') { up.editing = !up.editing; refresh(); }
    else if (b.dataset.u === 'pick') {
      const k = b.dataset.k, list = state.settings.countdowns || [];
      await saveSettings({ countdowns: list.includes(k) ? list.filter(x => x !== k) : [...list, k] });
      refresh();
    }
    else if (b.dataset.u === 'unmark') { await invoke('toggle_countdown', { index: Number(b.dataset.i) }); refresh(); }
    else if (b.dataset.u === 'add') {
      const title = main.querySelector('#cd-title').value;
      try { await invoke('add_countdown', { day: up.cdDay, title }); refresh(); }
      catch (err) { main.querySelector('#cd-error').textContent = err; }
    }
  };
  if (up.editing) {
    up.cdDay = up.cdDay || state.today;
    datePicker(main.querySelector('#cd-date'), up.cdDay, j => { up.cdDay = j; });
    main.querySelector('#cd-title').addEventListener('keydown', e => { if (e.key === 'Enter') main.querySelector('[data-u=add]').click(); });
  }
};

state.query = '';
const SEARCH_IDEAS = ['یلدا', 'نوروز', 'چهارشنبه‌سوری', 'کریسمس', 'ولنتاین', 'روز مادر', 'روز پدر'];
const recentSearches = () => { try { return JSON.parse(localStorage.getItem('recent-searches') || '[]'); } catch (_) { return []; } };
function rememberSearch(q) {
  q = q.trim();
  if (q.length < 2) return;
  localStorage.setItem('recent-searches', JSON.stringify([q, ...recentSearches().filter(x => x !== q)].slice(0, 6)));
}

/** The side column of «پیش رو»: the countdowns (or their editor) and the week's weather. */
async function upSide(v) {
  const up = state.up;
  let h = `<div class="side-head"><h2 class="section">شمارش معکوس</h2>
    <button class="btn plain-icon ${up.editing ? 'on' : ''}" data-u="edit" title="${up.editing ? 'تمام' : 'انتخاب رویدادها'}" aria-label="انتخاب رویدادها">${icon(up.editing ? 'checkmark' : 'edit')}</button></div>`;
  if (up.editing) {
    const o = await invoke('countdown_options');
    h += `<div class="card pad cd-edit">
      <p class="muted small">رویدادهایی را که می‌خواهید روزهای ماندهٔ آن‌ها را ببینید انتخاب کنید.</p>
      <div class="pills">${o.events.map(([k, name, on]) => `<button class="pill ${on ? 'on' : ''}" data-u="pick" data-k="${k}" aria-pressed="${on}">${on ? icon('checkmark') : ''}${esc(name)}</button>`).join('')}</div>
      ${o.custom.length ? `<h3>رویدادهای شما</h3><div class="rows">${o.custom.map(([i, t]) => `<div class="item"><span class="text" dir="auto">${esc(t)}</span>
        <button class="btn plain-icon" data-u="unmark" data-i="${i}" title="برداشتن از شمارش معکوس" aria-label="برداشتن">${icon('dismiss')}</button></div>`).join('')}</div>` : ''}
      <h3>افزودن رویداد دلخواه</h3>
      <input class="field" id="cd-title" dir="auto" placeholder="نام رویداد، مثلاً تولد غزل" maxlength="117">
      <div id="cd-date"></div>
      <button class="btn tinted wide-btn" data-u="add">${icon('add')}افزودن به شمارش معکوس</button>
      <p class="error" id="cd-error"></p>
      <p class="muted small">رویداد دلخواه هر سال تکرار می‌شود و در یادآورها هم هست.</p></div>`;
  } else if (v.countdowns.length) {
    h += `<div class="card rows">${v.countdowns.map(c => `
      <div class="item cd"><span class="text" dir="auto">${esc(c.name)}</span><b class="${c.day - state.today <= 1 ? 'accent' : 'muted'}">${esc(c.left)}</b></div>`).join('')}</div>`;
  } else {
    h += `<div class="card pad muted">رویدادی انتخاب نشده است. با دکمهٔ ویرایش رویدادها را انتخاب کنید.</div>`;
  }
  if (state.settings.weather) {
    const w = await invoke('weather', { day: state.today }).catch(() => null);
    if (w?.week?.length) {
      h += `<h2 class="section">پیش‌بینی آب‌وهوا ـ ${esc(w.city)}</h2><div class="card wx-days">${w.week.map(([j, d], i) => `
        <div class="wx-day" title="${esc(d.words)}${d.rain ? `، احتمال بارش ${esc(d.rain)}` : ''}"><span class="n">${i === 0 ? 'امروز' : WEEKDAYS[(j + 2) % 7]}</span>${weatherIcon(d.icon, 30)}
          <span class="p">${d.rain && parseInt(latin(d.rain)) >= 20 ? esc(d.rain) : ''}</span>
          <span class="t"><span class="lo">${d.low}</span>${rangeBar(d, w.week)}<b>${d.high}</b></span></div>`).join('')}</div>`;
    }
  }
  return h;
}

pages.search = async function (main) {
  main.innerHTML = `<div class="narrow search-page">
    <label class="search-well">${icon('search')}<input id="q" dir="auto" placeholder="رویداد، یادآور یا یادداشت" value="${esc(state.query)}" aria-label="جست‌وجو">
      <button class="btn plain-icon" data-s="clear" title="پاک کردن" aria-label="پاک کردن" ${state.query ? '' : 'hidden'}>${icon('dismiss')}</button></label>
    <div id="results"></div></div>`;
  const q = main.querySelector('#q'), out = main.querySelector('#results'), clear = main.querySelector('[data-s=clear]');
  const ideas = (title, list) => list.length ? `<h2 class="section">${title}</h2><div class="ideas">${list.map(x => `<button class="pill" data-q="${esc(x)}">${esc(x)}</button>`).join('')}</div>` : '';
  const show = async () => {
    state.query = q.value;
    clear.hidden = !q.value;
    if (!q.value.trim()) {
      const soon = await invoke('soon');
      out.innerHTML = `<p class="muted search-hint">رویدادهای دو سال آینده، یادآورهای شما و یادداشت‌ها را پیدا می‌کند.</p>${ideas('جست‌وجوهای اخیر', recentSearches())}${ideas('پیشنهاد', SEARCH_IDEAS)}
        ${soon.length ? `<h2 class="section">تعطیلات و یادآورهای پیش رو</h2><div class="card rows">${soon.map(f => `
          <button class="item hit" data-day="${f.day}"><span class="hit-icon ${f.reminder ? '' : 'red'}">${icon(f.reminder ? 'alert' : 'calendar_rtl', true)}</span>
            <div class="text"><div class="t" dir="auto">${esc(f.title)}</div><div class="when">${esc(f.date)}</div></div><span class="accent small-text">${esc(f.relative)}</span></button>`).join('')}</div>` : ''}`;
      return;
    }
    const r = await invoke('search', { query: q.value });
    if (q.value !== state.query) return;   // typed on meanwhile
    const head = (title, n) => `<h2 class="section">${title} <span class="count">${fa(n)}</span></h2>`;
    let h = '';
    if (r.reminders.length) h += head('یادآورهای شما', r.reminders.length) + `<div class="card rows">${r.reminders.map(x => `
      <button class="item hit" data-open-reminders><span class="hit-icon">${icon('alert', true)}</span><div class="text"><div class="t" dir="auto">${esc(x.title)}</div><div class="when">${esc(x.when)}</div></div>${icon('chevron_left')}</button>`).join('')}</div>`;
    if (r.events.length) h += head('رویدادها', r.events.length) + `<div class="card rows">${r.events.slice(0, 40).map(f => `
      <div class="item hit"><div class="text"><div class="t" dir="auto">${esc(f.title)}</div><div class="when">${esc(f.date)} ـ <span class="accent">${esc(f.relative)}</span></div></div>
        <button class="btn plain-icon bell ${f.reminder ? 'on' : ''}" data-bell="${f.day}" data-t="${esc(f.title)}" title="${f.reminder ? 'یادآور گذاشته شده. برداشتن' : 'افزودن به یادآورها'}" aria-label="${f.reminder ? 'برداشتن یادآور' : 'افزودن به یادآورها'}">${icon('alert', f.reminder)}</button></div>`).join('')}</div>`
      + (r.events.length > 40 ? `<p class="muted center small-text">${fa(r.events.length - 40)} نتیجهٔ دیگر. عبارت دقیق‌تری بنویسید.</p>` : '');
    if (r.notes.length) h += head('یادداشت‌ها', r.notes.length) + `<div class="card rows">${r.notes.map(([i, t]) => `
      <button class="item hit" data-note="${i}"><span class="hit-icon">${icon('note')}</span><span class="text" dir="auto">${esc(t)}</span>${icon('chevron_left')}</button>`).join('')}</div>`;
    if (!h) h = `<div class="card pad muted center">${esc(r.message || 'چیزی پیدا نشد.')}</div>`;
    out.innerHTML = h;
  };
  q.addEventListener('input', () => { clearTimeout(q.t); q.t = setTimeout(show, 120); clearTimeout(q.r); q.r = setTimeout(() => rememberSearch(q.value), 1500); });
  main.onclick = async e => {
    const t = e.target.closest('[data-q],[data-s=clear],[data-bell],[data-note],[data-open-reminders]');
    if (!t) return;
    e.stopPropagation();
    e.preventDefault();
    if (t.dataset.q) { q.value = t.dataset.q; rememberSearch(t.dataset.q); show(); }
    else if (t.dataset.s === 'clear') { q.value = ''; show(); q.focus(); }
    else if (t.dataset.bell) { await invoke('quick_reminder', { day: Number(t.dataset.bell), title: t.dataset.t }); rememberSearch(q.value); show(); }
    else if (t.dataset.note) { const i = Number(t.dataset.note); Object.assign(state.note, { index: null, fresh: true }); open('notes').then(() => document.querySelector(`[data-n=open][data-i="${i}"]`)?.click()); }
    else if ('openReminders' in t.dataset) open('reminders');
  };
  await show();
  q.focus();
};
