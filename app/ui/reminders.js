// «یادآور»: a new reminder on one side, the saved ones beside it.
'use strict';

const REPEAT_ORDER = [0, 3, 4, 1, 2];   // as offered: once, daily, weekly, monthly, yearly (stored values)
const REPEAT_NAMES = { 0: 'یک‌بار', 3: 'هر روز', 4: 'هر هفته', 1: 'هر ماه', 2: 'هر سال' };
const LEAD_NAMES = ['سر وقت', '۱ ساعت قبل', '۱ روز قبل'];

// ---------- shared form pieces ----------

function segmented(name, options, selected) {
  return `<div class="segment" role="radiogroup" data-seg="${name}">${options.map(([v, l]) =>
    `<button role="radio" aria-checked="${v === selected}" class="${v === selected ? 'on' : ''}" data-v="${v}">${l}</button>`).join('')}</div>`;
}
document.addEventListener('click', e => {
  const b = e.target.closest('[data-seg] button');
  if (!b) return;
  const seg = b.parentElement;
  for (const o of seg.children) { o.classList.toggle('on', o === b); o.setAttribute('aria-checked', o === b); }
  seg.dispatchEvent(new CustomEvent('pick', { detail: Number(b.dataset.v), bubbles: true }));
});

/** A date as three lists (day, month, year) in a calendar; calls back with the new day. */
async function datePicker(el, day, onChange, cal = 0) {
  const p = await invoke('ymd', { day, cal });
  const years = [];
  for (let y = p.y - 60; y <= p.y + 60; y++) years.push(y);
  el.classList.add('datepick');
  el.innerHTML = `<select aria-label="روز">${[...Array(p.days)].map((_, i) => `<option value="${i + 1}" ${i + 1 === p.d ? 'selected' : ''}>${fa(i + 1)}</option>`).join('')}</select>
    <select aria-label="ماه">${p.months.map((m, i) => `<option value="${i + 1}" ${i + 1 === p.m ? 'selected' : ''}>${m}</option>`).join('')}</select>
    <select aria-label="سال">${years.map(y => `<option value="${y}" ${y === p.y ? 'selected' : ''}>${fa(y)}</option>`).join('')}</select>`;
  const [d, m, y] = el.querySelectorAll('select');
  const changed = async () => {
    const j = await invoke('from_ymd', { y: Number(y.value), m: Number(m.value), d: Number(d.value), cal });
    if (!j) return;
    onChange(j);
    datePicker(el, j, onChange, cal);   // the month's length may have changed
  };
  for (const s of [d, m, y]) s.addEventListener('change', changed);
}

/** Hours and minutes (in fives) as two lists. */
function timePicker(minute) {
  const h = Math.floor(minute / 60), m = minute % 60;
  return `<span class="timepick" dir="ltr"><select data-time="h" aria-label="ساعت">${[...Array(24)].map((_, i) => `<option value="${i}" ${i === h ? 'selected' : ''}>${fa(String(i).padStart(2, '0'))}</option>`).join('')}</select>
    <b>:</b><select data-time="m" aria-label="دقیقه">${[...Array(12)].map((_, i) => `<option value="${i * 5}" ${i * 5 === m - m % 5 ? 'selected' : ''}>${fa(String(i * 5).padStart(2, '0'))}</option>`).join('')}</select></span>`;
}

function feedback(el, text, bad) {
  el.textContent = text;
  el.className = 'feedback ' + (bad ? 'red' : 'ok');
  clearTimeout(el.t);
  el.t = setTimeout(() => { el.textContent = ''; }, 5000);
}

// ---------- the page ----------

state.draft = { day: 0, minute: 540, repeat: 0, lead: 0, title: '', note: '' };

pages.reminders = async function (main) {
  const dr = state.draft;
  if (!dr.day) dr.day = state.today;
  const past = r => r.next < state.today;
  const rows = (await invoke('reminders')).sort((a, b) => past(a) - past(b) || a.next - b.next);
  const left = r => { const n = r.next - state.today; return n < 0 ? 'گذشته' : n === 0 ? 'امروز' : n === 1 ? 'فردا' : `${fa(n)} روز دیگر`; };
  const first = rows.find(r => r.next >= state.today);
  main.innerHTML = `<div class="page-head"><h1 class="heading">یادآورها</h1>
    <span class="muted">${rows.length ? `${fa(rows.length)} یادآور${first ? ` ـ بعدی: <b dir="auto">${esc(first.title)}</b>، ${left(first)}` : ''}` : ''}</span></div>
    <div class="two even">
    <section class="form">
      <div class="label-row"><span class="label">یادآور تازه ـ تاریخ</span><button class="link" data-r="today">امروز</button></div>
      <div class="card pad" id="r-date"></div>
      <div class="card rows">
        <label class="row"><span>عنوان</span><input id="r-title" dir="auto" maxlength="117" placeholder="مثلاً تمدید بیمه" value="${esc(dr.title)}"></label>
        <label class="row"><span>توضیح</span><input id="r-note" dir="auto" maxlength="119" placeholder="اختیاری، مثلاً شمارهٔ بیمه‌نامه" value="${esc(dr.note)}"></label>
        <div class="row"><span>ساعت</span>${timePicker(dr.minute)}</div>
        <div class="row"><span>تکرار</span>${segmented('repeat', REPEAT_ORDER.map(v => [v, REPEAT_NAMES[v]]), dr.repeat)}</div>
        <div class="row"><span>هشدار</span>${segmented('lead', LEAD_NAMES.map((l, i) => [i, l]), dr.lead)}</div>
      </div>
      <button class="btn prominent wide-btn" data-r="add">افزودن یادآور</button>
      <div class="feedback" id="r-feedback" role="status"></div>
    </section>
    <section class="list">
      <div class="label-row"><span class="label">یادآورهای ذخیره‌شده</span></div>
      ${rows.length ? `<div class="card rows">${rows.map(r => `
        <div class="item">
          <div class="text"><div class="title" dir="auto">${esc(r.title)}${left(r) ? `<span class="badge ${past(r) ? '' : r.next - state.today <= 1 ? 'soon' : ''}">${left(r)}</span>` : ''}</div><div class="when">${esc(r.when)}</div>${r.note ? `<div class="note" dir="auto">${esc(r.note)}</div>` : ''}</div>
          <div class="actions">
            <button class="btn plain-icon ${r.countdown ? 'on' : ''}" data-r="countdown" data-i="${r.index}" title="${r.countdown ? 'در شمارش معکوس. برداشتن' : 'افزودن به شمارش معکوس'}">${icon('clock', r.countdown)}</button>
            <button class="btn plain-icon" data-r="calendar" data-i="${r.index}" title="افزودن به تقویم">${icon('calendar_rtl')}</button>
            <button class="btn plain-icon danger" data-r="delete" data-i="${r.index}" title="حذف یادآور">${icon('delete')}</button>
          </div>
        </div>`).join('')}</div>`
      : `<div class="card pad muted">هنوز یادآوری ندارید. عنوان و ساعت را بنویسید و «افزودن یادآور» را بزنید.</div>`}
      <div class="pair">${rows.length ? `<button class="btn" data-r="export">ذخیرهٔ پشتیبان در فایل</button>` : '<span></span>'}<button class="btn" data-r="import">بازیابی از فایل</button></div>
    </section></div>`;

  datePicker(main.querySelector('#r-date'), dr.day, j => { dr.day = j; });
  main.querySelector('#r-title').addEventListener('input', e => { dr.title = e.target.value; });
  main.querySelector('#r-note').addEventListener('input', e => { dr.note = e.target.value; });
  for (const s of main.querySelectorAll('[data-time]')) s.addEventListener('change', () => {
    const [h, m] = main.querySelectorAll('[data-time]');
    dr.minute = Number(h.value) * 60 + Number(m.value);
  });
  main.querySelector('[data-seg=repeat]').addEventListener('pick', e => { dr.repeat = e.detail; });
  main.querySelector('[data-seg=lead]').addEventListener('pick', e => { dr.lead = e.detail; });
  main.querySelector('#r-title').addEventListener('keydown', e => { if (e.key === 'Enter') main.querySelector('[data-r=add]').click(); });

  const fb = main.querySelector('#r-feedback');
  main.onclick = async e => {
    const b = e.target.closest('[data-r]');
    if (!b) return;
    const i = Number(b.dataset.i);
    switch (b.dataset.r) {
      case 'today': dr.day = state.today; datePicker(main.querySelector('#r-date'), dr.day, j => { dr.day = j; }); break;
      case 'add':
        try {
          await invoke('add_reminder', { day: dr.day, minute: dr.minute, repeat: dr.repeat, lead: dr.lead, title: dr.title, note: dr.note });
          Object.assign(dr, { title: '', note: '' });
          await refresh();
          feedback(document.getElementById('r-feedback'), 'یادآور ذخیره شد.');
        } catch (err) { feedback(fb, err, true); }
        break;
      case 'delete':
        // the first press asks, the second deletes
        if (!b.classList.contains('confirm')) { b.classList.add('confirm'); b.innerHTML = 'حذف؟'; setTimeout(() => b.isConnected && refresh(), 4000); return; }
        await invoke('delete_reminder', { index: i }); refresh(); break;
      case 'countdown': await invoke('toggle_countdown', { index: i }); refresh(); break;
      case 'calendar':
        try { await invoke('reminder_to_calendar', { index: i }); feedback(fb, 'یادآور به تقویم فرستاده شد.'); } catch (err) { feedback(fb, 'باز کردن تقویم انجام نشد.', true); }
        break;
      case 'export': if (await invoke('export_reminders')) feedback(fb, 'پشتیبان ذخیره شد.'); break;
      case 'import':
        try {
          const n = await invoke('import_reminders');
          if (n != null) { await refresh(); feedback(document.getElementById('r-feedback'), n ? `${fa(n)} یادآور اضافه شد.` : 'یادآور تازه‌ای در فایل نبود.'); }
        } catch (err) { feedback(fb, err, true); }
        break;
    }
  };
};
