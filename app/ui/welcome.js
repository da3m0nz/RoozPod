// The first start: a short setup in the small window (as in RoozPod 1).
// Shown after every install and update. It asks for every setting once: welcome → appearance → your city → clocks →
// calendar and events → «پیش رو» → daily wallpaper → prayer times → a few choices. «رد شدن» ends it at any step; everything here is also in the settings.
'use strict';

state.onb = { step: 0, query: '', clock: -1 };
const ONB_STEPS = 9;

async function finishWelcome() {
  await saveSettings({ onboarded: true });
  state.page = 'month';
  render();
}

// a searchable list of cities; `current` is ticked, `none` (if given) is the first row
function onbCities(info, current, none) {
  const q = state.onb.query.trim().toLowerCase();
  const rows = info.cities.map((c, i) => [c, i]).filter(([[f, e]]) => !q || f.includes(q) || e.toLowerCase().includes(q));
  const shown = (q || current < 0 ? rows : [[info.cities[current], current], ...rows.filter(r => r[1] !== current)]).slice(0, none && !q ? 6 : 7);
  const row = (i, f, e) => `<button class="row nav radio ${i === current ? 'on' : ''}" data-w="city" data-i="${i}" role="radio" aria-checked="${i === current}">
    <span class="grow-label">${esc(f)}</span>${e ? `<span class="muted small-text" dir="ltr">${esc(e)}</span>` : ''}${i === current ? icon('checkmark') : ''}</button>`;
  return `<label class="search-well">${icon('search')}<input id="w-q" dir="auto" placeholder="جست‌وجوی شهر" value="${esc(state.onb.query)}" aria-label="جست‌وجوی شهر"></label>
    <div class="card rows" id="w-cities">${none && !q ? row(-1, none, '') : ''}${shown.map(([[f, e], i]) => row(i, f, e)).join('') || '<div class="row muted">شهری پیدا نشد.</div>'}</div>`;
}

pages.welcome = async function (main) {
  const o = state.onb, s = state.settings;
  const info = state.onbInfo || (state.onbInfo = await invoke('settings_info'));
  const dots = `<div class="onb-top"><div class="onb-dots" aria-label="مرحلهٔ ${fa(o.step + 1)} از ${fa(ONB_STEPS)}">${[...Array(ONB_STEPS)].map((_, i) =>
    `<i class="${i === o.step ? 'on' : ''}"></i>`).join('')}</div>${o.step > 0 && o.step < ONB_STEPS - 1 ? '<button class="link" data-w="skip">رد شدن</button>' : ''}</div>`;
  const nav = (next = 'ادامه') => `<div class="onb-nav">${o.step ? '<button class="btn" data-w="back">قبلی</button>' : ''}<button class="btn prominent" data-w="next">${next}</button></div>`;
  let h = '';
  if (o.step === 0) {
    const feature = (ic, t, d) => `<div class="onb-feature">${icon(ic)}<div><b>${t}</b><span class="muted">${d}</span></div></div>`;
    h = `<div class="onb-hero"><img class="app-icon" src="assets/app-icon.svg" width="88" height="88" alt="">
        <h1 class="heading">به روزپاد خوش آمدید</h1><p class="muted">تقویم فارسی، همیشه کنار ساعت سیستم.</p></div>
      <div class="card pad onb-features">
        ${feature('calendar_rtl', 'سه تقویم در یک نگاه', 'شمسی، میلادی و قمری، با رویدادها و تعطیلات رسمی.')}
        ${feature('weather_moon', 'اوقات شرعی، آب‌وهوا و آسمان', 'اذان به وقت شهر شما، هوای امروز و فردا، ماه و خورشید.')}
        ${feature('alert', 'یادآور و یادداشت', 'یادآور با هشدار زودتر، یادداشت روی دسکتاپ، و همگام‌سازی بین ویندوز و مک.')}
        ${feature('sparkle', 'دنیای سرگرمی', 'تاریخ انتشار بازی، فیلم، سریال و آلبوم، و رویدادهای بزرگ جهان.')}</div>
      <button class="btn prominent wide-btn" data-w="next">شروع راه‌اندازی</button>
      <p class="caption center">کمتر از یک دقیقه زمان می‌برد. همه را بعداً در تنظیمات هم می‌توانید تغییر دهید.</p>`;
  } else if (o.step === 1) {
    h = `<h1 class="heading onb-title">ظاهر</h1><p class="muted">روزپاد روشن باشد یا تیره، و چه رنگی داشته باشد.</p>
      <div class="card rows"><div class="row"><span class="nowrap">حالت نمایش</span>${segmented('appearance', [[0, 'سیستم'], [1, 'روشن'], [2, 'تیره']], s.appearance)}</div></div>
      <h2 class="section">تم</h2>${themePicker(s)}${nav()}`;
  } else if (o.step === 2) {
    h = `<h1 class="heading onb-title">شهر شما</h1><p class="muted">برای ساعت اصلی، آب‌وهوا و اوقات شرعی.</p>${onbCities(info, s.city)}${nav()}`;
  } else if (o.step === 3 && o.clock >= 0) {
    // o.clock: 0 and 1 the second and third clocks, 2 a city for the weather page
    h = o.clock === 2
      ? `<h1 class="heading onb-title">افزودن شهر</h1><p class="muted">آب‌وهوای کدام شهر هم در صفحهٔ آب‌وهوا باشد؟</p>${onbCities(info, -1)}`
      : `<h1 class="heading onb-title">${o.clock ? 'ساعت سوم' : 'ساعت دوم'}</h1><p class="muted">ساعت کدام شهر کنار ساعت اصلی باشد؟</p>
      ${onbCities(info, (s.clocks[o.clock] || 0) - 1, 'بدون این ساعت')}`;
    h += `
<div class="onb-nav"><button class="btn" data-w="clock-done">بازگشت</button></div>`;
  } else if (o.step === 3) {
    const city = i => info.cities[i][0];
    const slot = k => `<button class="row nav" data-w="clock" data-i="${k}"><span class="grow-label">${k ? 'ساعت سوم' : 'ساعت دوم'}</span>
      <span class="muted">${s.clocks[k] ? esc(city(s.clocks[k] - 1)) : 'انتخاب نشده'}</span>${icon('chevron_left')}</button>`;
    h = `<h1 class="heading onb-title">ساعت‌ها و شهرها</h1><p class="muted">یک ساعت اصلی و تا دو ساعت از شهرهای دیگر، و آب‌وهوای شهرهایی که می‌خواهید.</p>
      <div class="card rows">${sw('show_clocks', 'نمایش ساعت‌ها', s.show_clocks)}
        <div class="row"><span class="grow-label">ساعت اصلی</span><span class="muted">${esc(city(s.city))}</span></div>
        ${s.show_clocks ? slot(0) + slot(1) : ''}
        <div class="row"><span>نمایش ساعت</span>${segmented('hour12', [[0, '۲۴ ساعته'], [1, '۱۲ ساعته']], s.hour12 ? 1 : 0)}</div></div>
      <p class="caption">ساعت اصلی همان شهر شماست.</p>
      <h2 class="section">آب‌وهوای شهرهای دیگر</h2>
      <div class="card pad mute-box">
        ${(s.weather_cities || []).filter(c => c !== s.city).length ? `<div class="wall-chips">${(s.weather_cities || []).filter(c => c !== s.city).map(c =>
          `<span class="wall-chip"><span dir="auto">${esc(city(c))}</span><button data-w="wx-remove" data-i="${c}" aria-label="حذف ${esc(city(c))}">${icon('dismiss')}</button></span>`).join('')}</div>` : ''}
        <button class="btn" data-w="clock" data-i="2">${icon('add')}افزودن شهر</button></div>
      <p class="caption">در صفحهٔ آب‌وهوا، کنار شهر شما.</p>${nav()}`;
  } else if (o.step === 4) {
    const m = s.mask, events = bit(m, 3);
    const group = (t, list) => `<h2 class="section">${t}</h2><div class="card rows">${list.join('')}</div>`;
    h = `<h1 class="heading onb-title">تقویم و رویدادها</h1><p class="muted">چه تاریخ‌ها و چه رویدادهایی دیده شوند.</p>
      ${group('نمایش تاریخ', [0, 1, 2].map(i => sw('bit' + i, OPTION_NAMES[i], bit(m, i))))}
      ${group('تعطیلات و آسمان', [sw('bit7', OPTION_NAMES[7], bit(m, 7)), sw('sky', OPTION_NAMES[13], !bit(m, 13))])}
      ${group('رویدادها', [sw('bit3', OPTION_NAMES[3], events), ...[8, 4, 5, 6, 9, 10].map(i => sw('bit' + i, OPTION_NAMES[i], bit(m, i), events)), sw('history', 'امروز در تاریخ، از ویکی‌پدیا', s.history !== false)])}
      ${mutedCard(s)}${nav()}`;
  } else if (o.step === 5) {
    const m = s.mask, picked = s.countdowns || [];
    h = `<h1 class="heading onb-title">پیش رو</h1><p class="muted">شمارش معکوس تا روزهای مهم، و تاریخ انتشار آثاری که دوست دارید.</p>
      <h2 class="section">شمارش معکوس</h2>
      <div class="card pad onb-pills">${(info.countdowns || []).map(([k, n]) => `<button class="mute-pill ${picked.includes(k) ? 'on' : ''}" data-w="countdown" data-i="${k}" aria-pressed="${picked.includes(k)}">${icon(picked.includes(k) ? 'checkmark' : 'add')}${esc(n)}</button>`).join('')}</div>
      <h2 class="section">تاریخ انتشار و رویدادهای جهان</h2>
      <div class="card rows">${[0, 1, 2, 3, 4, 5, 6].map(c => sw('bit' + (14 + c), FUN_OPTION_NAMES[c], bit(m, 14 + c))).join('')}</div>
      <p class="caption">برای فهرست انتشارها اینترنت لازم است.</p>${nav()}`;
  } else if (o.step === 6) {
    const kinds = s.wall_kinds || [], samples = state.onbSamples || {};
    if (!state.onbSamples) invoke('wall_samples').then(x => { state.onbSamples = x || {}; if (state.page === 'welcome' && state.onb.step === 6) render(); });
    const tile = ([id, name, g]) => { const on = kinds.includes(id), img = samples[id];
      return `<button class="wall-kind ${on ? 'on' : ''}" data-w="wall-kind" data-i="${id}" role="radio" aria-checked="${on}">
        <span class="wall-thumb" style="background:${img ? `url(${img}) center / cover` : `linear-gradient(135deg,${g})`}">${on ? icon('checkmark') : ''}</span><span>${name}</span></button>`; };
    h = `<h1 class="heading onb-title">والپیپر روزانه</h1><p class="muted">هر روز یک عکس تازه روی دسکتاپ، با تاریخ امروز.</p>
      <div class="card rows">${sw('wall', 'والپیپر روزانه', s.wall)}
        ${s.wall ? `<div class="row"><span>عوض شدن</span><select data-w-sel="wall_every" aria-label="عوض شدن">
          ${WALL_EVERY.map(([v, n]) => `<option value="${v}" ${(s.wall_every || 0) === v ? 'selected' : ''}>${n}</option>`).join('')}</select></div>
        ${sw('wall_date', 'تاریخ امروز روی والپیپر', s.wall_date)}
        <div class="row"><span class="grow-label stack">عکس‌های آماده از پیش<span class="caption">برای روزهای بی‌اینترنت، و تا «بعدی» فوری عوض شود.</span></span>${segmented('wall_ahead', [[0, 'هیچ'], [3, '۳'], [7, '۷'], [14, '۱۴']], s.wall_ahead ?? 7)}</div>` : ''}</div>
      ${s.wall ? `<h2 class="section">دسته</h2><div class="wall-kinds" role="radiogroup" aria-label="دستهٔ والپیپر">${WALL_KINDS.map(tile).join('')}</div>
      <p class="caption">بازی‌ها و فیلم‌های دلخواه، شکل و جای تاریخ و رزولوشن در تنظیمات، بخش والپیپر.</p>` : ''}${nav()}`;
  } else if (o.step === 7) {
    const shia = info.methods[s.method]?.[1];
    h = `<h1 class="heading onb-title">اوقات شرعی</h1><p class="muted">وقت اذان‌ها برای شهر شما، در کارت هر روز.</p>
      <div class="card rows">${sw('prayers', 'نمایش اوقات شرعی در کارت روز', s.prayers)}
        ${s.prayers ? `${sw('adhan', 'اعلان بی‌صدا هنگام اذان', s.adhan)}
        <div class="row"><span>روش محاسبه</span><select data-w-sel="method" aria-label="روش محاسبه">
          ${info.methods.map(([n], i) => `<option value="${i}" ${i === s.method ? 'selected' : ''}>${esc(n)}</option>`).join('')}</select></div>
        ${shia ? '' : `<div class="row"><span>وقت عصر</span>${segmented('hanafi', [[0, 'شافعی، مالکی، حنبلی'], [1, 'حنفی']], s.hanafi ? 1 : 0)}</div>`}` : ''}</div>
      <p class="caption">${s.prayers ? 'شهر دیگری برای اوقات شرعی را در تنظیمات، بخش «شهر و اوقات شرعی»، می‌توانید انتخاب کنید.' : 'خاموش است. هر وقت خواستید در تنظیمات، بخش «شهر و اوقات شرعی»، روشنش کنید.'}</p>${nav()}`;
  } else {
    h = `<h1 class="heading onb-title">چند انتخاب دیگر</h1><p class="muted">می‌توانید بعداً در تنظیمات تغییرشان دهید.</p>
      <div class="card rows">${sw('autostart', 'اجرا هنگام ورود به سیستم', info.autostart)}${sw('weather', 'آب‌وهوا و کیفیت هوای شهر شما', s.weather)}</div>
      <h2 class="section">واحدها</h2>
      <div class="card rows"><div class="row"><span>پول</span>${segmented('rial', [[0, 'تومان'], [1, 'ریال']], s.rial ? 1 : 0)}</div>
        <div class="row"><span>دما</span>${segmented('fahrenheit', [[0, 'سلسیوس °C'], [1, 'فارنهایت °F']], s.fahrenheit ? 1 : 0)}</div></div>
      <h2 class="section">روی دسکتاپ</h2>
      <div class="card rows">${['تقویم ماه', 'امروز', 'اوقات شرعی'].map((n, k) => sw('widget' + k, n, s.widgets?.[k])).join('')}</div>
      ${nav('پایان')}`;
  }
  main.innerHTML = `<div class="welcome">${dots}${h}</div>`;
  const input = main.querySelector('#w-q');
  if (input) {
    input.addEventListener('input', () => { o.query = input.value; const at = input.selectionStart; render().then(() => { const n = document.getElementById('w-q'); n?.focus(); n?.setSelectionRange(at, at); }); });
  }
  for (const seg of main.querySelectorAll('[data-seg]')) seg.addEventListener('pick', e => {
    const k = seg.dataset.seg;
    saveSettings({ [k]: ['appearance', 'wall_ahead'].includes(k) ? e.detail : e.detail === 1 });
  });
  main.onkeydown = e => { if (e.target.id === 'mute-q' && e.key === 'Enter') { e.preventDefault(); addMuted(e.target.value); } };
  main.onchange = async e => {
    if (e.target.dataset.wSel) return saveSettings({ [e.target.dataset.wSel]: Number(e.target.value) });
    const k = e.target.dataset.s, on = e.target.checked;
    if (k === 'autostart') { e.target.checked = await invoke('set_autostart', { on }); state.onbInfo = null; }
    else if (k === 'sky') saveSettings({ mask: on ? s.mask & ~(1 << 13) : s.mask | 1 << 13 });
    else if (k?.startsWith('bit')) { const i = Number(k.slice(3)); saveSettings({ mask: on ? s.mask | 1 << i : s.mask & ~(1 << i) }); }
    else if (k?.startsWith('widget')) { const w = [...(s.widgets || [false, false, false])]; w[Number(k.slice(6))] = on; saveSettings({ widgets: w }); }
    else if (k) saveSettings({ [k]: on });
  };
  main.onclick = async e => {
    const b = e.target.closest('[data-w],[data-s="theme"],[data-s^="mute-"]');
    if (!b) return;
    e.stopPropagation();
    if (b.dataset.s === 'theme') return saveSettings({ theme: Number(b.dataset.i) });
    if (b.dataset.s === 'mute-add') return addMuted(b.dataset.v);
    if (b.dataset.s === 'mute-type') return addMuted(main.querySelector('#mute-q')?.value);
    if (b.dataset.s === 'mute-remove') return saveSettings({ muted: (s.muted || []).filter(w => w !== b.dataset.v) });
    const k = b.dataset.w;
    if (k === 'next') { if (o.step === ONB_STEPS - 1) return finishWelcome(); o.step++; render(); }
    else if (k === 'back') { o.step--; render(); }
    else if (k === 'skip') finishWelcome();
    else if (k === 'city' && o.step === 3) {
      // a clock: -1 is «بدون این ساعت»
      const i = Number(b.dataset.i), slot = o.clock; o.query = ''; o.clock = -1;
      if (slot === 2) saveSettings({ weather_cities: [...(s.weather_cities || []).filter(c => c !== i), i] });
      else { const c = [...s.clocks]; c[slot] = i + 1; saveSettings({ clocks: c }); }
    }
    else if (k === 'city') { o.query = ''; saveSettings({ city: Number(b.dataset.i) }); }
    else if (k === 'clock') { o.clock = Number(b.dataset.i); o.query = ''; render(); }
    else if (k === 'wx-remove') saveSettings({ weather_cities: (s.weather_cities || []).filter(c => c !== Number(b.dataset.i)) });
    else if (k === 'clock-done') { o.clock = -1; o.query = ''; render(); }
    else if (k === 'countdown') {
      const list = s.countdowns || [], id = b.dataset.i;
      saveSettings({ countdowns: list.includes(id) ? list.filter(x => x !== id) : [...list, id] });
    }
    else if (k === 'wall-kind') {
      saveSettings({ wall_kinds: [b.dataset.i] });   // one kind at a time
    }
  };
};
