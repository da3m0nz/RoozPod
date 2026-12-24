// The first start: a short setup in the small window (as in RoozPod 1).
// Shown after every install and update. Welcome → appearance → your city → daily wallpaper → a few choices. «رد شدن» ends it at any step;
// everything here is also in the settings.
'use strict';

state.onb = { step: 0, query: '' };
const ONB_STEPS = 5;

async function finishWelcome() {
  await saveSettings({ onboarded: true });
  state.page = 'month';
  render();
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
    const q = o.query.trim().toLowerCase();
    const rows = info.cities.map((c, i) => [c, i]).filter(([[f, e]]) => !q || f.includes(q) || e.toLowerCase().includes(q));
    const shown = (q ? rows : [[info.cities[s.city], s.city], ...rows.filter(r => r[1] !== s.city)]).slice(0, 7);
    h = `<h1 class="heading onb-title">شهر شما</h1><p class="muted">برای ساعت، آب‌وهوا و اوقات شرعی.</p>
      <label class="search-well">${icon('search')}<input id="w-q" dir="auto" placeholder="جست‌وجوی شهر" value="${esc(o.query)}" aria-label="جست‌وجوی شهر"></label>
      <div class="card rows" id="w-cities">${shown.map(([[f, e], i]) => `<button class="row nav radio ${i === s.city ? 'on' : ''}" data-w="city" data-i="${i}" role="radio" aria-checked="${i === s.city}">
        <span class="grow-label">${esc(f)}</span><span class="muted small-text" dir="ltr">${esc(e)}</span>${i === s.city ? icon('checkmark') : ''}</button>`).join('') || '<div class="row muted">شهری پیدا نشد.</div>'}</div>${nav()}`;
  } else if (o.step === 3) {
    const kinds = s.wall_kinds || [], samples = state.onbSamples || {};
    if (!state.onbSamples) invoke('wall_samples').then(x => { state.onbSamples = x || {}; if (state.page === 'welcome' && state.onb.step === 3) render(); });
    const tile = ([id, name, g]) => { const on = kinds.includes(id), img = samples[id];
      return `<button class="wall-kind ${on ? 'on' : ''}" data-w="wall-kind" data-i="${id}" role="checkbox" aria-checked="${on}">
        <span class="wall-thumb" style="background:${img ? `url(${img}) center / cover` : `linear-gradient(135deg,${g})`}">${on ? icon('checkmark') : ''}</span><span>${name}</span></button>`; };
    h = `<h1 class="heading onb-title">والپیپر روزانه</h1><p class="muted">هر روز یک عکس تازه روی دسکتاپ، با تاریخ امروز.</p>
      <div class="card rows">${sw('wall', 'والپیپر روزانه', s.wall)}
        ${s.wall ? `<div class="row"><span>عوض شدن</span><select data-w-sel="wall_every" aria-label="عوض شدن">
          ${WALL_EVERY.map(([v, n]) => `<option value="${v}" ${(s.wall_every || 0) === v ? 'selected' : ''}>${n}</option>`).join('')}</select></div>
        ${sw('wall_date', 'تاریخ امروز روی والپیپر', s.wall_date)}` : ''}</div>
      ${s.wall ? `<h2 class="section">دسته‌ها</h2><div class="wall-kinds">${WALL_KINDS.map(tile).join('')}</div>
      <p class="caption">بازی‌ها و فیلم‌های دلخواه، شکل و جای تاریخ و رزولوشن در تنظیمات، بخش والپیپر.</p>` : ''}${nav()}`;
  } else {
    h = `<h1 class="heading onb-title">چند انتخاب دیگر</h1><p class="muted">می‌توانید بعداً در تنظیمات تغییرشان دهید.</p>
      <div class="card rows">${sw('autostart', 'اجرا هنگام ورود به سیستم', info.autostart)}${sw('weather', 'آب‌وهوا و کیفیت هوای شهر شما', s.weather)}
        ${sw('prayers', 'اوقات شرعی در کارت روز', s.prayers)}</div>
      <h2 class="section">روی دسکتاپ</h2>
      <div class="card rows">${['تقویم ماه', 'امروز', 'اوقات شرعی'].map((n, k) => sw('widget' + k, n, s.widgets?.[k])).join('')}</div>
      ${nav('پایان')}`;
  }
  main.innerHTML = `<div class="welcome">${dots}${h}</div>`;
  const input = main.querySelector('#w-q');
  if (input) {
    input.addEventListener('input', () => { o.query = input.value; const at = input.selectionStart; render().then(() => { const n = document.getElementById('w-q'); n?.focus(); n?.setSelectionRange(at, at); }); });
  }
  for (const seg of main.querySelectorAll('[data-seg]')) seg.addEventListener('pick', e => saveSettings({ appearance: e.detail }));
  main.onchange = async e => {
    if (e.target.dataset.wSel) return saveSettings({ [e.target.dataset.wSel]: Number(e.target.value) });
    const k = e.target.dataset.s, on = e.target.checked;
    if (k === 'autostart') { e.target.checked = await invoke('set_autostart', { on }); state.onbInfo = null; }
    else if (k?.startsWith('widget')) { const w = [...(s.widgets || [false, false, false])]; w[Number(k.slice(6))] = on; saveSettings({ widgets: w }); }
    else if (k) saveSettings({ [k]: on });
  };
  main.onclick = async e => {
    const b = e.target.closest('[data-w],[data-s="theme"]');
    if (!b) return;
    e.stopPropagation();
    if (b.dataset.s === 'theme') return saveSettings({ theme: Number(b.dataset.i) });
    const k = b.dataset.w;
    if (k === 'next') { if (o.step === ONB_STEPS - 1) return finishWelcome(); o.step++; render(); }
    else if (k === 'back') { o.step--; render(); }
    else if (k === 'skip') finishWelcome();
    else if (k === 'city') { o.query = ''; saveSettings({ city: Number(b.dataset.i) }); }
    else if (k === 'wall-kind') {
      const id = b.dataset.i, list = [...(s.wall_kinds || [])], i = list.indexOf(id);
      if (i >= 0) { if (list.length > 1) list.splice(i, 1); } else list.push(id);
      saveSettings({ wall_kinds: list });
    }
  };
};
