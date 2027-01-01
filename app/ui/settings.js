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
  ['wallpaper', 'والپیپر', 'image'],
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
      <div class="card rows">${[['پنجرهٔ کوچک', 0], ['کارت شناور', 1], ['کارت اعلان', 3], ['پنجرهٔ بزرگ', 2]].map(([n, k]) =>
        `<div class="row"><span class="nowrap">${n}</span>${segmented('opacity' + k, [[0, '۱۰۰٪'], [1, '۸۵٪'], [2, '۷۰٪'], [3, '۵۵٪']], k === 3 ? s.notice_opacity ?? 1 : s.opacity?.[k] || 0)}</div>`).join('')}</div>
      <p class="caption">با درصد کمتر، پنجره شیشه‌ای می‌شود و دسکتاپ محو از پشت آن دیده می‌شود.</p>`;
}

/** Saves a change to the settings; the page draws again when Rust sends "settings". */
async function saveSettings(change) {
  Object.assign(state.settings, change);
  await invoke('set_settings', { value: state.settings });
}

/** The eight themes as small swatches, in the current light or dark mode. */
// Themes that differ only in their colours share one tile, with a row of colour dots under it
// when chosen; the saved number of each stays the same, so nothing is moved.
const GRADIENT_NOTE = 'پس‌زمینه‌ای با طیف رنگ. رنگش را از دایره‌ها انتخاب کنید.';
const THEME_TILES = [
  { name: 'فصل', themes: [0] },
  { name: 'گرادیان', themes: [6, 1, 2, 3, 4], note: GRADIENT_NOTE, dot: 'gradient' },
  { name: 'کنتراست بالا', themes: [7, 9, 10, 11] },
  { name: 'سبک', themes: [8, 12, 13], named: true },   // its papers are close, so each dot is named
  { name: 'YoRHa', themes: [5] },   // the one English name, last
];
function themePicker(s) {
  const dark = document.documentElement.style.colorScheme === 'dark';
  const season = Math.floor((state.todayMonth - 1) / 3) & 3;
  const cur = s.theme || 0, open = THEME_TILES.find(t => t.themes.includes(cur)) || THEME_TILES[0];
  const swatch = (i, p, grad) => `<span class="swatch ${THEMES[i].sharp ? 'sharp' : ''}" style="background:${p.paper};border-color:${p.edge}${grad ? `;background-image:linear-gradient(135deg, ${p.paper} 35%, ${p.g})` : ''}">
        <i style="background:${p.surface};border-color:${p.edge}"><b style="background:${p.ink}"></b><b style="background:${p.muted}"></b></i>
        <em style="background:${p.accent}"></em><em style="background:${p.red}"></em></span>`;
  const grid = THEME_TILES.map(t => {
    const i = t === open ? cur : t.themes[0], on = t === open, p = palette(i, season, dark);
    return `<button class="theme-tile ${on ? 'on' : ''}" data-s="theme" data-i="${i}" role="radio" aria-checked="${on}" title="${esc(t.note || THEMES[i].note)}">
      ${swatch(i, p, t.dot === 'gradient')}<span class="theme-name">${esc(t.name)}${on ? icon('checkmark') : ''}</span></button>`;
  }).join('');
  // the chosen tile's colours: a gradient dot for «گرادیان», paper and ink halves for the others
  const dots = open.themes.length > 1 ? `<div class="grad-dots" role="radiogroup" aria-label="${esc('رنگ ' + open.name)}">${open.themes.map(i => {
    const p = palette(i, season, dark), on = i === cur, name = THEMES[i].dot || THEMES[i].name;
    const fill = open.dot === 'gradient' ? `linear-gradient(135deg, ${p.g} 15%, ${p.accent} 95%)` : `linear-gradient(135deg, ${p.paper} 50%, ${p.ink} 50%)`;
    const dot = `<button class="grad-dot ${on ? 'on' : ''}" data-s="theme" data-i="${i}" role="radio" aria-checked="${on}" aria-label="${esc(name)}" title="${esc(name)}" style="background:${fill}"></button>`;
    return open.named ? `<label class="dot-named">${dot}<span aria-hidden="true">${esc(name)}</span></label>` : dot;
  }).join('')}</div>` : '';
  return `<div class="theme-grid five" role="radiogroup" aria-label="تم">${grid}</div>${dots}
  <p class="caption">${esc(open.note || THEMES[cur].note)}</p>`;
}

// ---------- «والپیپر» (the app's wallpaper.rs does the work) ----------
const WALL_KINDS = [['nature', 'طبیعت', '#2F6B4A,#9CCB86'], ['city', 'شهر و معماری', '#3A3550,#C9875A'], ['space', 'فضا و نجوم', '#0B0F2E,#5B3C9E'],
  ['iran', 'ایران', '#0F5E7A,#E0A23B'], ['season', 'فصل جاری', '#5F7F9E,#DCE6EF'], ['minimal', 'مینیمال', '#D9D4C7,#F4F1EA'],
  ['abstract', 'انتزاعی و رنگی', '#B8326A,#F2A541'], ['neon', 'شب و نئون', '#120A2A,#E0359A'], ['games', 'بازی‌های ویدیویی', '#151A2C,#E2664C'],
  ['film', 'فیلم و سریال', '#1A1A1A,#B88A3B'], ['anime', 'انیمه و تصویرسازی', '#3B6FD2,#F3A6C8'], ['art', 'هنر کلاسیک', '#4A3520,#C9A66B']];
// the stored numbers (1 and 2 came first), in the order shown
const WALL_EVERY = [[0, 'هر روز'], [3, 'هر ۱۲ ساعت'], [1, 'هر ۶ ساعت'], [2, 'هر ساعت'], [4, 'هر ۳۰ دقیقه'], [5, 'هر ۱۵ دقیقه'], [6, 'هر ۵ دقیقه']];
// the date's colours: a few swatches and gradients made for text on photos
const WALL_SWATCHES = ['#FFFFFF', '#111111', '#E0A23B', '#E2664C', '#7FD3F7', '#9BE15D', '#F3A6C8', '#B9A6FF'];
const WALL_GRADS = [['غروب', '#FF7E5F', '#FEB47B'], ['شفق', '#43E97B', '#38F9D7'], ['اقیانوس', '#4FACFE', '#00F2FE'], ['یاسی', '#A18CD1', '#FBC2EB'],
  ['طلایی', '#F6D365', '#FDA085'], ['آتش', '#F83600', '#F9D423'], ['نئون', '#FF0080', '#7928CA'], ['یخ', '#E0EAFC', '#9CC8F5']];
const luma = hex => { const n = parseInt(String(hex).slice(1), 16) || 0; return ((n >> 16 & 255) * 0.299 + (n >> 8 & 255) * 0.587 + (n & 255) * 0.114) / 255; };
/** The date's ink: colours (one, or two for a gradient) and whether it is light, for the effect's opposite colour. */
function wallInk(o, dark) {
  const c = o.color || 0;
  if (c === 2) { const g = WALL_GRADS[o.grad || 0] || WALL_GRADS[0]; return { colors: [g[1], g[2]], light: (luma(g[1]) + luma(g[2])) / 2 > 0.5 }; }
  const one = c === 1 && /^#[0-9a-f]{6}$/i.test(o.hex || '') ? o.hex : dark ? '#FFFFFF' : '#111111';
  return { colors: [one], light: luma(one) > 0.5 };
}
const WALL_SIZES = [['Full HD', 1920, 1080], ['2K', 2560, 1440], ['4K', 3840, 2160], ['5K', 5120, 2880]];
const WALL_PICKS = { games: ['wall_games', 'بازی‌ها', () => WALL_GAMES], films: ['wall_films', 'فیلم‌ها و سریال‌ها', () => WALL_FILMS] };
state.wallPick = { games: { open: false, query: '' }, films: { open: false, query: '' } };
/** For matching: lower case, Arabic letters as Persian, no zero-width joiners or marks. */
const fold = t => String(t).toLowerCase().replace(/ي/g, 'ی').replace(/ك/g, 'ک').replace(/[\u200c\u064b-\u0652':.,!&\-]/g, '').replace(/\s+/g, ' ').trim();

function wallMenu(key, s) {
  const [field, , list] = WALL_PICKS[key], st = state.wallPick[key], chosen = s[field] || [];
  const q = fold(st.query);
  const hits = list().filter(([en, f]) => !q || fold(en).includes(q) || fold(f).includes(q));
  const free = st.query.trim() && (!hits.length || q.length >= 4) && !list().some(([en]) => fold(en) === q) ? `<button class="wall-opt" data-s="wall-add" data-k="${key}">
      <span class="wall-check">${icon('add')}</span><span class="grow-label"><b dir="auto">${esc(st.query.trim())}</b><span class="caption">افزودن همین نام</span></span></button>` : '';
  return free + hits.map(([en, f, y]) => { const on = chosen.includes(en);
    return `<button class="wall-opt ${on ? 'on' : ''}" role="option" aria-selected="${on}" data-s="wall-opt" data-k="${key}" data-v="${esc(en)}">
      <span class="wall-check">${on ? icon('checkmark') : ''}</span><span class="grow-label"><b dir="ltr">${esc(en)}</b><span class="caption">${esc(f)}</span></span><span class="caption">${fa(String(y))}</span></button>`; }).join('')
    || (free ? '' : '<div class="wall-more caption">چیزی پیدا نشد.</div>');
}
function wallPicker(key, title, s) {
  const [field, items] = WALL_PICKS[key], st = state.wallPick[key], chosen = s[field] || [];
  return `<h2 class="section">${title}</h2>
    <div class="card wall-pick ${st.open ? 'open' : ''}" data-pick="${key}"><div class="wall-chips">${chosen.map(g => `<span class="wall-chip" dir="ltr"><span>${esc(g)}</span><button data-s="wall-remove" data-k="${key}" data-v="${esc(g)}" aria-label="حذف ${esc(g)}">${icon('dismiss')}</button></span>`).join('')}</div>
      <label class="search-well slim wall-search">${icon('search')}<input dir="auto" data-pick-q="${key}" value="${esc(st.query)}" placeholder="جست‌وجو در ${items} یا باز کردن فهرست" aria-label="افزودن به ${title}" aria-expanded="${st.open}">
        <button class="wall-toggle" data-s="wall-toggle" data-k="${key}" aria-label="${st.open ? 'بستن فهرست' : 'باز کردن فهرست'}">${icon('chevron_down')}</button></label>
      ${st.open ? `<div class="wall-menu" role="listbox" aria-label="${items}">${wallMenu(key, s)}</div>` : ''}</div>`;
}
function wallpaperPage(s, info) {
  const w = info.wall || {}, c = w.current, kinds = s.wall_kinds || [], samples = info.samples || {};
  const tile = ([id, name, g]) => { const on = kinds.includes(id), img = samples[id];
    return `<button class="wall-kind ${on ? 'on' : ''}" data-s="wall-kind" data-i="${id}" role="radio" aria-checked="${on}">
      <span class="wall-thumb" style="background:${img ? `url(${img}) center / cover` : `linear-gradient(135deg,${g})`}">${on ? icon('checkmark') : ''}</span><span>${name}</span></button>`; };
  const ink = wallInk({ color: s.wall_date_color, hex: s.wall_date_hex, grad: s.wall_date_grad }, matchMedia('(prefers-color-scheme: dark)').matches);
  const fill = ink.colors.length === 2 ? `--fill:linear-gradient(${s.wall_date_cal === 1 ? 90 : 270}deg,${ink.colors[0]},${ink.colors[1]})` : `--fill:${ink.colors[0]}`;
  const stamp = s.wall_date ? `<span class="wall-stamp fx${s.wall_date_fx || 0} at${s.wall_date_pos || 0} ${s.wall_date_cal === 1 ? 'latin' : ''} ${ink.colors.length === 2 ? 'grad' : ''}" dir="${s.wall_date_cal === 1 ? 'ltr' : 'rtl'}" style="--k:${[1, 0.75, 0.5, 0.25][s.wall_date_size || 0]};${fill};--opp:${ink.light ? '0 0 0' : '255 255 255'}"><b>${esc(state.wallDay || '')}</b><small>${esc(state.wallYear || '')}</small></span>` : '';
  const status = w.status === 1 ? 'در حال دریافت عکس تازه…' : w.status === 2 ? 'دریافت انجام نشد. اتصال اینترنت را بررسی کنید.' : '';
  const sizeOf = (a, b) => `<span dir="ltr">${fa(String(a))} × ${fa(String(b))}</span>`;
  const today = c ? `<div class="wall-today">
      <div class="wall-preview" style="background:${w.thumb ? `url(${w.thumb}) center / cover` : 'var(--sunk)'}">${s.wall_date && s.wall_date_fx === 1 ? `<span class="wall-band ${(s.wall_date_pos || 0) < 2 ? 'low' : 'high'}" style="--k:${[1, 0.75, 0.5, 0.25][s.wall_date_size || 0]};--opp:${ink.light ? '0 0 0' : '255 255 255'}"></span>` : ''}${stamp}
        ${w.locked ? `<span class="wall-locked">${icon('lock_closed', true)} قفل</span>` : ''}</div>
      <div class="wall-bar"><span class="wall-about"><b class="t" dir="auto" title="${esc(c.title)}">${esc(c.title)}</b>
          <span class="caption">${w.locked ? 'قفل شده' : 'امروز'} | از ${esc(c.source)}${c.credit ? ` ـ <bdi>${esc(c.credit)}</bdi>` : ''} | ${sizeOf(c.w, c.h)}</span></span>
        <span class="wall-actions">
        <button class="btn round ${w.liked ? 'on' : ''}" data-s="wall-like" title="${w.liked ? 'دوست داشتم (این عکس پاک نمی‌شود)' : 'دوست دارم'}" aria-pressed="${!!w.liked}">${icon('heart', w.liked)}</button>
        <button class="btn round ${w.locked ? 'on' : ''}" data-s="wall-lock" title="${w.locked ? 'برداشتن قفل' : 'قفل کردن این والپیپر'}" aria-pressed="${!!w.locked}">${icon(w.locked ? 'lock_closed' : 'lock_open', w.locked)}</button>
        <button class="btn round" data-s="wall-save" title="ذخیره در پوشهٔ تصاویر">${icon('arrow_download')}</button>
        <button class="btn round" data-s="wall-reveal" title="نمایش فایل در پوشه">${icon('folder_open')}</button>
        <button class="btn round" data-s="wall-delete" title="حذف این عکس از رایانه">${icon('delete')}</button>
        </span></div>
      <div class="wall-steps"><button class="btn" data-s="wall-back" ${w.back && w.status !== 1 ? '' : 'disabled'}>${icon('arrow_right')} قبلی</button>
        <button class="btn" data-s="wall-next" ${w.status === 1 ? 'disabled' : ''}>${w.forward ? 'بعدی' : 'عکس تازه'} ${icon('arrow_left')}</button></div>
    </div>` : `<div class="card pad wall-empty">${icon('image')}<span>${s.wall ? (status || 'به‌زودی اولین عکس دریافت می‌شود.') : 'والپیپر روزانه را روشن کنید تا اولین عکس دریافت شود.'}</span></div>`;
  const note = state.wallNote || (w.locked ? 'قفل است: تا قفل را برندارید همین والپیپر می‌ماند.' : c ? status : '');
  const auto = w.screen?.[0] ? `اندازهٔ صفحهٔ من (${fa(String(w.screen[0]))} × ${fa(String(w.screen[1]))})` : 'اندازهٔ صفحهٔ من';
  const mb = (w.bytes || 0) / 1048576;
  return `<div class="card rows">${sw('wall', 'والپیپر روزانه', s.wall)}</div>
    <p class="caption">هر روز یک عکس تازه از دسته‌ای که انتخاب می‌کنید روی دسکتاپ گذاشته می‌شود.</p>
    ${today}
    <p class="caption ${w.status === 2 && !state.wallNote ? 'red' : ''}" id="wall-note" role="status">${esc(note)}</p>
    <h2 class="section">دسته</h2>
    <div class="wall-kinds" role="radiogroup" aria-label="دستهٔ والپیپر">${WALL_KINDS.map(tile).join('')}</div>
    ${kinds.includes('games') ? `${wallPicker('games', 'بازی‌های دلخواه', s)}<p class="caption">خالی بگذارید تا از همهٔ بازی‌ها انتخاب شود.</p>` : ''}
    ${kinds.includes('film') ? `${wallPicker('films', 'فیلم‌ها و سریال‌های دلخواه', s)}<p class="caption">خالی بگذارید تا از همهٔ فیلم‌ها و سریال‌ها انتخاب شود.</p>` : ''}
    <h2 class="section">نمایش</h2>
    <div class="card rows"><div class="row"><span>سبک</span>${segmented('wall_tone', [[0, 'همراه سیستم'], [1, 'روشن'], [2, 'تیره']], s.wall_tone || 0)}</div>
      <div class="row"><span>عوض شدن</span><select data-s="wall_every" aria-label="عوض شدن">
        ${WALL_EVERY.map(([v, n]) => `<option value="${v}" ${(s.wall_every || 0) === v ? 'selected' : ''}>${n}</option>`).join('')}</select></div>
      ${sw('wall_date', 'تاریخ امروز روی والپیپر', s.wall_date)}
      ${s.wall_date ? `<div class="row"><span>شکل تاریخ</span><select data-s="wall_date_style" aria-label="شکل تاریخ" dir="${s.wall_date_cal === 1 ? 'ltr' : 'rtl'}">
          ${(state.wallStyles || []).map(([a, b], i) => `<option value="${i}" ${(s.wall_date_style || 0) === i ? 'selected' : ''}>${esc(b ? `${a} / ${b}` : a)}</option>`).join('')}</select></div>
        <div class="row"><span>تقویم</span>${segmented('wall_date_cal', [[0, 'شمسی'], [1, 'میلادی (انگلیسی)']], s.wall_date_cal || 0)}</div>
        <div class="row"><span>جای تاریخ</span>${segmented('wall_date_pos', [[0, 'پایین راست'], [1, 'پایین چپ'], [2, 'بالا راست'], [3, 'بالا چپ']], s.wall_date_pos || 0)}</div>
        <div class="row"><span>اندازهٔ تاریخ</span>${segmented('wall_date_size', [[0, '۱۰۰٪'], [1, '۷۵٪'], [2, '۵۰٪'], [3, '۲۵٪']], s.wall_date_size || 0)}</div>
        <div class="row"><span>زیر تاریخ</span>${segmented('wall_date_fx', [[0, 'سایه'], [1, 'سایهٔ گرادیانت'], [2, 'دورخط']], s.wall_date_fx || 0)}</div>
        <div class="row"><span>رنگ تاریخ</span>${segmented('wall_date_color', [[0, 'همراه سیستم'], [1, 'رنگ دلخواه'], [2, 'گرادیانت']], s.wall_date_color || 0)}</div>
        ${s.wall_date_color === 1 ? `<div class="row wall-swatches" role="radiogroup" aria-label="رنگ تاریخ">${WALL_SWATCHES.map(c => { const on = (s.wall_date_hex || '').toUpperCase() === c;
          return `<button class="wall-swatch ${on ? 'on' : ''}" data-s="wall-hex" data-v="${c}" role="radio" aria-checked="${on}" aria-label="${c}" style="--c:${c}"></button>`; }).join('')}
          <label class="wall-swatch custom ${WALL_SWATCHES.includes((s.wall_date_hex || '').toUpperCase()) ? '' : 'on'}" title="رنگ دیگر" style="--c:${esc(s.wall_date_hex || '#FFFFFF')}">${icon('add')}<input type="color" data-s="wall_date_hex" value="${esc(s.wall_date_hex || '#FFFFFF')}" aria-label="رنگ دیگر"></label></div>` : ''}
        ${s.wall_date_color === 2 ? `<div class="row wall-grads" role="radiogroup" aria-label="گرادیانت تاریخ">${WALL_GRADS.map(([n, a, b], i) => { const on = (s.wall_date_grad || 0) === i;
          return `<button class="wall-grad ${on ? 'on' : ''}" data-s="wall-grad" data-i="${i}" role="radio" aria-checked="${on}" style="--a:${a};--b:${b}"><span></span>${n}</button>`; }).join('')}</div>` : ''}` : ''}
      <div class="row"><span>رزولوشن</span><select data-s="wall_res" aria-label="رزولوشن">
        <option value="0" ${!s.wall_res ? 'selected' : ''}>${auto}</option>
        ${WALL_SIZES.map(([n, a, b], i) => `<option value="${i + 1}" ${s.wall_res === i + 1 ? 'selected' : ''}>${n} ـ ${fa(String(a))} × ${fa(String(b))}</option>`).join('')}</select></div>
      ${sw('wall_fit', 'فقط عکس‌هایی که دست‌کم این رزولوشن را دارند', s.wall_fit)}</div>
    <h2 class="section">فایل‌ها</h2>
    <div class="card rows"><div class="row"><span class="grow-label stack">پوشهٔ والپیپرها<span class="caption">${fa(String(w.count || 0))} عکس | ${fa(mb < 10 ? mb.toFixed(1).replace('.', '٫') : String(Math.round(mb)))} مگابایت</span></span>
        <button class="link" data-s="wall-folder">باز کردن پوشه</button></div>
      <div class="row"><span class="grow-label stack">عکس‌های آماده برای روزهای بی‌اینترنت<span class="caption">هم برای روزهای بی‌اینترنت، هم تا دکمهٔ «بعدی» فوری عوض شود. ${fa(String(w.ahead || 0))} عکس آماده است.</span></span>${segmented('wall_ahead', [[0, 'هیچ'], [3, '۳'], [7, '۷'], [14, '۱۴']], s.wall_ahead ?? 7)}</div>
      <div class="row"><span>نگه داشتن عکس‌ها</span>${segmented('wall_keep', [[0, 'فقط امروز'], [1, '۳۰ روز اخیر'], [2, 'همه']], s.wall_keep ?? 1)}</div>
      <div class="row"><span class="grow-label stack">پاک کردن همهٔ عکس‌ها<span class="caption">والپیپر امروز و عکس‌های دوست‌داشتنی می‌مانند؛ ذخیره‌شده‌ها در پوشهٔ تصاویرند.</span></span>
        <button class="btn danger" data-s="wall-clear">پاک کردن</button></div></div>
    <p class="caption">عکس‌ها از Wallhaven، عکس روز Bing، موزهٔ هنر شیکاگو و موزهٔ متروپولیتن دریافت می‌شوند و منبع و نام هنرمند همین‌جا نوشته می‌شود. از رایانهٔ شما چیزی فرستاده نمی‌شود. تصویر بازی‌ها و فیلم‌ها مال سازندهٔ همان اثر است.</p>`;
}

/** The small window's page draws today's date on the picture (it has RoozPod's fonts). */
async function drawWallDate(job) {
  const img = new Image();
  img.src = job.data;
  await img.decode();
  // the picture filling the screen, as the desktop shows it: cropped to the screen's shape, then sized
  const w = job.w || img.naturalWidth, h = job.h || img.naturalHeight, k = [1, 0.75, 0.5, 0.25][job.size || 0];
  const big = Math.round(h * 0.055 * k), small = Math.round(h * 0.026 * k);
  const scale = Math.max(w / img.naturalWidth, h / img.naturalHeight);
  const sw_ = w / scale, sh = h / scale, sx = (img.naturalWidth - sw_) / 2, sy = (img.naturalHeight - sh) / 2;
  // Persian in Doran like the app's headings; English in Against with the year in Inter
  const head = job.latin ? `400 ${big}px Against` : `700 ${big}px Doran`, foot = job.latin ? `500 ${small}px Inter` : `500 ${small}px Vazirmatn`;
  // a font that fails to load falls back to another one rather than stopping the date
  await Promise.all([document.fonts.load(head), document.fonts.load(foot)].map(p => p.catch(() => null)));
  const cv = document.createElement('canvas');
  cv.width = w; cv.height = h;
  const g = cv.getContext('2d');
  g.imageSmoothingQuality = 'high';
  g.drawImage(img, sx, sy, sw_, sh, 0, 0, w, h);
  // the corner chosen; at the bottom above the taskbar and the Dock, at the top below the menu bar.
  // English lines start at the left, Persian ones at the right, wherever the block sits.
  g.font = head; const w1 = g.measureText(job.day).width;
  g.font = foot; const w2 = job.year ? g.measureText(job.year).width : 0;
  const block = Math.max(w1, w2), right = (job.pos || 0) % 2 === 0, bottom = (job.pos || 0) < 2, atBottom = bottom;
  const mx = Math.round(w * 0.035), left = right ? w - mx - block : mx;
  const gap = small * 1.5;
  const y1 = bottom ? h - Math.round(h * 0.11) - (job.year ? gap : 0) : Math.round(h * 0.07) + big * 0.8;
  const x = job.latin ? left : left + block;
  const ink = wallInk(job, job.dark), opposite = ink.light ? '0,0,0' : '255,255,255';
  // under the text: 1 a band across the whole picture, dark at the edge the date sits on and
  // fading to nothing a little past the text (light instead under dark text)
  if (job.fx === 1) {
    const top = y1 - big * 0.85, bottom = y1 + (job.year ? gap : 0) + small * 0.35;
    // at least the half of the picture nearest the date, like a poster's caption
    const reach = Math.max(h * 0.5, (atBottom ? h - top : bottom) + big * 4);
    const [y0, yEdge] = atBottom ? [Math.max(0, h - reach), h] : [Math.min(h, reach), 0];
    const band = g.createLinearGradient(0, y0, 0, yEdge);
    band.addColorStop(0, `rgba(${opposite},0)`); band.addColorStop(0.35, `rgba(${opposite},.3)`); band.addColorStop(0.7, `rgba(${opposite},.68)`); band.addColorStop(1, `rgba(${opposite},.9)`);
    g.fillStyle = band; g.fillRect(0, Math.min(y0, yEdge), w, Math.abs(yEdge - y0));
  }
  g.direction = job.latin ? 'ltr' : 'rtl'; g.textAlign = job.latin ? 'left' : 'right';
  if (ink.colors.length === 2) {
    // the gradient runs from where the line starts: the left in English, the right in Persian
    const gr = job.latin ? g.createLinearGradient(left, 0, left + block, 0) : g.createLinearGradient(left + block, 0, left, 0);
    gr.addColorStop(0, ink.colors[0]); gr.addColorStop(1, ink.colors[1]); g.fillStyle = gr;
  } else g.fillStyle = ink.colors[0];
  if (job.fx === 0 || job.fx == null) { g.shadowColor = `rgba(${opposite},.45)`; g.shadowBlur = Math.round(h * 0.012 * Math.max(k, 0.5)); g.shadowOffsetY = Math.round(h * 0.002); }
  const line = (text, font, y, alpha) => {
    g.font = font; g.globalAlpha = alpha;
    // 2 an outline in the opposite colour, under the fill
    if (job.fx === 2) { g.lineJoin = 'round'; g.strokeStyle = `rgb(${opposite})`; g.lineWidth = Math.max(1.5, parseFloat(font.split(' ')[1]) * 0.09); g.strokeText(text, x, y); }
    g.fillText(text, x, y);
  };
  line(job.day, head, y1, 1);
  if (job.year) line(job.year, foot, y1 + gap, 0.85);
  const blob = await new Promise(r => cv.toBlob(r, 'image/jpeg', 0.92));
  const data = await new Promise(r => { const f = new FileReader(); f.onload = () => r(f.result); f.readAsDataURL(blob); });
  await invoke('wall_dated', { id: job.id, j: job.j, data, key: job.key });
}

// «پنهان کردن با کلیدواژه»: words that hide events, releases and «امروز در تاریخ» (holidays stay)
const MUTE_SUGGEST = ['اسلام', 'جمهوری اسلامی', 'ولادت', 'شهادت', 'حضرت', 'آیت‌الله'];
function mutedCard(s) {
  const list = s.muted || [], left = MUTE_SUGGEST.filter(w => !list.includes(w));
  return `<h2 class="section">پنهان کردن با کلیدواژه</h2>
    <div class="card pad mute-box">
      ${list.length ? `<div class="wall-chips">${list.map(w => `<span class="wall-chip"><span dir="auto">${esc(w)}</span><button data-s="mute-remove" data-v="${esc(w)}" aria-label="حذف ${esc(w)}">${icon('dismiss')}</button></span>`).join('')}</div>` : ''}
      <div class="mute-add"><label class="search-well slim">${icon('add')}<input id="mute-q" dir="auto" placeholder="یک کلیدواژه بنویسید" aria-label="کلیدواژهٔ تازه"></label>
        <button class="btn" data-s="mute-type">افزودن</button></div>
      ${left.length ? `<div class="mute-suggest"><span class="caption">پیشنهاد:</span>${left.map(w => `<button class="mute-pill" data-s="mute-add" data-v="${esc(w)}">${icon('add')}${esc(w)}</button>`).join('')}</div>` : ''}
    </div>
    <p class="caption">رویدادها، تاریخ انتشارها و «امروز در تاریخ» که یکی از این کلمه‌ها را دارند نمایش داده نمی‌شوند. تعطیلات رسمی همیشه با نام خودشان می‌مانند.</p>`;
}
function addMuted(word) {
  const w = String(word || '').trim(), list = [...(state.settings.muted || [])];
  if (!w || list.includes(w)) return;
  state.keepScroll = true;
  return saveSettings({ muted: [...list, w] });
}

/** The keyboard shortcuts, one row each: what it does, then its keys in small boxes. */
function shortcutList() {
  const cmd = IS_MAC ? '⌘' : 'Ctrl', ctl = IS_MAC ? '⌃' : 'Ctrl', alt = IS_MAC ? '⌥' : 'Alt', shift = IS_MAC ? '⇧' : 'Shift';
  const keys = list => `<span class="keys" dir="ltr">${list.map(k => k === 'to' ? '<span class="key-to">تا</span>' : `<kbd>${k}</kbd>`).join('<span class="key-plus">+</span>').replace(/<span class="key-plus">\+<\/span>(<span class="key-to">)/, '$1').replace(/(تا<\/span>)<span class="key-plus">\+<\/span>/, '$1')}</span>`;
  const rows = [['باز کردن تقویم', [ctl, alt, 'R']], ['پنجرهٔ کامل', [ctl, alt, shift, 'R']], ['رفتن به بخش‌ها', [cmd, '1', 'to', '6']],
    ['جست‌وجو', [cmd, 'F']], ['رفتن به امروز', [cmd, 'T']], ['یادداشت تازه', [cmd, 'N']], ['تنظیمات', [cmd, ',']]];
  return `<div class="card rows shortcut-list">${rows.map(([n, k]) => `<div class="row"><span>${n}</span>${keys(k)}</div>`).join('')}</div>`;
}

const prefs = {
  wallpaper: (s, info) => wallpaperPage(s, info),
  general(s, info) {
    const key = IS_MAC ? '⌃⌥R' : 'Ctrl + Alt + R';
    return `<h2 class="section">ظاهر</h2>
      <div class="card rows"><div class="row"><span class="nowrap">حالت نمایش</span>${segmented('appearance', [[0, 'سیستم'], [1, 'روشن'], [2, 'تیره']], s.appearance)}</div>
        <div class="row"><span class="grow-label stack">اندازهٔ رابط<span class="caption">با ${IS_MAC ? '⌘' : 'Ctrl'} و + یا − هم عوض می‌شود. «خودکار» روی صفحه‌های 4K با مقیاس ۱۰۰٪ بزرگ‌تر نشان می‌دهد.</span></span>
          <select data-s="ui_zoom" aria-label="اندازهٔ رابط">${UI_ZOOMS.map(z => `<option value="${z}" ${(s.ui_zoom || 0) === z ? 'selected' : ''}>${z ? fa(String(z)) + '٪' : 'خودکار'}</option>`).join('')}</select></div>
</div>
      <h2 class="section">تم</h2>${themePicker(s)}
      ${THEMES[s.theme || 0]?.lite ? '' : glassRows(s)}
      <h2 class="section">کارت شناور</h2>
      <div class="card rows"><div class="row range-row"><span class="nowrap">نمایش پس از</span>
        <input type="range" min="0.5" max="10" step="0.5" value="${s.hover_delay || 1}" data-s="hover_delay" aria-label="ثانیه‌های ماندن موس روی آیکون" style="--at:${((s.hover_delay || 1) - 0.5) / 9.5 * 100}%">
        <b class="range-value" id="hover-delay">${secs(s.hover_delay || 1)} ثانیه</b></div></div>
      <p class="caption">مدتی که موس باید روی آیکون روزپاد در ${info.mac ? 'نوار منو' : 'نوار وظیفه'} بماند تا کارت امروز نمایش داده شود.</p>
      ${info.mac ? `<h2 class="section">نوار منو</h2>
      <div class="card rows"><div class="row"><span>کنار آیکون</span>${segmented('bar_extra', [[0, 'هیچ'], [1, 'ساعت دوم'], [2, 'اذان بعدی']], s.bar_extra || 0)}</div></div>` : ''}
      <h2 class="section">واحدها</h2>
      <div class="card rows"><div class="row"><span>پول</span>${segmented('rial', [[0, 'تومان'], [1, 'ریال']], s.rial ? 1 : 0)}</div>
        <div class="row"><span>دما</span>${segmented('fahrenheit', [[0, 'سلسیوس °C'], [1, 'فارنهایت °F']], s.fahrenheit ? 1 : 0)}</div>
        <div class="row"><span>ساعت</span>${segmented('hour12', [[0, '۲۴ ساعته'], [1, '۱۲ ساعته']], s.hour12 ? 1 : 0)}</div></div>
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
      <h2 class="section">دادهٔ آفلاین</h2>${offlineCard(s, info.offline)}
      <h2 class="section">میانبرها</h2>${shortcutList()}`;
  },
  calendars(s) {
    const m = s.mask, events = bit(m, 3);
    const group = (title, list) => `<h2 class="section">${title}</h2><div class="card rows">${list.join('')}</div>`;
    return group('نمایش تاریخ', [0, 1, 2].map(i => sw('bit' + i, OPTION_NAMES[i], bit(m, i))))
      + group('نام ماه‌ها', [sw('bit11', OPTION_NAMES[11], bit(m, 11)),
        `<div class="row"><span>ماه‌های میلادی</span>${segmented('english', [[1, 'جولای، آگوست'], [0, 'ژوئیه، اوت']], bit(m, 12) ? 1 : 0)}</div>`])
      + group('تعطیلات و آسمان', [sw('bit7', OPTION_NAMES[7], bit(m, 7)), sw('sky', OPTION_NAMES[13], !bit(m, 13))])
      + group('رویدادها', [sw('bit3', OPTION_NAMES[3], events), ...[8, 4, 5, 6, 9, 10].map(i => sw('bit' + i, OPTION_NAMES[i], bit(m, i), events)), sw('history', 'امروز در تاریخ، از ویکی‌پدیا', s.history !== false)])
      + mutedCard(s)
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
      <p class="caption">تقویم فارسی برای ویندوز و مک.<br>این نرم‌افزار آزاد است و تحت مجوز GPL نسخهٔ ۳ منتشر می‌شود.</p>
      <p class="caption">© YoRHa Software ـ طراحی: Da3m0nZ</p></div>
      <h2 class="section">به‌روزرسانی</h2>
      <div class="card rows">${sw('update_check', 'بررسی خودکار نسخهٔ تازه', s.update_check)}
        <div class="row"><span class="grow-label caption ${u.state === 3 || u.state === 5 ? 'red' : ''}" role="status">${status || 'هنوز بررسی نشده است.'}</span>
          ${u.state === 7 || u.state === 5 ? `<button class="btn prominent" data-s="install">دریافت و نصب ${u.state === 7 ? 'نسخهٔ ' + v : ''}</button>`
            : u.state === 1 || u.state === 4 ? '' : '<button class="link" data-s="check">بررسی الآن</button>'}</div></div>
      <h2 class="section">پیام‌ها</h2>
      <div class="card rows">${sw('messages', 'پیام‌های روزپاد', s.messages !== false)}</div>
      <p class="caption">گاهی پیام کوتاهی از سازندهٔ روزپاد، مثل تبریک یک مناسبت. فقط یک فایل عمومی از GitHub خوانده می‌شود و چیزی از رایانهٔ شما فرستاده نمی‌شود.</p>
      <h2 class="section">نرم‌افزارها و داده‌های آزاد</h2>
      <div class="card rows credits">${CREDITS.map(([n, l, w]) => `<div class="row"><span class="grow-label">${n}<span class="caption">${w}</span></span><span class="caption" dir="ltr">${l}</span></div>`).join('')}</div>
      <button class="btn wide-btn" data-s="github">صفحهٔ روزپاد در GitHub</button>
      <button class="btn wide-btn danger" data-s="quit">خروج از روزپاد</button>
      <button class="btn wide-btn subtle-danger" data-s="uninstall">حذف روزپاد از این رایانه</button>`;
  },
};

/** What is kept for days without internet, and a button to renew it all. */
function offlineCard(s, o) {
  if (!o) return '';
  const days = n => `${fa(String(n))} روز`;
  const ago = o.updated == null ? 'هنوز دریافت نشده' : o.updated < 2 ? 'همین الان' : o.updated < 120 ? `${fa(String(o.updated))} دقیقه پیش`
    : o.updated < 2880 ? `${fa(String(Math.floor(o.updated / 60)))} ساعت پیش` : `${fa(String(Math.floor(o.updated / 1440)))} روز پیش`;
  const mb = o.bytes / 1048576, size = mb < 10 ? fa(mb.toFixed(1)).replace('.', '٫') : fa(String(Math.round(mb)));
  const row = (k, v) => `<div class="row"><span class="grow-label">${k}</span><span class="caption">${v}</span></div>`;
  return `<div class="card rows offline-rows">
    ${s.weather ? row('آب‌وهوا', o.forecast ? `پیش‌بینی ${days(o.forecast)}${o.normal ? ` + هوای معمول ${days(o.normal)}` : ''}` : 'هنوز دریافت نشده') : ''}
    ${s.history !== false ? row('امروز در تاریخ', o.history ? `${days(o.history)} آماده` : 'هنوز دریافت نشده') : ''}
    ${s.wall ? row('والپیپر', `${fa(String(o.pictures))} عکس آماده`) : ''}
    <div class="row"><span class="grow-label caption" role="status">${state.offlineBusy ? 'در حال به‌روزرسانی…' : `آخرین به‌روزرسانی: ${ago} | ${size} مگابایت`}</span>
      ${state.offlineBusy ? '' : '<button class="link" data-s="offline-refresh">به‌روزرسانی الان</button>'}</div></div>
  <p class="caption">روزپاد هر روز که اینترنت هست این‌ها را در پس‌زمینه دریافت می‌کند تا در قطعی اینترنت هم کار کند. تقویم، مناسبت‌ها، اوقات شرعی و یادآورها همیشه بدون اینترنت کار می‌کنند. اگر اینترنت چند روز قطع باشد، آب‌وهوا تا ۱۶ روز از پیش‌بینی و بعد از آن از میانگین سال‌های گذشته نشان داده می‌شود.</p>`;
}

async function wallClick(k, b, main) {
  const s = state.settings, key = b.dataset.k, field = key && WALL_PICKS[key][0];
  const note = t => { state.wallNote = t; clearTimeout(state.wallNoteTimer); state.wallNoteTimer = setTimeout(() => { state.wallNote = ''; }, 6000); };
  if (k === 'wall-kind') {
    // one kind at a time
    if ((s.wall_kinds || []).length === 1 && s.wall_kinds[0] === b.dataset.i) return;
    return saveSettings({ wall_kinds: [b.dataset.i] });
  }
  if (k === 'wall-toggle') { const st = state.wallPick[key]; st.open = !st.open; if (!st.open) st.query = ''; return refresh(); }
  if (k === 'wall-opt' || k === 'wall-remove' || k === 'wall-add') {
    const v = k === 'wall-add' ? state.wallPick[key].query.trim() : b.dataset.v, list = [...(s[field] || [])];
    const at = list.indexOf(v);
    if (at >= 0) list.splice(at, 1); else list.push(v);
    if (k === 'wall-add') state.wallPick[key].query = '';
    Object.assign(state.settings, { [field]: list });
    await invoke('set_settings', { value: state.settings });
    // keep the list open where it is: only the chips and the rows change
    const card = main.querySelector(`.wall-pick[data-pick="${key}"]`);
    const menu = card?.querySelector('.wall-menu'), top = menu?.scrollTop;
    const fresh = document.createElement('div'); fresh.innerHTML = wallPicker(key, '', state.settings);
    card?.replaceWith(fresh.querySelector('.wall-pick'));
    const m2 = main.querySelector(`.wall-pick[data-pick="${key}"] .wall-menu`); if (m2 && top) m2.scrollTop = top;
    return;
  }
  if (k === 'wall-next') await invoke('wall_next');
  else if (k === 'wall-back') await invoke('wall_back');
  else if (k === 'wall-hex') { state.keepScroll = true; return saveSettings({ wall_date_hex: b.dataset.v }); }
  else if (k === 'wall-grad') { state.keepScroll = true; return saveSettings({ wall_date_grad: Number(b.dataset.i) }); }
  else if (k === 'wall-lock') note(await invoke('wall_lock') ? 'قفل شد: تا قفل را برندارید همین والپیپر می‌ماند.' : 'قفل برداشته شد. والپیپر دوباره سر وقتش عوض می‌شود.');
  else if (k === 'wall-like') note(await invoke('wall_like') ? 'این عکس هنگام پاک کردن می‌ماند.' : '');
  else if (k === 'wall-save') { try { const p = await invoke('wall_save'); note('در پوشهٔ تصاویر، زیر RoozPod، ذخیره شد.'); } catch (e) { note('ذخیره نشد.'); } }
  else if (k === 'wall-reveal') invoke('wall_reveal');
  else if (k === 'wall-folder') invoke('wall_open_folder');
  else if (k === 'wall-delete') await invoke('wall_delete');
  else if (k === 'wall-clear') { await invoke('wall_clear'); note('پاک شد.'); }
  refresh();
}

const CREDITS = [
  ['Tauri', 'MIT / Apache-2.0', 'پنجره‌ها و برنامه'], ['Tiptap', 'MIT', 'ویرایشگر یادداشت'], ['Fluent UI System Icons', 'MIT', 'نمادها'],
  ['Meteocons', 'MIT', 'نمادهای آب‌وهوا'], ['Vazirmatn', 'OFL-1.1', 'قلم متن'], ['Doran', '', 'قلم عنوان‌ها'],
  ['Open-Meteo', 'CC BY 4.0', 'پیش‌بینی آب‌وهوا و کیفیت هوا'], ['WAQI (aqicn.org)', '', 'ایستگاه‌های سنجش هوا'],
  ['ویکی‌پدیای فارسی', 'CC BY-SA 4.0', 'امروز در تاریخ'], ['TMDB، IGDB، Wikidata', '', 'تاریخ انتشار آثار'],
  ['rrule، chrono-tz، ureq، serde', 'MIT / Apache-2.0', 'تقویم‌های شخصی و اینترنت'],
  ['Wallhaven', '', 'والپیپرها (حق هر تصویر با صاحب آن است)'], ['Inter', 'OFL-1.1', 'سال در تاریخ انگلیسی روی والپیپر'], ['Against (177studio)', 'با اجازهٔ سازنده', 'قلم تاریخ انگلیسی روی والپیپر'], ['موزهٔ هنر شیکاگو، موزهٔ متروپولیتن', 'CC0', 'نقاشی‌های هنر کلاسیک'], ['Bing', '', 'عکس روز برای طبیعت و شهر'],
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

// The large window has the wallpaper as a page of its own in the sidebar; the small window keeps it in the settings.
pages.wallpaper = main => { state.pref.section = 'wallpaper'; state.pref.pick = ''; return pages.settings(main, true); };

pages.settings = async function (main, alone = false) {
  const s = state.settings, p = state.pref;
  if (wide && !alone && p.section === 'wallpaper') p.section = 'general';
  const info = await invoke('settings_info');
  info.sync = await invoke('sync_info');
  [info.qibla, info.update] = await Promise.all([invoke('qibla'), invoke('update_info')]);
  if (p.section === 'wallpaper') {
    let dates;
    [info.wall, info.samples, dates] = await Promise.all([invoke('wall_info'), invoke('wall_samples'), invoke('wall_stamp_text', { style: s.wall_date_style || 0, cal: s.wall_date_cal || 0 })]);
    [state.wallDay, state.wallYear] = dates[0];
    state.wallStyles = dates.slice(1);
  }
  if (wide && !p.section) p.section = 'general';
  if (p.section === 'general') info.offline = await invoke('offline_info');
  state.feedCount = (await invoke('feeds_info')).count;
  const title = p.pick === 'feeds' ? 'تقویم‌های شخصی' : p.pick ? 'انتخاب شهر' : p.section ? SECTIONS.find(x => x[0] === p.section)[1] : 'تنظیمات';
  const body = p.pick === 'feeds' ? await feedsPage() : p.pick ? cityPicker(s, info) : p.section ? prefs[p.section](s, info)
    : `<div class="card rows">${SECTIONS.map(([id, name, ic]) => `<button class="row nav" data-s="section" data-i="${id}">${icon(ic)}<span class="grow-label">${name}</span>${icon('chevron_left')}</button>`).join('')}</div>`;
  const back = alone ? '' : p.pick || (!wide && p.section) || !wide
    ? `<button class="btn round" data-s="back" title="بازگشت" aria-label="بازگشت">${icon('chevron_right')}</button>` : '';
  const head = `<div class="page-head">${back}<h1 class="heading">${title}</h1></div>`;
  main.innerHTML = alone
    ? `<section class="prefs wall-page">${head}${body}</section>`
    : wide
    ? `<div class="tools"><nav class="card tool-list" aria-label="بخش‌های تنظیمات">${SECTIONS.filter(x => x[0] !== 'wallpaper').map(([id, name, ic]) =>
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
    else if (seg.dataset.seg === 'opacity3') saveSettings({ notice_opacity: e.detail });
    else if (seg.dataset.seg.startsWith('opacity')) { const o = [...(s.opacity || [0, 0, 0])]; o[Number(seg.dataset.seg.slice(7))] = e.detail; saveSettings({ opacity: o }); }
    else if (seg.dataset.seg === 'bar_extra') saveSettings({ bar_extra: e.detail });
    else if (seg.dataset.seg === 'rial') saveSettings({ rial: e.detail === 1 });
    else if (seg.dataset.seg === 'fahrenheit') saveSettings({ fahrenheit: e.detail === 1 });
    else if (seg.dataset.seg === 'hour12') saveSettings({ hour12: e.detail === 1 });
    else if (['wall_tone', 'wall_keep', 'wall_ahead', 'wall_date_cal', 'wall_date_pos', 'wall_date_size', 'wall_date_fx', 'wall_date_color'].includes(seg.dataset.seg)) { state.keepScroll = true; saveSettings({ [seg.dataset.seg]: e.detail }); }
    else if (seg.dataset.seg === 'hanafi') saveSettings({ hanafi: e.detail === 1 });
    else if (seg.dataset.seg === 'english') saveSettings({ mask: e.detail ? s.mask | 1 << 12 : s.mask & ~(1 << 12) });
  });
  main.onkeydown = e => { if (e.target.id === 'mute-q' && e.key === 'Enter') { e.preventDefault(); addMuted(e.target.value); } };
  main.oninput = e => {
    const pk = e.target.dataset.pickQ;
    if (pk) {
      // the list follows what is typed, without drawing the page again (the caret stays)
      const st = state.wallPick[pk]; st.query = e.target.value; st.open = true;
      const card = e.target.closest('.wall-pick');
      let menu = card.querySelector('.wall-menu');
      if (!menu) { menu = document.createElement('div'); menu.className = 'wall-menu'; menu.setAttribute('role', 'listbox'); card.append(menu); card.classList.add('open'); }
      menu.innerHTML = wallMenu(pk, state.settings);
      return;
    }
    if (e.target.dataset.s !== 'hover_delay') return;
    const v = Number(e.target.value);
    e.target.style.setProperty('--at', (v - 0.5) / 9.5 * 100 + '%');
    main.querySelector('#hover-delay').textContent = `${secs(v)} ثانیه`;
  };
  main.onchange = async e => {
    const k = e.target.dataset.s;
    if (!k) return;
    if (k === 'hover_delay') { state.keepScroll = true; return saveSettings({ hover_delay: Number(e.target.value) }); }
    if (k === 'wall_date_hex') { state.keepScroll = true; return saveSettings({ wall_date_hex: e.target.value.toUpperCase() }); }
    if (k === 'wall_res' || k === 'wall_date_style' || k === 'wall_every' || k === 'ui_zoom') { state.keepScroll = true; return saveSettings({ [k]: Number(e.target.value) }); }
    if (['wall', 'wall_date', 'wall_fit'].includes(k)) { state.keepScroll = true; return saveSettings({ [k]: e.target.checked }); }
    const on = e.target.checked;
    if (k === 'sync') { await invoke('set_sync', { on }); return; }
    if (k === 'autostart') { e.target.checked = await invoke('set_autostart', { on }); return; }
    if (['hotkeys', 'close_outside', 'adhan', 'meeting_alert', 'show_clocks', 'weather', 'weather_alert', 'prayers', 'update_check', 'messages', 'history'].includes(k)) { state.keepScroll = true; return saveSettings({ [k]: on }); }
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
    else if (k.startsWith('wall')) { state.keepScroll = true; await wallClick(k, b, main); }
    else if (k === 'mute-add') await addMuted(b.dataset.v);
    else if (k === 'mute-type') await addMuted(main.querySelector('#mute-q')?.value);
    else if (k === 'mute-remove') { state.keepScroll = true; await saveSettings({ muted: (s.muted || []).filter(w => w !== b.dataset.v) }); }
    else if (k === 'sync-folder') invoke('choose_sync_folder');
    else if (k === 'check') invoke('check_update');
    else if (k === 'offline-refresh') {
      invoke('offline_refresh'); state.offlineBusy = true; state.keepScroll = true; refresh();
      setTimeout(() => { state.offlineBusy = false; if (state.page === 'settings') { state.keepScroll = true; refresh(); } }, 8000);
    }
    else if (k === 'install') invoke('install_update');
    else if (k === 'theme') saveSettings({ theme: Number(i) });
    else if (k === 'method') saveSettings({ method: Number(i) });
    else if (k === 'refresh') { await invoke('refresh_fun'); refresh(); }
    else if (k === 'github') invoke('plugin:opener|open_url', { url: 'https://github.com/da3m0nz/RoozPod' });
    else if (k === 'quit') invoke('quit');
    else if (k === 'uninstall') invoke('uninstall_app').catch(err => console.error(err));
  };
};
