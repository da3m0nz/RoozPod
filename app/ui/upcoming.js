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
  const side = v.countdowns.length ? `<h2 class="section">شمارش معکوس</h2><div class="card rows">${v.countdowns.map(c => `
    <div class="item cd"><span class="text">${esc(c.name)}</span><b class="${c.day - state.today <= 1 ? 'accent' : 'muted'}">${esc(c.left)}</b></div>`).join('')}</div>` : '';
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
  };
};

state.query = '';
pages.search = async function (main) {
  main.innerHTML = `<div class="narrow"><label class="search-well">${icon('search')}<input id="q" dir="auto" placeholder="نام رویداد" value="${esc(state.query)}" aria-label="جست‌وجو"></label><div id="results"></div></div>`;
  const q = main.querySelector('#q'), out = main.querySelector('#results');
  const show = async () => {
    state.query = q.value;
    if (!q.value.trim()) {
      out.innerHTML = `<div class="empty-state"><div class="heading">رویدادهای دو سال آینده را پیدا کنید</div><p class="muted">مثلاً یلدا، نوروز یا روز مهندس</p></div>`;
      return;
    }
    const r = await invoke('search', { query: q.value });
    if (q.value !== state.query) return;   // typed on meanwhile
    let h = '';
    if (r.notes.length) h += `<h2 class="section">یادداشت‌ها</h2><div class="card rows">${r.notes.map(([i, t]) => `<button class="item nav" data-note="${i}"><span class="text" dir="auto">${esc(t)}</span>${icon('chevron_left')}</button>`).join('')}</div>`;
    if (r.events.length) {
      if (r.notes.length) h += `<h2 class="section">رویدادها</h2>`;
      h += `<div class="card rows">${r.events.slice(0, 30).map(f => `<div class="item"><div class="text"><div class="t" dir="auto">${esc(f.title)}</div><div class="when">${esc(f.date)}</div></div><span class="accent small-text">${esc(f.relative)}</span></div>`).join('')}</div>`;
      if (r.events.length > 30) h += `<p class="muted center small-text">${fa(r.events.length - 30)} نتیجهٔ دیگر. عبارت دقیق‌تری بنویسید</p>`;
    } else if (!r.notes.length) h += `<p class="muted center">${esc(r.message || 'رویدادی پیدا نشد.')}</p>`;
    out.innerHTML = h;
  };
  q.addEventListener('input', () => { clearTimeout(q.t); q.t = setTimeout(show, 120); });
  out.addEventListener('click', e => {
    const b = e.target.closest('[data-note]');
    if (b) { const rows = Number(b.dataset.note); state.note.index = null; open('notes').then(() => document.querySelector(`[data-n=edit][data-i="${rows}"]`)?.click()); }
  });
  await show();
  q.focus();
};
