// «تنظیمات»: sections in a list (beside the section in the full window, before it in the small one).
'use strict';

const OPTION_NAMES = ['شمسی', 'میلادی', 'قمری', 'نمایش رویدادها', 'رویدادهای تقویم رسمی ایران',
  'رویدادهای ایران باستان', 'رویدادهای بین‌المللی', 'تعطیلات رسمی', 'رویدادهای شخصی', 'رویدادهای شیعی',
  'اصناف و مشاغل', 'نام دری ماه‌های شمسی', 'نام ماه‌های میلادی', 'اطلاعات نجومی'];
const FUN_OPTION_NAMES = ['بازی‌های ویدیویی', 'فیلم‌های سینمایی', 'سریال‌ها', 'آلبوم‌های موسیقی',
  'رویدادهای فناوری و بازی', 'جشنواره‌ها و مراسم', 'رویدادهای ورزشی'];
const SECTIONS = [
  ['general', 'عمومی', 'settings'],
  ['calendars', 'تقویم و رویداد', 'calendar_rtl'],
  ['fun', 'دنیای سرگرمی', 'sparkle'],
  ['place', 'شهر و اوقات شرعی', 'globe_clock'],
  ['about', 'درباره', 'note'],
];
const IS_MAC = navigator.userAgent.includes('Mac');

state.pref = { section: '', pick: '', query: '' };

const sw = (key, label, on, enabled = true) => `<label class="row switch-row ${enabled ? '' : 'off'}"><span class="grow-label">${label}</span>
  <input type="checkbox" class="switch" data-s="${key}" ${on ? 'checked' : ''} ${enabled ? '' : 'disabled'}></label>`;
const navRow = (key, label, value) => `<button class="row nav" data-s="${key}"><span class="grow-label">${label}</span>
  <span class="muted">${esc(value)}</span>${icon('chevron_left')}</button>`;
/** Seconds in Persian digits, with the Persian decimal sign: ۰٫۵ */
const secs = (v) => fa(String(v).replace('.', '٫'));
const bit = (mask, i) => (mask >> i & 1) === 1;

/** See-through windows: only on the Mac, where the system's glass shows the desktop. Windows
    shows a grey frost there instead, so the choice isn't offered. */
function glassRows(s) {
  if (document.documentElement.dataset.os === 'win') return '';
  return `<h2 class="section">شفافیت</h2>
      <div class="card rows">${[['پنجرهٔ کوچک', 0], ['کارت شناور', 1], ['پنجرهٔ بزرگ', 2]].map(([n, k]) =>
        `<div class="row"><span class="nowrap">${n}</span>${segmented('opacity' + k, [[0, '۱۰۰٪'], [1, '۸۵٪'], [2, '۷۰٪'], [3, '۵۵٪']], s.opacity?.[k] || 0)}</div>`).join('')}</div>
      <p class="caption">با درصد کمتر، پنجره شیشه‌ای می‌شود و دسکتاپ محو از پشت آن دیده می‌شود.</p>`;
}

/** Saves a change to the settings; the page draws again when Rust sends "settings". */
async function saveSettings(change) {
  Object.assign(state.settings, change);
  await invoke('set_settings', { value: state.settings });
}

/** The eight themes as small swatches, in the current light or dark mode. */
function themePicker(s) {
  const dark = document.documentElement.style.colorScheme === 'dark';
  const season = Math.floor((state.todayMonth - 1) / 3) & 3;
  const chosen = THEMES[s.theme] ? s.theme : 0;
  return `<div class="theme-grid" role="radiogroup" aria-label="تم">${THEME_ORDER.map(i => {
    const t = THEMES[i], d = t.only ? t.only === 'dark' : dark, p = palette(i, season, d), on = i === chosen;
    // a live preview: the theme's scene behind a small calendar; it moves under the pointer
    const vars = `--paper:${p.paper};--ink:${p.ink};--muted:${p.muted};--accent:${p.accent};--edge:${p.edge}`;
    return `<button class="theme-tile ${on ? 'on' : ''}" data-s="theme" data-i="${i}" role="radio" aria-checked="${on}" title="${esc(t.note)}">
      <span class="swatch live ${t.sharp ? 'sharp' : ''}" style="${vars}">${sceneHTML(t.scene, d, season, i + 3)}
        <i class="mini-card" style="background:color-mix(in srgb, ${p.surface} 82%, transparent)"><b style="background:${p.ink}"></b><b style="background:${p.muted}"></b><em style="background:${p.accent}"></em></i></span>
      <span class="theme-name">${esc(t.name)}${on ? icon('checkmark') : ''}</span></button>`;
  }).join('')}</div>
  <p class="caption">${esc(THEMES[chosen].note)}${THEMES[chosen].only ? ' این تم فقط حالت تیره دارد.' : ''}</p>
  <div class="card rows">${sw('theme_motion', 'حرکت تم', s.theme_motion !== false)}</div>
  <p class="caption">صحنهٔ پشت صفحه فقط وقتی پنجره باز است حرکت می‌کند. با خاموش کردن، تصویر ثابت می‌ماند.</p>`;
}

const prefs = {
  general(s, info) {
    const key = IS_MAC ? '⌃⌥R' : 'Ctrl + Alt + R';
    return `<h2 class="section">ظاهر</h2>
      <div class="card rows"><div class="row"><span class="nowrap">حالت نمایش</span>${segmented('appearance', [[0, 'سیستم'], [1, 'روشن'], [2, 'تیره']], s.appearance)}</div></div>
      <h2 class="section">تم</h2>${themePicker(s)}
      ${glassRows(s)}
      <h2 class="section">کارت شناور</h2>
      <div class="card rows"><div class="row range-row"><span class="nowrap">نمایش پس از</span>
        <input type="range" min="0.5" max="10" step="0.5" value="${s.hover_delay || 1}" data-s="hover_delay" aria-label="ثانیه‌های ماندن موس روی آیکون" style="--at:${((s.hover_delay || 1) - 0.5) / 9.5 * 100}%">
        <b class="range-value" id="hover-delay">${secs(s.hover_delay || 1)} ثانیه</b></div></div>
      <p class="caption">مدتی که موس باید روی آیکون روزپاد در ${info.mac ? 'نوار منو' : 'نوار وظیفه'} بماند تا کارت امروز نمایش داده شود.</p>
      ${info.mac ? `<h2 class="section">نوار منو</h2>
      <div class="card rows"><div class="row"><span>کنار تاریخ</span>${segmented('bar_extra', [[0, 'هیچ'], [1, 'ساعت دوم'], [2, 'اذان بعدی']], s.bar_extra || 0)}</div></div>` : ''}
      <h2 class="section">واحدها</h2>
      <div class="card rows"><div class="row"><span>پول</span>${segmented('rial', [[0, 'تومان'], [1, 'ریال']], s.rial ? 1 : 0)}</div>
        <div class="row"><span>دما</span>${segmented('fahrenheit', [[0, 'سلسیوس °C'], [1, 'فارنهایت °F']], s.fahrenheit ? 1 : 0)}</div></div>
      <h2 class="section">روی دسکتاپ</h2>
      <div class="card rows">${['تقویم ماه', 'امروز', 'اوقات شرعی'].map((n, k) => sw('widget' + k, n, s.widgets?.[k])).join('')}</div>
      <p class="caption">ابزارک‌ها زیر پنجره‌های دیگر روی دسکتاپ می‌مانند. با کشیدن جابه‌جا می‌شوند و با دو بار کلیک تقویم را باز می‌کنند. یادداشت‌ها را از صفحهٔ یادداشت با دکمهٔ سنجاق روی دسکتاپ بگذارید.</p>
      <h2 class="section">همگام‌سازی</h2>
      <div class="card rows">${sw('sync', 'یادآورها و یادداشت‌ها در فضای ابری', info.sync.on)}
        ${info.sync.on ? `<div class="row"><span class="grow-label sync-where"><span class="caption" dir="ltr">${esc(info.sync.path)}</span>${info.sync.words ? `<span class="caption">${esc(info.sync.words)}</span>` : ''}</span>
          <button class="link" data-s="sync-folder">انتخاب پوشه</button></div>` : ''}</div>
      <p class="caption">روشن کنید تا یادآورها و یادداشت‌ها در iCloud Drive یا OneDrive ذخیره و بین ویندوز و مک یکی شوند؛ با روزپاد ۱ هم کار می‌کند.</p>
      <h2 class="section">سیستم</h2>
      <div class="card rows">${sw('autostart', 'اجرا هنگام ورود به سیستم', info.autostart)}
        ${sw('hotkeys', `باز کردن تقویم با <span dir="ltr">${key}</span>`, s.hotkeys)}
        ${sw('close_outside', 'بستن تقویم با کلیک بیرون از آن', s.close_outside)}</div>
      <p class="caption">پنجرهٔ کامل با <span dir="ltr">${IS_MAC ? '⌃⌥⇧R' : 'Ctrl + Alt + Shift + R'}</span> باز می‌شود.
        میانبرها: <span dir="ltr">${IS_MAC ? '⌘ 1' : 'Ctrl + 1'}</span> تا <span dir="ltr">${IS_MAC ? '⌘ 6' : 'Ctrl + 6'}</span> بخش‌ها،
        <span dir="ltr">${IS_MAC ? '⌘ ,' : 'Ctrl + ,'}</span> تنظیمات، <span dir="ltr">${IS_MAC ? '⌘ F' : 'Ctrl + F'}</span> جست‌وجو،
        <span dir="ltr">${IS_MAC ? '⌘ T' : 'Ctrl + T'}</span> امروز، و <span dir="ltr">${IS_MAC ? '⌘ N' : 'Ctrl + N'}</span> یادداشت تازه.</p>`;
  },
  calendars(s) {
    const m = s.mask, events = bit(m, 3);
    const group = (title, list) => `<h2 class="section">${title}</h2><div class="card rows">${list.join('')}</div>`;
    return group('نمایش تاریخ', [0, 1, 2].map(i => sw('bit' + i, OPTION_NAMES[i], bit(m, i))))
      + group('نام ماه‌ها', [sw('bit11', OPTION_NAMES[11], bit(m, 11)),
        `<div class="row"><span>ماه‌های میلادی</span>${segmented('english', [[0, 'ژوئیه، اوت'], [1, 'جولای، آگوست']], bit(m, 12) ? 1 : 0)}</div>`])
      + group('تعطیلات و آسمان', [sw('bit7', OPTION_NAMES[7], bit(m, 7)), sw('sky', OPTION_NAMES[13], !bit(m, 13))])
      + group('رویدادها', [sw('bit3', OPTION_NAMES[3], events), ...[8, 4, 5, 6, 9, 10].map(i => sw('bit' + i, OPTION_NAMES[i], bit(m, i), events))])
      + group('تقویم‌های شخصی', [navRow('pick-feeds', 'اتصال Google Calendar یا iCal', state.feedCount ? `${fa(state.feedCount)} تقویم` : 'هیچ'),
        sw('meeting_alert', 'اعلان ۱۰ دقیقه پیش از قرار', s.meeting_alert)]);
  },
  fun(s, info) {
    const m = s.mask, any = (m >> 14 & 127) !== 0;
    return `<p class="caption intro">تاریخ انتشار آثار مهم و رویدادهای بزرگ جهان، در کارت هر روز، در «پیش رو» و در جست‌وجو. فهرست هر روز به‌روز می‌شود و تأخیرها هم در آن می‌آید. برای دریافت، اینترنت لازم است و پس از آن بدون اینترنت هم دیده می‌شود.</p>
      <h2 class="section">تاریخ انتشار</h2><div class="card rows">${[0, 1, 2, 3].map(c => sw('bit' + (14 + c), FUN_OPTION_NAMES[c], bit(m, 14 + c))).join('')}</div>
      <h2 class="section">رویدادها</h2><div class="card rows">${[4, 5, 6].map(c => sw('bit' + (14 + c), FUN_OPTION_NAMES[c], bit(m, 14 + c))).join('')}</div>
      <div class="label-row"><span class="caption">${esc(info.fun)}</span>${any ? '<button class="link" data-s="refresh">به‌روزرسانی</button>' : ''}</div>
      <p class="caption center faint">داده‌ها از TMDB، IGDB، و Wikidata<br><span dir="ltr">This product uses the TMDB API but is not endorsed or certified by TMDB</span></p>`;
  },
  place(s, info) {
    const city = i => info.cities[i][0];
    const shia = info.methods[s.method][1];
    return `<h2 class="section">شهر شما</h2>
      <div class="card rows">${navRow('pick-city', 'شهر', city(s.city))}</div>
      <p class="caption">ساعت اول، آب‌وهوا و اوقات شرعی از این شهر است.</p>
      <h2 class="section">ساعت</h2>
      <div class="card rows">${sw('show_clocks', 'نمایش ساعت‌ها', s.show_clocks)}
        ${navRow('pick-clock0', 'ساعت دوم', s.clocks[0] ? city(s.clocks[0] - 1) : 'انتخاب نشده')}
        ${navRow('pick-clock1', 'ساعت سوم', s.clocks[1] ? city(s.clocks[1] - 1) : 'انتخاب نشده')}</div>
      <h2 class="section">آب‌وهوا</h2>
      <div class="card rows">${sw('weather', 'آب‌وهوا و کیفیت هوای شهر شما', s.weather)}
        ${sw('weather_alert', 'اعلان باران، برف، یخبندان، و هوای ناسالم', s.weather && s.weather_alert, s.weather)}</div>
      <p class="caption">${s.weather ? 'از Open-Meteo.com و ایستگاه‌های سنجش WAQI (aqicn.org). فقط مختصات شهر فرستاده می‌شود.' : 'خاموش است. چیزی فرستاده نمی‌شود.'}</p>
      <h2 class="section">اوقات شرعی</h2>
      <div class="card rows">${sw('prayers', 'نمایش اوقات شرعی در کارت روز', s.prayers)}
        ${sw('adhan', 'اعلان بی‌صدا هنگام اذان', s.adhan)}
        ${navRow('pick-prayer', 'شهر اوقات شرعی', s.prayer_city ? city(s.prayer_city - 1) : 'همان شهر شما')}</div>
      <h2 class="section">روش محاسبه</h2>
      <div class="card rows">${info.methods.map(([name], i) => `<button class="row nav radio ${i === s.method ? 'on' : ''}" data-s="method" data-i="${i}" role="radio" aria-checked="${i === s.method}">
        <span class="grow-label">${esc(name)}</span>${i === s.method ? icon('checkmark') : ''}</button>`).join('')}</div>
      ${shia ? '' : `<h2 class="section">وقت عصر</h2><div class="wide-seg">${segmented('hanafi', [[0, 'شافعی، مالکی، حنبلی'], [1, 'حنفی']], s.hanafi ? 1 : 0)}</div>`}
      <p class="caption">اوقات به وقت محلی همان شهر و با احتساب ساعت تابستانی است. روش‌های شیعه سه وقت اذان و نیمه‌شب شرعی، و روش‌های اهل سنت پنج وقت نماز را نشان می‌دهند.</p>
      <h2 class="section">قبله</h2>${qiblaCard(info.qibla)}`;
  },
  about(s, info) {
    const u = info.update, v = fa(u.latest || '');
    const status = ['', 'در حال بررسی…', `روزپاد به‌روز است (نسخهٔ ${fa(info.version)}).`, 'بررسی انجام نشد. اتصال اینترنت را بررسی کنید.',
      `در حال دریافت… ${fa(u.percent)}٪`, 'دریافت انجام نشد. دوباره امتحان کنید.', 'نصب‌کننده باز شد. مراحل آن را دنبال کنید.', `نسخهٔ ${v} منتشر شده است.`][u.state];
    return `<div class="card pad about"><div class="heading">روزپاد</div><div class="muted">نسخهٔ ${fa(info.version)}</div>
      <p class="caption">تقویم فارسی برای ویندوز و مک. این نرم‌افزار آزاد است و تحت مجوز GPL نسخهٔ ۳ منتشر می‌شود.</p>
      <p class="caption">© YoRHa Software ـ طراحی: Da3m0nZ</p></div>
      <h2 class="section">به‌روزرسانی</h2>
      <div class="card rows">${sw('update_check', 'بررسی خودکار نسخهٔ تازه', s.update_check)}
        <div class="row"><span class="grow-label caption ${u.state === 3 || u.state === 5 ? 'red' : ''}" role="status">${status || 'هنوز بررسی نشده است.'}</span>
          ${u.state === 7 || u.state === 5 ? `<button class="btn prominent" data-s="install">دریافت و نصب ${u.state === 7 ? 'نسخهٔ ' + v : ''}</button>`
            : u.state === 1 || u.state === 4 ? '' : '<button class="link" data-s="check">بررسی الآن</button>'}</div></div>
      <h2 class="section">نرم‌افزارها و داده‌های آزاد</h2>
      <div class="card rows credits">${CREDITS.map(([n, l, w]) => `<div class="row"><span class="grow-label">${n}<span class="caption">${w}</span></span><span class="caption" dir="ltr">${l}</span></div>`).join('')}</div>
      <button class="btn wide-btn" data-s="github">صفحهٔ روزپاد در GitHub</button>
      <button class="btn wide-btn danger" data-s="quit">خروج از روزپاد</button>`;
  },
};

const CREDITS = [
  ['Tauri', 'MIT / Apache-2.0', 'پنجره‌ها و برنامه'], ['Tiptap', 'MIT', 'ویرایشگر یادداشت'], ['Fluent UI System Icons', 'MIT', 'نمادها'],
  ['Meteocons', 'MIT', 'نمادهای آب‌وهوا'], ['Vazirmatn', 'OFL-1.1', 'قلم متن'], ['Doran', '', 'قلم عنوان‌ها'],
  ['Open-Meteo', 'CC BY 4.0', 'پیش‌بینی آب‌وهوا و کیفیت هوا'], ['WAQI (aqicn.org)', '', 'ایستگاه‌های سنجش هوا'],
  ['ویکی‌پدیای فارسی', 'CC BY-SA 4.0', 'امروز در تاریخ'], ['TMDB، IGDB، Wikidata', '', 'تاریخ انتشار آثار'],
  ['rrule، chrono-tz، ureq، serde', 'MIT / Apache-2.0', 'تقویم‌های شخصی و اینترنت'],
];

/** The direction of the qibla from the prayer city: a dial with north at the top. */
function qiblaCard(q) {
  if (!q) return '';
  const a = q.degrees * Math.PI / 180, r = 46, x = 60 + r * Math.sin(a), y = 60 - r * Math.cos(a);
  const marks = [['ش', 60, 22, 'var(--red)'], ['ق', 98, 64, 'var(--muted)'], ['ج', 60, 104, 'var(--muted)'], ['غ', 22, 64, 'var(--muted)']];
  return `<div class="card pad qibla"><svg width="120" height="120" viewBox="0 0 120 120" aria-hidden="true">
      <circle cx="60" cy="60" r="56" fill="var(--sunk)" stroke="var(--edge)"/>
      ${marks.map(([t, mx, my, c]) => `<text x="${mx}" y="${my}" fill="${c}" font-size="13" font-weight="700" text-anchor="middle" dominant-baseline="middle">${t}</text>`).join('')}
      <line x1="60" y1="60" x2="${x.toFixed(1)}" y2="${y.toFixed(1)}" stroke="var(--accent)" stroke-width="3" stroke-linecap="round"/>
      <circle cx="${x.toFixed(1)}" cy="${y.toFixed(1)}" r="5" fill="var(--accent)"/><circle cx="60" cy="60" r="4" fill="var(--ink)"/></svg>
    <div><div class="heading">${fa(Math.round(q.degrees))} درجه از شمال</div><div class="muted">رو به ${esc(q.toward)} ـ ${esc(q.city)}</div>
      <p class="caption">با قطب‌نما، شمال را پیدا کنید و به اندازهٔ این زاویه در جهت عقربه‌های ساعت بچرخید.</p></div></div>`;
}

/** The city list, with a search field; `pick` says which setting it fills. */
function cityRows(s, info) {
  const p = state.pref, q = p.query.trim().toLowerCase();
  const current = p.pick === 'city' ? s.city : p.pick === 'prayer' ? s.prayer_city - 1 : s.clocks[Number(p.pick.slice(5))] - 1;
  const none = p.pick === 'city' ? '' : p.pick === 'prayer' ? `همان شهر شما (${info.cities[s.city][0]})` : 'بدون این ساعت';
  const rows = [];
  if (none && !q) rows.push([-1, none]);
  info.cities.forEach(([f, e], i) => { if (!q || f.includes(q) || e.toLowerCase().includes(q)) rows.push([i, f]); });
  return rows.slice(0, 80).map(([i, name]) => `<button class="row nav radio ${i === current ? 'on' : ''}" data-s="city" data-i="${i}">
    <span class="grow-label">${esc(name)}</span>${i === current ? icon('checkmark') : ''}</button>`).join('') || '<div class="row muted">شهری پیدا نشد.</div>';
}
/** The personal calendars: one private iCal address per line. */
async function feedsPage() {
  const f = await invoke('feeds_info');
  return `<p class="caption intro">نشانی خصوصی iCal را از تنظیمات تقویم کپی کنید و هر نشانی HTTPS را در یک سطر بگذارید (حداکثر پنج تقویم).
      در Google Calendar: تنظیمات تقویم ← «نشانی خصوصی در قالب iCal». این نشانی را به کسی ندهید؛ روزپاد آن را رمزشده نگه می‌دارد.</p>
    <div class="card feeds"><textarea id="feeds" dir="ltr" spellcheck="false" rows="5" aria-label="نشانی تقویم‌ها" placeholder="https://calendar.google.com/calendar/ical/…/basic.ics">${esc(f.text)}</textarea></div>
    <div class="label-row"><span class="caption" id="feeds-status">${esc(f.status)}</span>
      <span><button class="btn" data-s="feeds-clear">قطع همه</button> <button class="btn prominent" data-s="feeds-save">ذخیره</button></span></div>
    <p class="caption">رویدادهای این تقویم‌ها فقط خوانده می‌شوند و در کارت هر روز، زیر «تقویم‌های شخصی»، دیده می‌شوند. «رویدادهای شخصی» در «تقویم و رویداد» باید روشن باشد.</p>`;
}
const cityPicker = (s, info) => `<label class="search-well">${icon('search')}<input id="city-q" dir="auto" placeholder="نام شهر به فارسی یا انگلیسی" value="${esc(state.pref.query)}" aria-label="جست‌وجوی شهر"></label>
  <div class="card rows" id="city-list">${cityRows(s, info)}</div>`;

pages.settings = async function (main) {
  const s = state.settings, p = state.pref;
  const info = await invoke('settings_info');
  info.sync = await invoke('sync_info');
  [info.qibla, info.update] = await Promise.all([invoke('qibla'), invoke('update_info')]);
  if (wide && !p.section) p.section = 'general';
  state.feedCount = (await invoke('feeds_info')).count;
  const title = p.pick === 'feeds' ? 'تقویم‌های شخصی' : p.pick ? 'انتخاب شهر' : p.section ? SECTIONS.find(x => x[0] === p.section)[1] : 'تنظیمات';
  const body = p.pick === 'feeds' ? await feedsPage() : p.pick ? cityPicker(s, info) : p.section ? prefs[p.section](s, info)
    : `<div class="card rows">${SECTIONS.map(([id, name, ic]) => `<button class="row nav" data-s="section" data-i="${id}">${icon(ic)}<span class="grow-label">${name}</span>${icon('chevron_left')}</button>`).join('')}</div>`;
  const back = p.pick || (!wide && p.section) || !wide
    ? `<button class="btn round" data-s="back" title="بازگشت" aria-label="بازگشت">${icon('chevron_right')}</button>` : '';
  const head = `<div class="page-head">${back}<h1 class="heading">${title}</h1></div>`;
  main.innerHTML = wide
    ? `<div class="tools"><nav class="card tool-list" aria-label="بخش‌های تنظیمات">${SECTIONS.map(([id, name, ic]) =>
        `<button class="side-row ${p.section === id ? 'on' : ''}" data-s="section" data-i="${id}">${icon(ic, p.section === id)}${name}</button>`).join('')}</nav>
       <section class="tool prefs">${head}${body}</section></div>`
    : `<div class="prefs board-prefs">${head}${body}</div>`;

  const q = main.querySelector('#city-q');
  if (q) {
    q.addEventListener('input', () => { p.query = q.value; main.querySelector('#city-list').innerHTML = cityRows(s, info); });
    q.focus();
  }
  for (const seg of main.querySelectorAll('[data-seg]')) seg.addEventListener('pick', e => {
    if (seg.dataset.seg === 'appearance') saveSettings({ appearance: e.detail });
    else if (seg.dataset.seg.startsWith('opacity')) { const o = [...(s.opacity || [0, 0, 0])]; o[Number(seg.dataset.seg.slice(7))] = e.detail; saveSettings({ opacity: o }); }
    else if (seg.dataset.seg === 'bar_extra') saveSettings({ bar_extra: e.detail });
    else if (seg.dataset.seg === 'rial') saveSettings({ rial: e.detail === 1 });
    else if (seg.dataset.seg === 'fahrenheit') saveSettings({ fahrenheit: e.detail === 1 });
    else if (seg.dataset.seg === 'hanafi') saveSettings({ hanafi: e.detail === 1 });
    else if (seg.dataset.seg === 'english') saveSettings({ mask: e.detail ? s.mask | 1 << 12 : s.mask & ~(1 << 12) });
  });
  main.oninput = e => {
    if (e.target.dataset.s !== 'hover_delay') return;
    const v = Number(e.target.value);
    e.target.style.setProperty('--at', (v - 0.5) / 9.5 * 100 + '%');
    main.querySelector('#hover-delay').textContent = `${secs(v)} ثانیه`;
  };
  main.onchange = async e => {
    const k = e.target.dataset.s;
    if (!k) return;
    if (k === 'hover_delay') { state.keepScroll = true; return saveSettings({ hover_delay: Number(e.target.value) }); }
    const on = e.target.checked;
    if (k === 'sync') { await invoke('set_sync', { on }); return; }
    if (k === 'autostart') { e.target.checked = await invoke('set_autostart', { on }); return; }
    if (k === 'theme_motion') return saveSettings({ theme_motion: on });
    if (['hotkeys', 'close_outside', 'adhan', 'meeting_alert', 'show_clocks', 'weather', 'weather_alert', 'prayers', 'update_check'].includes(k)) return saveSettings({ [k]: on });
    if (k.startsWith('widget')) { const w = [...(s.widgets || [false, false, false])]; w[Number(k.slice(6))] = on; return saveSettings({ widgets: w }); }
    if (k === 'sky') return saveSettings({ mask: on ? s.mask & ~(1 << 13) : s.mask | 1 << 13 });
    if (k.startsWith('bit')) { const i = Number(k.slice(3)); return saveSettings({ mask: on ? s.mask | 1 << i : s.mask & ~(1 << i) }); }
  };
  main.onclick = async e => {
    const b = e.target.closest('button[data-s]');
    if (!b) return;
    e.stopPropagation();
    const k = b.dataset.s, i = b.dataset.i;
    if (k === 'section') { p.section = i; p.pick = ''; render(); }
    else if (k === 'back') { if (p.pick) p.pick = ''; else if (p.section && !wide) p.section = ''; else open('month'); render(); }
    else if (k.startsWith('pick-')) { p.pick = k.slice(5); p.query = ''; render(); }
    else if (k === 'city') {
      const n = Number(i), w = p.pick;
      p.pick = '';
      if (w === 'city') await saveSettings({ city: n });
      else if (w === 'prayer') await saveSettings({ prayer_city: n + 1 });
      else { const c = [...s.clocks]; c[Number(w.slice(5))] = n + 1; await saveSettings({ clocks: c }); }
    }
    else if (k === 'feeds-save' || k === 'feeds-clear') {
      const box = main.querySelector('#feeds'), status = main.querySelector('#feeds-status');
      if (k === 'feeds-clear') box.value = '';
      try { await invoke('save_feeds', { text: box.value }); status.textContent = box.value.trim() ? 'ذخیره شد. در حال دریافت رویدادها…' : 'تقویمی متصل نیست'; status.classList.remove('red'); }
      catch (err) { status.textContent = String(err); status.classList.add('red'); }
    }
    else if (k === 'sync-folder') invoke('choose_sync_folder');
    else if (k === 'check') invoke('check_update');
    else if (k === 'install') invoke('install_update');
    else if (k === 'theme') saveSettings({ theme: Number(i) });
    else if (k === 'method') saveSettings({ method: Number(i) });
    else if (k === 'refresh') { await invoke('refresh_fun'); refresh(); }
    else if (k === 'github') invoke('plugin:opener|open_url', { url: 'https://github.com/da3m0nz/RoozPod' });
    else if (k === 'quit') invoke('quit');
  };
};
