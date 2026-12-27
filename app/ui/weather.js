// The weather page (full window): one city in detail, and a column of cities to switch between.
// Your own city comes first; more can be added from the city list and removed again.
'use strict';

/** Which city the page shows (an index into the city list), and the add-a-city search. */
const wxPage = { city: -1, adding: false, query: '' };

pages.weather = async function (main) {
  const s = state.settings;
  if (!s.weather) {
    main.innerHTML = `<div class="page-head"><h1 class="heading">آب‌وهوا</h1></div>
      <div class="card empty-card"><p>آب‌وهوا خاموش است.</p><button class="btn prominent" data-wx="on">روشن کردن آب‌وهوا</button></div>`;
    main.onclick = e => { if (e.target.closest('[data-wx=on]')) saveSettings({ weather: true }); };
    return;
  }
  const names = state.cityNames || (state.cityNames = await invoke('cities'));
  const list = cityOrder(s);
  if (!list.includes(wxPage.city)) wxPage.city = s.city;
  const views = await Promise.all(list.map(c => invoke('weather_city', { city: c }).catch(() => null)));
  const w = views[list.indexOf(wxPage.city)];

  const cityRow = (c, v) => {
    const on = c === wxPage.city, mine = c === s.city;
    return `<div class="wx-city ${on ? 'on' : ''}" data-city="${c}"><button class="wx-city-pick" data-wx="pick" data-i="${c}" aria-pressed="${on}" aria-keyshortcuts="Alt+ArrowUp Alt+ArrowDown">
        <span class="wx-city-name"><b>${esc(names[c][0])}</b>${mine ? '<small>شهر من</small>' : ''}</span>
        <span class="wx-city-sub">${v?.today ? `${esc(v.today.words)}${v.aqi ? ` · هوا ${esc(v.aqi.value)}` : ''}` : 'در حال دریافت…'}</span>
        ${v?.today ? `<b class="wx-city-temp deg">${v.today.temp}</b>` : ''}</button>
      ${mine ? '' : `<button class="wx-city-x" data-wx="remove" data-i="${c}" title="برداشتن ${esc(names[c][0])}" aria-label="برداشتن ${esc(names[c][0])}">${icon('dismiss')}</button>`}</div>`;
  };
  const adding = wxPage.adding ? `<div class="wx-add-box"><label class="search-well">${icon('search')}<input id="wx-q" dir="auto" placeholder="نام شهر" value="${esc(wxPage.query)}" aria-label="جست‌وجوی شهر"></label>
      <div class="wx-add-list" id="wx-add-list">${addRows(names, list)}</div></div>` : '';
  const column = `<aside class="wx-cities" aria-label="شهرها"><h2 class="section">شهرها</h2>
    <div class="wx-city-list">${list.map((c, i) => cityRow(c, views[i])).join('')}</div>
    ${list.length > 1 ? '<p class="caption wx-order-hint">برای جابه‌جایی، شهر را بکشید.</p>' : ''}
    ${wxPage.adding ? adding : `<button class="wx-add" data-wx="add">${icon('add')}افزودن شهر</button>`}</aside>`;

  main.innerHTML = `<div class="wx-page">${w?.today ? detail(w) : `<div class="wx-detail"><div class="page-head"><h1 class="heading">${esc(names[wxPage.city][0])}</h1></div>
      <div class="card empty-card"><p class="muted">آب‌وهوای این شهر در حال دریافت است. اگر طول کشید، اتصال اینترنت را بررسی کنید.</p></div></div>`}${column}</div>`;
  if (w?.today) heroSkyMount(wxPage.city);

  const q = main.querySelector('#wx-q');
  if (q) {
    q.focus();
    q.setSelectionRange(q.value.length, q.value.length);
    q.addEventListener('input', () => { wxPage.query = q.value; main.querySelector('#wx-add-list').innerHTML = addRows(names, list); });
    q.addEventListener('keydown', e => { if (e.key === 'Escape') { e.stopPropagation(); wxPage.adding = false; refresh(); } });
  }
  cityDrag(main, list);
  main.onclick = async e => {
    const b = e.target.closest('[data-wx]');
    if (!b) return;
    const i = Number(b.dataset.i);
    if (b.dataset.wx === 'pick') { wxPage.city = i; refresh(); }
    else if (b.dataset.wx === 'add') { wxPage.adding = true; wxPage.query = ''; refresh(); }
    else if (b.dataset.wx === 'cancel') { wxPage.adding = false; refresh(); }
    else if (b.dataset.wx === 'new') {
      wxPage.adding = false; wxPage.city = i;
      await saveSettings({ weather_cities: [...cityOrder(s).filter(c => c !== i), i] });
    }
    else if (b.dataset.wx === 'remove') {
      if (wxPage.city === i) wxPage.city = s.city;
      await saveSettings({ weather_cities: (s.weather_cities || []).filter(c => c !== i) });
    }
  };
};

/** The weather page's cities in the order chosen: your city first until it is moved. */
function cityOrder(s) {
  const saved = [...new Set(s.weather_cities || [])];
  return saved.includes(s.city) ? saved : [s.city, ...saved];
}

/** Drag a city up or down the list, or move the focused one with Alt and the arrow keys. */
function cityDrag(main, list) {
  const box = main.querySelector('.wx-city-list');
  if (!box || list.length < 2) return;
  const save = order => saveSettings({ weather_cities: order });
  box.addEventListener('keydown', e => {
    const row = e.target.closest('.wx-city');
    if (!row || !e.altKey || !['ArrowUp', 'ArrowDown'].includes(e.key)) return;
    e.preventDefault();
    const from = list.indexOf(Number(row.dataset.city)), to = from + (e.key === 'ArrowUp' ? -1 : 1);
    if (to < 0 || to >= list.length) return;
    const order = [...list]; order.splice(to, 0, order.splice(from, 1)[0]);
    const c = list[from];
    save(order).then(() => main.querySelector(`.wx-city[data-city="${c}"] .wx-city-pick`)?.focus());
  });
  box.addEventListener('pointerdown', e => {
    const row = e.target.closest('.wx-city');
    if (!row || e.button !== 0 || e.target.closest('.wx-city-x')) return;
    const rows = [...box.children], from = rows.indexOf(row);
    const tops = rows.map(r => r.offsetTop), step = rows.length > 1 ? tops[1] - tops[0] : row.offsetHeight;
    const y0 = e.clientY;
    let dragging = false, to = from;
    const move = ev => {
      const dy = ev.clientY - y0;
      if (!dragging) {
        if (Math.abs(dy) < 6) return;
        dragging = true; state.dragging = true;
        try { row.setPointerCapture(e.pointerId); } catch (_) {}
        box.classList.add('sorting');
        row.classList.add('dragging');
      }
      // keep the card inside the list
      const lo = tops[0] - tops[from], hi = tops[rows.length - 1] - tops[from];
      const d = Math.max(lo, Math.min(hi, dy));
      row.style.transform = `translateY(${d}px)`;
      to = Math.max(0, Math.min(rows.length - 1, from + Math.round(d / step)));
      rows.forEach((r, i) => {
        if (r === row) return;
        const shift = from < to && i > from && i <= to ? -step : from > to && i < from && i >= to ? step : 0;
        r.style.transform = shift ? `translateY(${shift}px)` : '';
      });
    };
    const up = () => {
      removeEventListener('pointermove', move);
      removeEventListener('pointerup', up);
      removeEventListener('pointercancel', up);
      if (!dragging) return;
      state.dragging = false;
      const later = state.refreshAfter; state.refreshAfter = false;
      // the click that ends a drag does not pick the city
      addEventListener('click', ev => { ev.stopPropagation(); ev.preventDefault(); }, { capture: true, once: true });
      setTimeout(() => box.classList.remove('sorting'), 0);
      if (to === from) { rows.forEach(r => { r.style.transform = ''; }); row.classList.remove('dragging'); if (later) refresh(); return; }
      const order = [...list]; order.splice(to, 0, order.splice(from, 1)[0]);
      save(order);
    };
    addEventListener('pointermove', move);
    addEventListener('pointerup', up);
    addEventListener('pointercancel', up);
  });
}

/** Cities to add: those matching the search, without the ones already listed. */
function addRows(names, list) {
  const q = wxPage.query.trim().toLowerCase();
  const rows = [];
  names.forEach(([f, e], i) => { if (!list.includes(i) && (!q || f.includes(q) || e.toLowerCase().includes(q))) rows.push(i); });
  return rows.slice(0, 40).map(i => `<button class="wx-add-row" data-wx="new" data-i="${i}">${esc(names[i][0])}<span class="muted" dir="ltr">${esc(names[i][1])}</span></button>`).join('')
    + `<button class="wx-add-row cancel" data-wx="cancel">انصراف</button>`;
}

/** One city: the sky large, how it feels, the hours, the air and the week. */
function detail(w) {
  const d = w.today, n = w.now || {};
  const stat = (ic, k, v, unit = '') => `<div class="card wx-tile">${icon(ic)}<span class="k">${k}</span><b>${v ? esc(v) : '—'}${v && unit ? ` <small>${unit}</small>` : ''}</b></div>`;
  const updated = w.updated < 2 ? 'همین الان' : `${fa(w.updated)} دقیقه پیش`;
  return `<div class="wx-detail">
    <section class="wx-hero-card live-sky mood-${d.kind}">
      ${weatherIcon(d.icon, 120)}
      <div class="wx-hero-main"><b class="wx-hero-temp deg">${d.temp}</b><i class="wx-hero-rule" aria-hidden="true"></i>
        <div class="wx-hero-lines"><h1>${esc(w.city)}</h1><span>${esc(d.words)}</span>${n.feels ? `<span>احساس <b class="deg">${n.feels}</b></span>` : ''}</div></div>
      <div class="wx-hero-side"><span>بیشینه <b class="deg">${d.high}</b></span><span>کمینه <b class="deg">${d.low}</b></span>${d.rain ? `<span>بارش <b>${esc(d.rain)}</b></span>` : ''}</div>
    </section>
    <div class="wx-tiles">${stat('temperature', 'احساس', n.feels)}${stat('drop', 'رطوبت', n.humidity)}${stat('weather_squalls', 'باد', n.wind, 'کیلومتر بر ساعت')}${stat('weather_sunny', 'احتمال بارش', d.rain)}</div>
    ${w.day_hours?.length ? `<div class="card wx-strip">${w.day_hours.map((x, i) => `<div><span>${i ? x.hour : 'اکنون'}</span>${weatherIcon(x.icon, 30)}<b class="deg">${x.temp}</b></div>`).join('')}</div>` : ''}
    <div class="wx-two">
      ${w.aqi ? airCard(w.aqi, w.city) : '<div class="card empty-card"><p class="muted">کیفیت هوای این شهر در دسترس نیست.</p></div>'}
      ${w.week?.length ? `<div class="card wx-days">${w.week.map(([j, x], i) => `
        <div class="wx-day" title="${esc(x.words)}${x.rain ? `، احتمال بارش ${esc(x.rain)}` : ''}"><span class="n">${i === 0 ? 'امروز' : WEEKDAYS[(j + 2) % 7]}</span>${weatherIcon(x.icon, 30)}
          <span class="p">${x.rain && parseInt(latin(x.rain)) >= 20 ? esc(x.rain) : ''}</span>
          <span class="t"><span class="lo">${x.low}</span>${rangeBar(x, w.week)}<b>${x.high}</b></span></div>`).join('')}</div>` : ''}
    </div>
    <p class="caption wx-credit">داده‌ها: Open-Meteo${w.aqi?.source?.includes('WAQI') ? ' و WAQI' : ''} · ${w.stale ? esc(w.stale) : `به‌روز شده ${updated}`}</p></div>`;
}
