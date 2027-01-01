// RoozPod 2's interface. The Rust side (app/src-tauri) builds each view from the
// calendar engine; this file only draws them and handles input.
'use strict';

const tauri = window.__TAURI__;
const invoke = (cmd, args) => tauri.core.invoke(cmd, args);
/** Listens for an event sent to this window only (tauri.event.listen also hears those sent to the others). */
const own = (name, fn) => tauri.webviewWindow.getCurrentWebviewWindow().listen(name, fn);
const label = new URLSearchParams(location.search).get('window') || 'board';
const wide = label === 'full';
/** A sticky note or a widget on the desktop. */
const desk = /^(sticky|widget)-/.test(label);
document.documentElement.dataset.os = /Mac/.test(navigator.userAgent) ? 'mac' : /Windows/.test(navigator.userAgent) ? 'win' : 'linux';
// the web view's own menu (Back, Refresh, Print…) means nothing here, in any window: only text
// fields keep theirs (cut, copy, paste)
document.addEventListener('contextmenu', e => { if (!e.target.closest?.('input, textarea, [contenteditable="true"], [contenteditable=""]')) e.preventDefault(); });
document.body.className = wide ? 'full' : label === 'hover' ? 'board hover' : label === 'notice' ? 'notice' : label === 'menu' ? 'menu' : desk ? 'desk' : 'board';
// the small and large windows and the hover card start hidden: they settle in when they first show
if (['board', 'full', 'hover'].includes(label)) document.body.classList.add('pre');
/** The window has shown: its page settles into place (after a frame in the hidden pose). */
function settle() {
  let done = false;
  const go = () => { if (!done) { done = true; document.body.classList.remove('pre', 'leaving'); } };
  requestAnimationFrame(() => requestAnimationFrame(go));
  setTimeout(go, 90);   // a just-shown window may not get frames at once
}

const state = {
  today: 0,
  day: 0,          // the selected day (Julian Day Number)
  week: false,     // week view
  page: 'month',
  settings: null,
};

// ---------- helpers ----------
/** Latin digits, for the Gregorian dates. */
const latin = s => String(s).replace(/[۰-۹]/g, d => d.charCodeAt(0) - 0x06f0).replace(/[٠-٩]/g, d => d.charCodeAt(0) - 0x0660);
const fa = n => String(n).replace(/\d/g, d => '۰۱۲۳۴۵۶۷۸۹'[d]);
const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
const icon = (name, filled) => `<span class="icon" style="--src:url(assets/icons/${name}_20_${filled ? 'filled' : 'regular'}.svg)"></span>`;
const WEEKDAYS = ['شنبه', 'یکشنبه', 'دوشنبه', 'سه‌شنبه', 'چهارشنبه', 'پنجشنبه', 'جمعه'];
const SHORT = ['ش', 'ی', 'د', 'س', 'چ', 'پ', 'ج'];

// ---------- colours: eight solid themes, each light and dark ----------
// No blur and no see-through panels: one paper colour, solid surfaces and thin edges.
// Every theme gives the same few colours; the rest are mixed from them in style.css.
//   paper: the window, surface: cards and controls, sunk: the sidebar,
//   edge: hairlines, ink/muted/faint: text, accent and on (text on the accent), red: holidays.
const THEMES = [
  { name: 'فصل', note: 'رنگ تأکید با فصل عوض می‌شود.',
    light: { g: '#E9DCC4', paper: '#F2F1EC', surface: '#FFFFFF', sunk: '#E9E7E0', edge: '#D9D6CC', ink: '#1F1E1C', muted: '#6E6D66', faint: '#A8A59C', red: '#B04028' },
    dark: { g: '#2A2216', paper: '#14140F', surface: '#1F1E1C', sunk: '#191915', edge: '#34322D', ink: '#EDE9E1', muted: '#A39D94', faint: '#6F6A63', red: '#EF8070' } },
  { name: 'ساده', note: 'سفید و سیاه خالص با یک قرمز تیره.',
    light: { g: '#ECECEC', paper: '#FFFFFF', surface: '#FFFFFF', sunk: '#F5F5F5', edge: '#E3E3E3', ink: '#111111', muted: '#666666', faint: '#A6A6A6', accent: '#A4161A', on: '#FFFFFF', red: '#A4161A' },
    dark: { g: '#1B1B1B', paper: '#0B0B0B', surface: '#161616', sunk: '#111111', edge: '#2A2A2A', ink: '#F2F2F2', muted: '#9A9A9A', faint: '#616161', accent: '#F0625C', on: '#0B0B0B', red: '#F0625C' } },
  { name: 'فیروزه', note: 'لاجوردی و فیروزه‌ای کاشی ایرانی.',
    light: { g: '#C2DAF0', paper: '#E3EEEE', surface: '#F6FBFA', sunk: '#D5E5E5', edge: '#BFD5D6', ink: '#122B33', muted: '#4B656C', faint: '#89A2A7', accent: '#1F4E8C', on: '#FFFFFF', red: '#B04028' },
    dark: { g: '#0C3142', paper: '#0D1726', surface: '#142236', sunk: '#101C2E', edge: '#24364F', ink: '#E8EEF5', muted: '#93A3B8', faint: '#5D6E86', accent: '#4FC7C0', on: '#0D1726', red: '#F08A78' } },
  { name: 'شب', note: 'سرمه‌ای عمیق با طلایی.',
    light: { g: '#EADFC2', paper: '#DFE4EF', surface: '#F4F6FB', sunk: '#D2D8E6', edge: '#BDC6D8', ink: '#141C2B', muted: '#535D72', faint: '#8F99AD', accent: '#7A5600', on: '#FFFFFF', red: '#B04028' },
    dark: { g: '#25234D', paper: '#0E1422', surface: '#161E30', sunk: '#121929', edge: '#273248', ink: '#EDF0F7', muted: '#97A1B6', faint: '#5D6880', accent: '#E0A23B', on: '#0E1422', red: '#F08A78' } },
  { name: 'باغ', note: 'سبز آرام روی کاغذ مریم‌گلی.',
    light: { g: '#E5ECC2', paper: '#DFEAD9', surface: '#F5F9F1', sunk: '#D1DFC9', edge: '#BACDB0', ink: '#18241A', muted: '#516355', faint: '#8EA090', accent: '#2F6B40', on: '#FFFFFF', red: '#B04028' },
    dark: { g: '#0F3220', paper: '#121814', surface: '#1A221C', sunk: '#161D18', edge: '#2C382F', ink: '#E6EEE7', muted: '#98A79B', faint: '#5F6D62', accent: '#7CC48F', on: '#121814', red: '#EF8070' } },
  { name: 'YoRHa', note: 'خاکی و قهوه‌ای، با گوشه‌های تیز.', sharp: true,
    light: { g: '#C9C09C', paper: '#DAD4BB', surface: '#E4DFCA', sunk: '#D1CAAE', edge: '#BDB59A', ink: '#3E3B33', muted: '#6B6656', faint: '#9C957E', accent: '#4E4B42', on: '#E4DFCA', red: '#9C3A26' },
    dark: { g: '#37342A', paper: '#25241F', surface: '#302E28', sunk: '#2A2924', edge: '#47443A', ink: '#D9D3BA', muted: '#A39C83', faint: '#6E6956', accent: '#CFC7A6', on: '#25241F', red: '#E08A6E' } },
  { name: 'غروب', note: 'هلویی، سرخابی و بنفش.',
    light: { g: '#F0C6E0', paper: '#F8E2D9', surface: '#FFF5F1', sunk: '#F0D3C7', edge: '#E4BFB1', ink: '#2A1521', muted: '#735A65', faint: '#AE949E', accent: '#A82A63', on: '#FFFFFF', red: '#A83A22' },
    dark: { g: '#3B1342', paper: '#170F22', surface: '#21162F', sunk: '#1C1328', edge: '#382848', ink: '#F4E9F2', muted: '#B09BB5', faint: '#6F5D78', accent: '#FF6FA8', on: '#170F22', red: '#FF8A78' } },
  { name: 'کنتراست بالا', dot: 'سیاه و سفید', note: 'بیشترین خوانایی.', strong: true,
    light: { paper: '#FFFFFF', surface: '#FFFFFF', sunk: '#FFFFFF', edge: '#000000', ink: '#000000', muted: '#1A1A1A', faint: '#4D4D4D', accent: '#0037B3', on: '#FFFFFF', red: '#B00000' },
    dark: { paper: '#000000', surface: '#000000', sunk: '#000000', edge: '#FFFFFF', ink: '#FFFFFF', muted: '#E6E6E6', faint: '#B3B3B3', accent: '#FFD400', on: '#000000', red: '#FF7A7A' } },
  // 8: «سبک», for slower computers: Claude's own light and dark colours, black or white (the other
  // end from the paper) in place of an accent, and no glass, animation or light under the pointer
  { name: 'سبک', dot: 'گرم', note: 'رنگ‌های ساده، بدون شیشه، انیمیشن و نور زیر موس؛ برای کامپیوترهای کندتر.', lite: true,
    light: { g: '#FAF9F5', paper: '#FAF9F5', surface: '#FFFFFF', sunk: '#F0EEE6', edge: '#E3E0D6', ink: '#141413', muted: '#6B6A64', faint: '#AAA89F', accent: '#141413', on: '#FAF9F5', red: '#B04028' },
    dark: { g: '#262624', paper: '#262624', surface: '#30302E', sunk: '#1F1E1D', edge: '#3D3D3A', ink: '#FAF9F5', muted: '#A6A39A', faint: '#6B6A65', accent: '#FAF9F5', on: '#262624', red: '#EF8070' } },
  // 9–11: more «کنتراست بالا» colours (each text colour at least 7:1 on its paper), as Windows has
  { name: 'کنتراست بالا', dot: 'زرد و سیاه', note: 'بیشترین خوانایی.', strong: true,
    light: { paper: '#FFF9C4', surface: '#FFF9C4', sunk: '#FFF9C4', edge: '#000000', ink: '#000000', muted: '#1A1A1A', faint: '#3D3D00', accent: '#000000', on: '#FFF9C4', red: '#A00000' },
    dark: { paper: '#000000', surface: '#000000', sunk: '#000000', edge: '#FFFF00', ink: '#FFFF00', muted: '#F2F200', faint: '#D9D900', accent: '#FFFF00', on: '#000000', red: '#FF8080' } },
  { name: 'کنتراست بالا', dot: 'فیروزه‌ای و سرمه‌ای', note: 'بیشترین خوانایی.', strong: true,
    light: { paper: '#E8FBFF', surface: '#E8FBFF', sunk: '#E8FBFF', edge: '#00203F', ink: '#00203F', muted: '#002B52', faint: '#004166', accent: '#00466E', on: '#FFFFFF', red: '#A00000' },
    dark: { paper: '#071A33', surface: '#071A33', sunk: '#071A33', edge: '#7FFFFF', ink: '#FFFFFF', muted: '#DDF7FF', faint: '#A6EEFF', accent: '#7FFFFF', on: '#071A33', red: '#FFA0A0' } },
  { name: 'کنتراست بالا', dot: 'کرم و قهوه‌ای', note: 'بیشترین خوانایی.', strong: true,
    light: { paper: '#FFF6E0', surface: '#FFF6E0', sunk: '#FFF6E0', edge: '#1A1207', ink: '#1A1207', muted: '#2B2010', faint: '#4A3B22', accent: '#3A1F8F', on: '#FFFFFF', red: '#8B0000' },
    dark: { paper: '#1A140C', surface: '#1A140C', sunk: '#1A140C', edge: '#FFF3D6', ink: '#FFF3D6', muted: '#F2E4C2', faint: '#D9C79E', accent: '#FFD27F', on: '#1A140C', red: '#FF9A8A' } },
  // 12–13: more «سبک» papers, neutral and cool (8 is the warm one)
  { name: 'سبک', dot: 'خنثی', note: 'رنگ‌های ساده، بدون شیشه، انیمیشن و نور زیر موس؛ برای کامپیوترهای کندتر.', lite: true,
    light: { g: '#F7F7F7', paper: '#F7F7F7', surface: '#FFFFFF', sunk: '#EDEDED', edge: '#E0E0E0', ink: '#141414', muted: '#616161', faint: '#A3A3A3', accent: '#141414', on: '#F7F7F7', red: '#B04028' },
    dark: { g: '#242424', paper: '#242424', surface: '#2E2E2E', sunk: '#1C1C1C', edge: '#3B3B3B', ink: '#F7F7F7', muted: '#A8A8A8', faint: '#6B6B6B', accent: '#F7F7F7', on: '#242424', red: '#EF8070' } },
  { name: 'سبک', dot: 'سرد', note: 'رنگ‌های ساده، بدون شیشه، انیمیشن و نور زیر موس؛ برای کامپیوترهای کندتر.', lite: true,
    light: { g: '#F4F6F9', paper: '#F4F6F9', surface: '#FFFFFF', sunk: '#E9EDF2', edge: '#DCE1E8', ink: '#12161C', muted: '#5D6570', faint: '#A1A8B2', accent: '#12161C', on: '#F4F6F9', red: '#B04028' },
    dark: { g: '#22262C', paper: '#22262C', surface: '#2C3138', sunk: '#1B1F24', edge: '#3A4048', ink: '#F4F6F9', muted: '#A3ABB6', faint: '#68707B', accent: '#F4F6F9', on: '#22262C', red: '#EF8070' } },
];
// «فصل»: spring green, summer gold, autumn coral, winter blue.
const SEASON_ACCENT = { light: ['#3D7F55', '#886000', '#B04F2E', '#3F6EA6'], dark: ['#86CF9F', '#E7BB5A', '#E0896A', '#93B9EC'] };
// and the far end of the window's gradient follows the season too
const SEASON_GLOW = { light: ['#D5E7CC', '#EEDFB4', '#EED3C3', '#CFDDEE'], dark: ['#15301F', '#2E2610', '#33201A', '#132339'] };
const NOTE_COLOURS = { light: ['#FBE9A6', '#F8CDD6', '#CFE0F6', '#D3ECC9'], dark: ['#584A1F', '#5A2F3B', '#263B57', '#2E4A2C'] };

/** The colours of a theme for a season (0 spring … 3 winter), light or dark. */
function palette(theme, season, dark) {
  const t = THEMES[theme] || THEMES[0], mode = dark ? 'dark' : 'light';
  const p = { ...t[mode] };
  if (!p.accent) { p.accent = SEASON_ACCENT[mode][season]; p.g = SEASON_GLOW[mode][season]; p.on = dark ? t.dark.paper : '#FFFFFF'; }
  // the chosen part of a segmented control stands out from the well it sits in
  p.raised = dark && !t.strong ? `color-mix(in srgb, ${p.ink} 16%, ${p.surface})` : p.surface;
  p.link = t.strong ? (dark ? '#9EC1FF' : '#0037B3') : (dark ? '#8AB4F8' : '#2F6FD6');
  NOTE_COLOURS[mode].forEach((c, k) => { p['note' + k] = t.strong ? p.surface : c; });
  return p;
}
/** The «سبک» theme: plain colours and nothing that moves, blurs or glows. */
const isLite = () => !!THEMES[state.settings?.theme || 0]?.lite;
/** The app's icon: the brand kit's minimal one in the light mode, the yellow one otherwise. */
const appIcon = () => isLite() ? 'assets/app-icon-minimal.svg' : 'assets/app-icon.svg';
const darkQuery = matchMedia('(prefers-color-scheme: dark)');
function applyTheme(month) {
  const a = state.settings?.appearance || 0, theme = state.settings?.theme || 0;
  const dark = a === 2 || (a === 0 && darkQuery.matches);
  const lite = isLite();
  const p = palette(theme, Math.floor((month - 1) / 3) & 3, dark);
  const root = document.documentElement;
  root.dataset.lite = lite ? 1 : '';
  for (const [k, v] of Object.entries(p)) root.style.setProperty('--' + k, v);
  root.style.colorScheme = dark ? 'dark' : 'light';
  root.dataset.sharp = !lite && THEMES[theme]?.sharp ? 1 : '';
  root.dataset.strong = !lite && THEMES[theme]?.strong ? 1 : '';
  root.dataset.dark = dark ? 1 : '';
  // see-through windows (settings): the paper, the sidebar and the cards let the desktop show a little
  const which = wide ? 2 : label === 'hover' || label === 'notice' ? 1 : label === 'board' ? 0 : -1;
  // Windows has no clear glass to show (only a grey frost), so its windows stay solid
  const step = label === 'notice' ? state.settings?.notice_opacity ?? 1 : which < 0 ? 0 : (state.settings?.opacity?.[which] || 0);
  const alpha = lite || root.dataset.os === 'win' ? 100 : [100, 85, 70, 55][step] ?? 100;
  // the system's glass under the page follows the app's light or dark
  const want = a === 0 ? 'system' : dark;
  if (!desk && applyTheme.dark !== want) { applyTheme.dark = want; invoke('window_theme', { dark, system: a === 0 }).catch(() => {}); }
  const see = (c, a) => a >= 100 ? c : `color-mix(in srgb, ${c} ${a}%, transparent)`;
  root.style.setProperty('--bg', see(p.paper, alpha));
  root.style.setProperty('--bg2', see(p.g || p.paper, alpha));   // the far end of the window's soft gradient
  root.style.setProperty('--sidebar', see(p.sunk, alpha));
  root.style.setProperty('--card', see(p.surface, Math.round(alpha + (100 - alpha) / 2)));
  // the arrow of the drop-down lists, in the theme's muted colour
  const chevron = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 20 20"><path fill="${p.muted}" d="M15.85 7.65a.5.5 0 0 1 0 .7l-5.46 5.49a.55.55 0 0 1-.78 0L4.15 8.35a.5.5 0 0 1 .7-.7L10 12.81l5.15-5.16a.5.5 0 0 1 .7 0Z"/></svg>`;
  root.style.setProperty('--chevron', `url("data:image/svg+xml,${encodeURIComponent(chevron)}")`);
}
darkQuery.addEventListener('change', () => render());

// ---------- the moon ----------
// A small drawing of the Moon's phase from its elongation (0 new, 180 full).
function moon(e) {
  const r = 8, c = 10, k = Math.cos(e * Math.PI / 180);
  const waxing = e < 180;
  const lit = 'var(--ink)', dark = 'var(--edge)';
  // the lit half, then the terminator as half an ellipse
  const sweepOuter = waxing ? 1 : 0;
  const rx = Math.abs(k) * r;
  const sweepInner = (k > 0) === waxing ? 0 : 1;
  const d = `M${c} ${c - r} A${r} ${r} 0 0 ${sweepOuter} ${c} ${c + r} A${rx} ${r} 0 0 ${sweepInner} ${c} ${c - r}Z`;
  return `<svg width="20" height="20" viewBox="0 0 20 20" aria-hidden="true"><circle cx="${c}" cy="${c}" r="${r}" fill="${dark}"/><path d="${d}" fill="${lit}" opacity=".85"/></svg>`;
}

/** "تهران ۱۹:۰۷ ـ لندن ۱۵:۳۷": your city's clock, then the others chosen in settings. */
/** An hour (0 to 23) for a list: «۱۸», or «۶ ب.ظ» on a 12-hour clock. */
function hourLabel(h) {
  return state.settings?.hour12 ? `${fa(String(h % 12 || 12))} ${h < 12 ? 'ق.ظ' : 'ب.ظ'}` : fa(String(h).padStart(2, '0'));
}
/** The small window's height (logical pixels; shorter screens get what they have). */
const BOARD_HEIGHT = 886;
function clockText() { return (state.clocks || []).map(([c, t]) => `${c} ${t}`).join(' ـ '); }
/** The clocks side by side in small columns, the city above its time (the small window). */
function miniClocks() { return (state.clocks || []).map(([c, t]) => `<div><small>${esc(c)}</small><b>${t}</b></div>`).join(''); }
/** The same clocks one under another, for the sidebar's narrow card. */
function clockRows() { return (state.clocks || []).map(([c, t]) => `<div><span>${esc(c)}</span><b>${t}</b></div>`).join(''); }
async function refreshClocks() {
  state.clocks = await invoke('clocks');
  for (const c of document.querySelectorAll('.clock')) c.textContent = clockText();
  for (const c of document.querySelectorAll('.clock-rows')) c.innerHTML = clockRows();
  for (const c of document.querySelectorAll('.mini-clocks')) c.innerHTML = miniClocks();
}

// ---------- pages ----------
// Each page file adds a function here that fills the page's element.
const pages = {};
const PAGE_TITLES = { month: 'تقویم', upcoming: 'پیش رو', weather: 'آب‌وهوا', search: 'جست‌وجو', reminders: 'یادآور', notes: 'یادداشت', wallpaper: 'والپیپر', tools: 'ابزار', settings: 'تنظیمات' };
pages.soon = async main => { main.innerHTML = `<div class="page-head"><h1 class="heading">${PAGE_TITLES[state.page] || ''}</h1></div><p class="muted">این بخش هنوز به روزپاد ۲ منتقل نشده است.</p>`; };

async function render() {
  if (desk) return drawDesk();
  await flushNote().catch(() => {});   // a note being written is saved before the page is drawn again
  applyTheme(state.todayMonth);
  const app = document.getElementById('app');
  const page = pages[state.page] || pages.soon;
  // a new page rises into place; the same page drawn again stays still
  // (another settings section counts as a new page; a switch flipped on the same one does not)
  const view = () => state.page + (['settings', 'wallpaper'].includes(state.page) ? `:${state.pref?.section || ''}:${state.pref?.pick || ''}` : '');
  const fresh = view() !== render.shown;
  if (wide) {
    const old = document.getElementById('main');
    const scroll = old?.scrollTop || 0;
    const pillFrom = document.querySelector('.side-pill')?.style.transform;
    app.innerHTML = sidebar() + `<div class="titlebar" data-tauri-drag-region>${windowControls()}</div><div class="main page-${state.page}" id="main"></div>`;
    glidePill(pillFrom);
    skyMount();
    const main = document.getElementById('main');
    await page(main);
    render.shown = view();
    if (!fresh) main.scrollTop = scroll;
    state.keepScroll = false;
    if (fresh && old) enter(main);
  } else {
    if (!['month', 'settings', 'welcome'].includes(state.page)) state.page = 'month';
    // the same page drawn again (a switch flipped, a day picked) keeps its place
    const scroller = document.scrollingElement, body = document.body, scroll = body.scrollTop || scroller.scrollTop;
    app.innerHTML = '';
    const main = document.createElement('div');
    app.append(main);
    await page(main);
    render.shown = view();
    if (!fresh) { body.scrollTop = scroll; scroller.scrollTop = scroll; }
    state.keepScroll = false;
    if (fresh && !document.body.classList.contains('pre')) enter(main);
    // One fixed height, as in RoozPod 1: a six-week month and a day card. Nothing it shows (a long
    // day, the weather arriving, another month or page) ever resizes it; longer content scrolls.
    if (fresh || state.refit !== false) { state.refit = false; invoke('fit_board', { height: BOARD_HEIGHT }); }
  }
}
/** Plays the page's entrance once. */
function enter(el) { el.classList.remove('page-enter'); void el.offsetWidth; el.classList.add('page-enter'); el.addEventListener('animationend', () => el.classList.remove('page-enter'), { once: true }); }
/** The sidebar's highlight, a pill behind the chosen row that glides from the row chosen before. */
function glidePill(from) {
  const side = document.querySelector('.sidebar'), on = side?.querySelector('.side-row.on');
  if (!on) return;
  const pill = document.createElement('span');
  pill.className = 'side-pill';
  pill.setAttribute('aria-hidden', 'true');
  side.prepend(pill);
  side.classList.add('has-pill');
  const to = `translateY(${on.offsetTop}px)`;
  pill.style.top = '0';
  // placed with no transition first (measuring the row has already laid the pill out at the top,
  // so without this a redrawn page would see it slide down from the top every time)
  pill.style.transition = 'none';
  pill.style.transform = from && from !== to ? from : to;
  void pill.offsetWidth;
  pill.style.transition = '';
  if (from && from !== to) pill.style.transform = to;
}
/** Re-renders, keeping the page where it was scrolled to. */
function refresh() {
  if (state.dragging) { state.refreshAfter = true; return Promise.resolve(); }   // not under a card being dragged
  state.keepScroll = true; return render();
}
function open(page) {
  if (page === 'notes:new') { state.newNote = true; page = 'notes'; }
  state.page = page; if (wide) { state.settings.page = page; } return render(); }

/** The light and dark switch, after WebPod's: a small sky where the sun slides across and becomes the moon. */
function themeSwitch() {
  const dark = document.documentElement.dataset.dark === '1';
  return `<button class="sky ${dark ? 'night' : ''}" data-act="theme" role="switch" aria-checked="${dark}" aria-label="تم تیره" title="${dark ? 'رفتن به حالت روشن' : 'رفتن به حالت تیره'}">
    <span class="stars" aria-hidden="true"><i></i><i></i><i></i><i></i></span><span class="cloud" aria-hidden="true"></span><span class="orb" aria-hidden="true"><i></i><i></i></span></button>`;
}
/** The window's buttons, together in one rounded group at the top left (where right-to-left
 *  Windows and the Mac both keep them); the close button turns red under the pointer. */
function windowControls() {
  const b = (act, ic, name, cls = '') => `<button class="wc ${cls}" data-act="${act}" title="${name}" aria-label="${name}">${icon(ic)}</button>`;
  const buttons = wide
    ? b('minimize', 'subtract', 'کوچک کردن') + b('maximize', state.maximized ? 'square_multiple' : 'square', state.maximized ? 'اندازهٔ استاندارد' : 'تمام‌صفحه') + b('hide', 'dismiss', 'بستن', 'close')
    : b('settings', 'settings', 'تنظیمات') + b('tools', 'toolbox', 'ابزار') + b('full', 'arrow_maximize', 'پنجرهٔ بزرگ') + b('hide', 'dismiss', 'بستن', 'close');
  return `<div class="winbar">${themeSwitch()}${wallSwitch()}<div class="wc-group" role="group" aria-label="پنجره">${buttons}</div></div>`;
}
/** Next to the light/dark switch, when the daily wallpaper is on: a small landscape that slides
 *  away for another one as the desktop's picture changes. */
function wallSwitch() {
  if (!state.settings?.wall || desk) return '';
  const scene = k => `<span class="scene ${k}" aria-hidden="true"><i class="sun"></i><i class="hill one"></i><i class="hill two"></i></span>`;
  return `<button class="wall-flip ${wallSwitch.alt ? 'alt' : ''}" data-act="wall" title="والپیپر بعدی" aria-label="والپیپر بعدی">${scene('a')}${scene('b')}</button>`;
}
async function nextWallpaper(button) {
  if (button.classList.contains('busy')) return;   // one change at a time; extra clicks wait for it
  button.classList.add('busy');
  button.setAttribute('aria-busy', 'true');
  const turn = () => { wallSwitch.alt = !wallSwitch.alt; button.classList.toggle('alt', wallSwitch.alt); };
  turn();
  // the landscapes keep sliding while the picture is being made, so the click visibly did something
  const spin = matchMedia('(prefers-reduced-motion: reduce)').matches ? 0 : setInterval(turn, 650);
  const slow = setTimeout(() => toast('در حال آماده کردن والپیپر…'), 2500);
  const started = Date.now();
  let status = 0;
  try {
    await invoke('wall_next');
    // the change runs on its own: wait until it is done (status 1 means busy), at most a minute
    do {
      await new Promise(r => setTimeout(r, 300));
      status = (await invoke('wall_info')).status;
    } while (status === 1 && Date.now() - started < 60000);
  } catch (_) {}
  clearInterval(spin); clearTimeout(slow);
  if (status === 2) toast('والپیپر تازه پیدا نشد. اتصال اینترنت را بررسی کنید.');
  setTimeout(() => { button.classList.remove('busy'); button.removeAttribute('aria-busy'); if (state.page === 'wallpaper') render(); }, 450);
}
async function toggleTheme(button) {
  const root = document.documentElement, dark = root.dataset.dark === '1';
  const flip = () => { state.settings.appearance = dark ? 1 : 2; applyTheme(state.todayMonth); for (const s of document.querySelectorAll('.sky')) { s.classList.toggle('night', !dark); s.setAttribute('aria-checked', !dark); } };
  const save = () => invoke('set_settings', { value: state.settings });
  // The new look opens as a circle from the switch. Not a View Transition (the system web views
  // can crash on it): a copy of the page in the old colours lies on top with a growing hole, while
  // the page itself, already in the new colours, shows only inside the circle.
  const canWipe = button && !matchMedia('(prefers-reduced-motion: reduce)').matches && CSS.supports('mask-image', 'radial-gradient(circle, #000 1px, transparent 2px)') && !root.classList.contains('wiping');
  if (!canWipe) { flip(); return save(); }
  const r = button.getBoundingClientRect(), x = r.left + r.width / 2, y = r.top + r.height / 2;
  const radius = Math.hypot(Math.max(x, innerWidth - x), Math.max(y, innerHeight - y)) + 2;
  const ghost = document.body.cloneNode(true);
  ghost.classList.add('theme-ghost');
  ghost.setAttribute('aria-hidden', 'true');
  ghost.setAttribute('style', root.getAttribute('style') || '');   // the old colours
  root.style.setProperty('--wx', x + 'px'); root.style.setProperty('--wy', y + 'px'); root.style.setProperty('--wipe', '0px');
  root.append(ghost);
  // keep where things were scrolled to
  const real = [document.body, ...document.body.querySelectorAll('*')], copy = [ghost, ...ghost.querySelectorAll('*')];
  real.forEach((el, i) => { if (el.scrollTop && copy[i]) copy[i].scrollTop = el.scrollTop; });
  root.classList.add('wiping');
  flip();
  const done = () => { ghost.remove(); root.classList.remove('wiping'); root.style.removeProperty('--wipe'); };
  try {
    const a = root.animate([{ '--wipe': '0px' }, { '--wipe': radius + 'px' }], { duration: 520, easing: 'cubic-bezier(.45, 0, .2, 1)' });
    a.onfinish = done; a.oncancel = done;
  } catch { done(); }
  setTimeout(() => { if (ghost.isConnected) done(); }, 900);
  return save();
}

function sidebar() {
  const rows = [['search', 'جست‌وجو', 'search'], ['month', 'تقویم', 'calendar_rtl'], ['upcoming', 'پیش رو', 'calendar_week_start'], ['weather', 'آب‌وهوا', 'weather_sunny'],
    ['reminders', 'یادآور', 'alert'], ['notes', 'یادداشت', 'note'], ['wallpaper', 'والپیپر', 'image'], ['tools', 'ابزار', 'toolbox']];
  return `<aside class="sidebar" aria-label="بخش‌ها"><div class="brand" data-tauri-drag-region><img src="${appIcon()}" width="26" height="26" alt="" data-tauri-drag-region><span class="heading" data-tauri-drag-region>روزپاد</span></div>
    ${rows.map(([id, name, ic]) => `<button class="side-row ${state.page === id ? 'on' : pages[id] ? '' : 'soon'}" data-page="${id}" ${state.page === id ? 'aria-current="page"' : ''}>${icon(ic, state.page === id)}${name}</button>`).join('')}
    <div class="grow" data-tauri-drag-region></div>
    <div class="card today-card live-sky"><div class="sky-top"><div><div class="k">امروز</div><div class="v">${esc(state.todayLabel || '')}</div></div>${state.wx ? `<div class="sky-temp"><b>${state.wx.temp}</b><span>${esc(state.wx.words)}</span></div>` : ''}</div>${(state.clocks || []).length ? `<div class="clock-rows sky-clocks" style="--n:${Math.min(state.clocks.length, 3)}">${clockRows()}</div>` : ''}</div>
    <button class="side-row ${state.page === 'settings' ? 'on' : pages.settings ? '' : 'soon'}" data-page="settings">${icon('settings')}تنظیمات</button></aside>`;
}

/** A short message at the bottom of the window («کپی شد»), gone after a moment. */
function toast(text) {
  let t = document.getElementById('toast');
  if (!t) { t = document.createElement('div'); t.id = 'toast'; t.setAttribute('role', 'status'); document.body.append(t); }
  t.textContent = text;
  t.classList.add('on');
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => t.classList.remove('on'), 2200);
}

// ---------- input ----------
async function go(step) {
  if (step === 0) { state.day = state.today; return render(); }
  if (state.week) { state.day += 7 * step; return render(); }
  // the same day of the next or previous month (or its last day)
  const m = await invoke('month', { day: state.day, wide: false });
  const n = state.day - m.first;
  const other = await invoke('month', { day: step > 0 ? m.first + m.days : m.first - 1, wide: false });
  state.day = other.first + Math.min(n, other.days - 1);
  render();
}

document.addEventListener('click', e => {
  if (desk || label === 'menu') return;
  const t = e.target.closest('[data-day],[data-go],[data-view],[data-act],[data-page],[data-open]');
  if (!t) return;
  if (t.dataset.day) { state.day = Number(t.dataset.day); if (state.page !== 'month') state.page = 'month'; render(); }
  else if (t.dataset.page) open(t.dataset.page);
  else if (t.dataset.open) invoke('switch_window', { toFull: true, page: t.dataset.open });
  else if (t.dataset.go) go(Number(t.dataset.go));
  else if (t.dataset.view) { state.week = t.dataset.view === 'week'; render(); }
  else if (t.dataset.act === 'hide') flushNote().finally(() => invoke('hide_window', { label }));
  else if (t.dataset.act === 'full') invoke('switch_window', { toFull: true });
  else if (t.dataset.act === 'settings') open('settings');
  else if (t.dataset.act === 'tools') invoke('switch_window', { toFull: true, page: 'tools' });   // the tools need the large window's room
  else if (t.dataset.act === 'theme') toggleTheme(t);
  else if (t.dataset.act === 'wall') nextWallpaper(t);
  else if (t.dataset.act === 'minimize') tauri.window.getCurrentWindow().minimize();
  else if (t.dataset.act === 'maximize') invoke('full_zoom');
});

// Ctrl (⌘ on the Mac) with 1 to 6 for the pages, «,» settings, F search, T today and N a new note.
const SHORTCUT_PAGES = ['month', 'upcoming', 'reminders', 'notes', 'tools', 'search'];
/** The interface sizes (percent; 0 «خودکار»), and Ctrl (⌘) with + − 0 to step through them, as in a browser. */
const UI_ZOOMS = [0, 80, 90, 100, 110, 125, 150, 175];
document.addEventListener('keydown', e => {
  if (desk || label === 'menu' || !(IS_MAC ? e.metaKey : e.ctrlKey) || e.altKey) return;
  const up = e.key === '+' || e.key === '=' || e.code === 'NumpadAdd', down = e.key === '-' || e.code === 'NumpadSubtract', reset = e.key === '0' || e.code === 'Numpad0';
  if (!up && !down && !reset) return;
  e.preventDefault(); e.stopImmediatePropagation();
  const steps = UI_ZOOMS.slice(1), now = state.settings.ui_zoom || 100;
  let z = 0;
  if (!reset) {
    const i = steps.findIndex(v => v >= now);
    const at = i < 0 ? steps.length - 1 : steps[i] === now ? i : up ? i - 1 : i;
    z = steps[Math.max(0, Math.min(steps.length - 1, at + (up ? 1 : -1)))];
  }
  saveSettings({ ui_zoom: z });
  toast(z ? `اندازهٔ رابط: ${fa(String(z))}٪` : 'اندازهٔ رابط: خودکار');
}, true);
document.addEventListener('keydown', e => {
  if (desk || label === 'menu') return;
  if (!(IS_MAC ? e.metaKey : e.ctrlKey) || e.altKey) return;
  const k = e.key.toLowerCase(), code = e.code;
  let page = null;
  if (/^Digit[1-6]$/.test(code)) page = SHORTCUT_PAGES[Number(code.slice(5)) - 1];
  else if (k === ',' || code === 'Comma') page = 'settings';
  else if (code === 'KeyF') page = 'search';
  else if (code === 'KeyN') page = 'notes:new';
  else if (code === 'KeyT') { e.preventDefault(); state.day = state.today; return open('month'); }
  if (!page) return;
  e.preventDefault();
  if (wide || page === 'month' || page === 'settings') open(page);
  else invoke('switch_window', { toFull: true, page });
});

document.addEventListener('keydown', e => {
  if (desk || label === 'menu') return;
  const k = e.key;
  if (k === 'Escape') { if (!wide && state.page !== 'month') open('month'); else flushNote().finally(() => invoke('hide_window', { label })); return; }
  // the calendar's keys, when not typing
  if (state.page !== 'month' || e.target.closest('input,textarea,select,[contenteditable]')) return;
  // a focused day: Enter or Space chooses it, as a click does
  if ((k === 'Enter' || k === ' ') && e.target.matches?.('.day[data-day]')) { e.preventDefault(); e.target.click(); return; }
  // arrows move the selection; right is back in time in a right-to-left calendar. When the
  // keyboard was on a day, it stays on the new one after the page draws again.
  const onDay = !!e.target.closest?.('.grid');
  const moved = { ArrowLeft: 1, ArrowRight: -1, ArrowDown: 7, ArrowUp: -7 }[k];
  let done = null;
  if (moved) { e.preventDefault(); state.day += moved; done = render(); }
  else if (k === 'PageDown') done = go(1);
  else if (k === 'PageUp') done = go(-1);
  else if (k === 'Home' || k === 't') done = go(0);
  if (done && onDay) Promise.resolve(done).then(() => document.querySelector('.grid .day.selected')?.focus());
});

// The small window closes itself after 90 seconds in the background.
let idle;
addEventListener('blur', () => { if (!wide && !desk && label === 'board') idle = setTimeout(() => { state.day = state.today; invoke('hide_window', { label }); }, 90000); });
addEventListener('focus', () => clearTimeout(idle));
// The full window is the standard size or the whole screen (no dragging its edges).
function showZoomed(m) {
  state.maximized = m;
  document.documentElement.classList.toggle('zoomed', m);
  const b = document.querySelector('[data-act=maximize]');
  if (b) { const name = m ? 'اندازهٔ استاندارد' : 'تمام‌صفحه'; b.innerHTML = icon(m ? 'square_multiple' : 'square'); b.dataset.tip = name; b.setAttribute('aria-label', name); }
}
if (wide) {
  own('zoomed', e => showZoomed(!!e.payload));
  invoke('full_zoomed').then(showZoomed);
  // a double click on the title bar switches, as in other windows; a full-screen window stays put
  addEventListener('dblclick', e => { if (e.target.closest?.('[data-tauri-drag-region]') && e.target.closest('[data-tauri-drag-region]') === e.target) invoke('full_zoom'); });
  addEventListener('mousedown', e => { if (state.maximized && e.target.closest?.('[data-tauri-drag-region]')) e.stopImmediatePropagation(); }, true);
}
if (wide) addEventListener('resize', () => { if (state.page !== 'month') return; clearTimeout(window.rs); window.rs = setTimeout(render, 60); });

async function refreshToday() {
  state.today = await invoke('today');
  const d = await invoke('day', { day: state.today });
  state.todayLabel = `${d.weekday}، ${d.date.split(' ').slice(0, 2).join(' ')}`;
  const m = await invoke('month', { day: state.today, wide: false });
  state.todayMonth = m.month;
}


// ---------- tooltips ----------
// Every title="" becomes our own tooltip (Vazirmatn, rounded glass) instead of the system's
// square one: the text moves to data-tip so the system one never shows.
(() => {
  let tip, timer, owner = null;
  const hideTip = () => { clearTimeout(timer); owner = null; tip?.classList.remove('on'); };
  const showTip = el => {
    if (!tip) { tip = document.createElement('div'); tip.id = 'tip'; tip.setAttribute('role', 'tooltip'); document.body.append(tip); }
    tip.textContent = el.dataset.tip;
    const r = el.getBoundingClientRect(), t = tip.getBoundingClientRect();
    const x = Math.min(Math.max(8, r.left + r.width / 2 - t.width / 2), innerWidth - t.width - 8);
    let y = r.top - t.height - 6;
    if (y < 6) y = r.bottom + 6;
    tip.style.left = x + 'px'; tip.style.top = Math.min(y, innerHeight - t.height - 6) + 'px';
    tip.classList.add('on');
  };
  document.addEventListener('pointerover', e => {
    const el = e.target.closest?.('[title],[data-tip]');
    if (el === owner) return;
    hideTip();
    if (!el) return;
    if (el.hasAttribute('title')) { el.dataset.tip = el.getAttribute('title'); el.removeAttribute('title'); }
    if (!el.dataset.tip) return;
    owner = el;
    timer = setTimeout(() => { if (owner === el && el.isConnected) showTip(el); }, 450);
  });
  document.addEventListener('pointerdown', hideTip, true);
  document.addEventListener('scroll', hideTip, true);
  addEventListener('blur', hideTip);
  document.addEventListener('pointerleave', hideTip);
})();

// Empty text fields are right to left, so their Persian hints line up on the right. WebView2 on Windows can
// turn an empty «dir="auto"» field left to right (for example by the keyboard's language); a field is only
// «auto» once it has text, so English text still runs left to right.
function settleDir(el) {
  if (el?.dataset?.ad) el.dir = el.value ? 'auto' : 'rtl';
}
function settleDirs(root) {
  for (const el of root?.querySelectorAll?.('input[dir="auto"], textarea[dir="auto"], input[data-ad], textarea[data-ad]') || []) {
    el.dataset.ad = '1';
    settleDir(el);
  }
}
for (const type of ['input', 'focusin', 'focusout']) document.addEventListener(type, e => settleDir(e.target), true);
new MutationObserver(list => { for (const m of list) for (const n of m.addedNodes) if (n.nodeType === 1) { settleDirs(n); if (n.matches?.('input, textarea')) settleDirs(n.parentNode); } })
  .observe(document.documentElement, { childList: true, subtree: true });
settleDirs(document);
