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
  { name: 'فصل', scene: 'season', note: 'رنگ و صحنه با فصل عوض می‌شود: شکوفه، نور، برگ و برف.',
    light: { paper: '#F2F1EC', surface: '#FFFFFF', sunk: '#E9E7E0', edge: '#D9D6CC', ink: '#1F1E1C', muted: '#6E6D66', faint: '#A8A59C', red: '#B04028' },
    dark: { paper: '#14140F', surface: '#1F1E1C', sunk: '#191915', edge: '#34322D', ink: '#EDE9E1', muted: '#A39D94', faint: '#6F6A63', red: '#EF8070' } },
  { name: 'ساده', scene: 'simple', note: 'سفید و سیاه خالص با دو هالهٔ رنگی آرام.',
    light: { paper: '#FFFFFF', surface: '#FFFFFF', sunk: '#F5F5F5', edge: '#E3E3E3', ink: '#111111', muted: '#666666', faint: '#A6A6A6', accent: '#A4161A', on: '#FFFFFF', red: '#A4161A' },
    dark: { paper: '#0B0B0B', surface: '#161616', sunk: '#111111', edge: '#2A2A2A', ink: '#F2F2F2', muted: '#9A9A9A', faint: '#616161', accent: '#F0625C', on: '#0B0B0B', red: '#F0625C' } },
  { name: 'فیروزه', scene: 'tile', note: 'کاشی گره‌چینی ایرانی که برق لعابش آرام رد می‌شود.',
    light: { paper: '#E3EEEE', surface: '#F6FBFA', sunk: '#D5E5E5', edge: '#BFD5D6', ink: '#122B33', muted: '#4B656C', faint: '#89A2A7', accent: '#1F4E8C', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#0D1726', surface: '#142236', sunk: '#101C2E', edge: '#24364F', ink: '#E8EEF5', muted: '#93A3B8', faint: '#5D6E86', accent: '#4FC7C0', on: '#0D1726', red: '#F08A78' } },
  { name: 'شب', scene: 'night', note: 'آسمان پرستاره، هلال ماه و گه‌گاه یک شهاب.',
    light: { paper: '#DFE4EF', surface: '#F4F6FB', sunk: '#D2D8E6', edge: '#BDC6D8', ink: '#141C2B', muted: '#535D72', faint: '#8F99AD', accent: '#7A5600', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#0E1422', surface: '#161E30', sunk: '#121929', edge: '#273248', ink: '#EDF0F7', muted: '#97A1B6', faint: '#5D6880', accent: '#E0A23B', on: '#0E1422', red: '#F08A78' } },
  { name: 'باغ', scene: 'garden', note: 'باغ ایرانی با سروهای تاب‌خوران؛ شب‌ها کرم شب‌تاب.',
    light: { paper: '#DFEAD9', surface: '#F5F9F1', sunk: '#D1DFC9', edge: '#BACDB0', ink: '#18241A', muted: '#516355', faint: '#8EA090', accent: '#2F6B40', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#121814', surface: '#1A221C', sunk: '#161D18', edge: '#2C382F', ink: '#E6EEE7', muted: '#98A79B', faint: '#5F6D62', accent: '#7CC48F', on: '#121814', red: '#EF8070' } },
  { name: 'YoRHa', scene: 'yorha', note: 'خاکی و تیز، با خط اسکن و حلقهٔ چرخان.', sharp: true,
    light: { paper: '#DAD4BB', surface: '#E4DFCA', sunk: '#D1CAAE', edge: '#BDB59A', ink: '#3E3B33', muted: '#6B6656', faint: '#9C957E', accent: '#4E4B42', on: '#E4DFCA', red: '#9C3A26' },
    dark: { paper: '#25241F', surface: '#302E28', sunk: '#2A2924', edge: '#47443A', ink: '#D9D3BA', muted: '#A39C83', faint: '#6E6956', accent: '#CFC7A6', on: '#25241F', red: '#E08A6E' } },
  { name: 'غروب', scene: 'dusk', note: 'خورشید هلویی، ابرهای گذرا و پرنده‌ها.',
    light: { paper: '#F8E2D9', surface: '#FFF5F1', sunk: '#F0D3C7', edge: '#E4BFB1', ink: '#2A1521', muted: '#735A65', faint: '#AE949E', accent: '#A82A63', on: '#FFFFFF', red: '#A83A22' },
    dark: { paper: '#170F22', surface: '#21162F', sunk: '#1C1328', edge: '#382848', ink: '#F4E9F2', muted: '#B09BB5', faint: '#6F5D78', accent: '#FF6FA8', on: '#170F22', red: '#FF8A78' } },
  { name: 'کنتراست بالا', scene: 'none', note: 'بیشترین خوانایی، بی‌حرکت.', strong: true,
    light: { paper: '#FFFFFF', surface: '#FFFFFF', sunk: '#FFFFFF', edge: '#000000', ink: '#000000', muted: '#1A1A1A', faint: '#4D4D4D', accent: '#0037B3', on: '#FFFFFF', red: '#B00000' },
    dark: { paper: '#000000', surface: '#000000', sunk: '#000000', edge: '#FFFFFF', ink: '#FFFFFF', muted: '#E6E6E6', faint: '#B3B3B3', accent: '#FFD400', on: '#000000', red: '#FF7A7A' } },
  // RoozPod 2.1: themes with a scene of their own. «dark» or «light» alone: the theme has one look.
  { name: 'یلدا', scene: 'yalda', note: 'دانه‌های انار و شمعی که در بلندترین شب می‌لرزد.', only: 'dark',
    dark: { paper: '#1C0E12', surface: '#2A161C', sunk: '#231217', edge: '#43252D', ink: '#F6E7E1', muted: '#C2A29A', faint: '#7E625C', accent: '#E0384F', on: '#FFFFFF', red: '#FF8A78' } },
  { name: 'باران', scene: 'rain', note: 'قطره‌های مورب باران و دایره‌های آب.',
    light: { paper: '#DCE3EA', surface: '#F3F6F9', sunk: '#CFD8E1', edge: '#BAC6D2', ink: '#17212B', muted: '#55636F', faint: '#93A0AC', accent: '#2D5D8A', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#11171E', surface: '#1A222B', sunk: '#151C24', edge: '#2A3542', ink: '#E6EDF4', muted: '#97A5B3', faint: '#5D6B79', accent: '#7FB2E5', on: '#11171E', red: '#F08A78' } },
  { name: 'دریا', scene: 'sea', note: 'موج‌های لایه‌لایه، مرغ دریایی و ماهی کوچک.',
    light: { paper: '#E2EEF5', surface: '#F6FBFD', sunk: '#D3E4EE', edge: '#BCD3E1', ink: '#0F2433', muted: '#4B6475', faint: '#8AA2B2', accent: '#0E6BA8', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#0B1A26', surface: '#122533', sunk: '#0F202D', edge: '#1F3A4E', ink: '#E4F0F7', muted: '#93AFC2', faint: '#58758A', accent: '#4FB3E8', on: '#0B1A26', red: '#F08A78' } },
  { name: 'هالووین', scene: 'halloween', note: 'ماه کامل، خفاش‌ها، روح سرگردان و کدوهای روشن.', only: 'dark',
    dark: { paper: '#140C08', surface: '#21140D', sunk: '#1A100A', edge: '#3A2618', ink: '#FBEBDD', muted: '#C7A58C', faint: '#7E6352', accent: '#FF7A1A', on: '#140C08', red: '#FF8A78' } },
  { name: 'کریسمس', scene: 'christmas', note: 'برف، ریسه‌های چراغ و درخت‌های کاج.', only: 'dark',
    dark: { paper: '#0E1A14', surface: '#16261D', sunk: '#122019', edge: '#25392D', ink: '#F5F1E6', muted: '#B4BFAF', faint: '#6D7C70', accent: '#E0393E', on: '#FFFFFF', red: '#FF8A78' } },
  { name: 'نوروز', scene: 'nowruz', note: 'سبزه، ماهی قرمز، تخم‌مرغ رنگی و شکوفه.',
    light: { paper: '#EEF5E2', surface: '#FAFDF5', sunk: '#E1EBD0', edge: '#CCDAB4', ink: '#1D2A14', muted: '#5B6A4C', faint: '#9AA88A', accent: '#3E8E3A', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#131A10', surface: '#1C2518', sunk: '#172013', edge: '#2C3A26', ink: '#EAF2E2', muted: '#A2B396', faint: '#62725A', accent: '#8ED17E', on: '#131A10', red: '#F08A78' } },
  { name: 'ونگوگ', scene: 'vangogh', note: 'آسمان پرچرخش و ستاره‌های پرنور شب پرستاره.', only: 'dark',
    dark: { paper: '#0F1B3D', surface: '#172552', sunk: '#132048', edge: '#2A3C74', ink: '#F4EFD8', muted: '#B7B9C9', faint: '#6F7699', accent: '#F2C14E', on: '#0F1B3D', red: '#FF9A7A' } },
  { name: 'سایبرپانک', scene: 'cyber', note: 'شبکهٔ نئون، بارانِ نشانه‌ها و پرش‌های تصویر.', only: 'dark',
    dark: { paper: '#0B0716', surface: '#150E26', sunk: '#100A1E', edge: '#2B1E48', ink: '#F2ECFF', muted: '#A99BC9', faint: '#685A8A', accent: '#FF2E88', on: '#0B0716', red: '#FF6B6B' } },
  { name: 'کهکشان', scene: 'space', note: 'میدان ستاره‌ها، پرش به ابرفضا و سیاره‌ای حلقه‌دار.', only: 'dark',
    dark: { paper: '#05070F', surface: '#0E1222', sunk: '#0A0D1A', edge: '#1E2540', ink: '#E9EDFF', muted: '#9AA3C7', faint: '#5A6288', accent: '#FFD54A', on: '#05070F', red: '#FF8A78' } },
  { name: 'نئون ۸۶', scene: 'neon', note: 'غروب نئونی دهه ۸۰، نخل‌ها و جادهٔ شبکه‌ای.', only: 'dark',
    dark: { paper: '#1A0B2E', surface: '#26123F', sunk: '#200F37', edge: '#3E2160', ink: '#FFEFFB', muted: '#C9A7D9', faint: '#7E5E95', accent: '#FF4FA3', on: '#1A0B2E', red: '#FF8A78' } },
  { name: 'برف', scene: 'snow', note: 'برفی که آرام می‌بارد و روی زمین می‌نشیند.',
    light: { paper: '#EEF3F8', surface: '#FFFFFF', sunk: '#E2EAF2', edge: '#CDD9E5', ink: '#142030', muted: '#556578', faint: '#94A3B4', accent: '#2F6FB0', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#0F1722', surface: '#18222F', sunk: '#131C28', edge: '#26364A', ink: '#E8F0F8', muted: '#97A8BC', faint: '#5E6F84', accent: '#8CC4F2', on: '#0F1722', red: '#F08A78' } },
  { name: 'دشت', scene: 'meadow', note: 'دشتی نقاشی‌شده: ابرهای پف‌دار، باد و علف.',
    light: { paper: '#EEF4E6', surface: '#FBFDF7', sunk: '#E1EBD6', edge: '#CCD9BD', ink: '#1F2A1C', muted: '#5C6A55', faint: '#9AA694', accent: '#3F7FB8', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#111A1F', surface: '#1A252C', sunk: '#152026', edge: '#283842', ink: '#E7F0EE', muted: '#9AAEAA', faint: '#5E716D', accent: '#7FC4E8', on: '#111A1F', red: '#F08A78' } },
  { name: 'توکیو', scene: 'tokyo', note: 'شهر شب‌هنگام زیر باران، پنجره‌های روشن و تابلوی نئون.', only: 'dark',
    dark: { paper: '#0D0F1A', surface: '#161A2B', sunk: '#111424', edge: '#262C45', ink: '#F0F2FA', muted: '#A0A6C0', faint: '#61678A', accent: '#FF5C7A', on: '#0D0F1A', red: '#FF8A78' } },
  { name: 'شکوفه', scene: 'blossom', note: 'شاخهٔ پرشکوفه و گلبرگ‌هایی که در باد می‌ریزند.',
    light: { paper: '#F8EDEF', surface: '#FFF8F9', sunk: '#F1E0E4', edge: '#E6CBD2', ink: '#2B1A20', muted: '#7A6068', faint: '#B39AA2', accent: '#C2456E', on: '#FFFFFF', red: '#B04028' },
    dark: { paper: '#1E1418', surface: '#2A1D22', sunk: '#24181D', edge: '#3D2B32', ink: '#F6E8EC', muted: '#BFA2AB', faint: '#77606A', accent: '#F28DB0', on: '#1E1418', red: '#FF8A78' } },
];
/** The order of the themes in the settings: calm first, then nature, the sky, Iranian, festive,
 *  the city at night, and YoRHa last (its name is English). The numbers stay as saved. */
const THEME_ORDER = [0, 1, 21, 4, 19, 13, 10, 9, 18, 6, 3, 14, 2, 8, 12, 11, 20, 17, 15, 16, 7, 5];
// «فصل»: spring green, summer gold, autumn coral, winter blue.
const SEASON_ACCENT = { light: ['#3D7F55', '#886000', '#B04F2E', '#3F6EA6'], dark: ['#86CF9F', '#E7BB5A', '#E0896A', '#93B9EC'] };
const NOTE_COLOURS = { light: ['#FBE9A6', '#F8CDD6', '#CFE0F6', '#D3ECC9'], dark: ['#584A1F', '#5A2F3B', '#263B57', '#2E4A2C'] };

/** The colours of a theme for a season (0 spring … 3 winter), light or dark. */
function palette(theme, season, dark) {
  const t = THEMES[theme] || THEMES[0];
  if (t.only) dark = t.only === 'dark';
  const mode = dark ? 'dark' : 'light';
  const p = { ...t[mode] };
  if (!p.accent) { p.accent = SEASON_ACCENT[mode][season]; p.on = dark ? t.dark.paper : '#FFFFFF'; }
  // the chosen part of a segmented control stands out from the well it sits in
  p.raised = dark && !t.strong ? `color-mix(in srgb, ${p.ink} 16%, ${p.surface})` : p.surface;
  p.link = t.strong ? (dark ? '#9EC1FF' : '#0037B3') : (dark ? '#8AB4F8' : '#2F6FD6');
  NOTE_COLOURS[mode].forEach((c, k) => { p['note' + k] = t.strong ? p.surface : c; });
  return p;
}
const darkQuery = matchMedia('(prefers-color-scheme: dark)');
function applyTheme(month) {
  const a = state.settings?.appearance || 0, theme = THEMES[state.settings?.theme] ? state.settings.theme : 0;
  const t = THEMES[theme], season = Math.floor((month - 1) / 3) & 3;
  // a theme with one look (a night theme, say) keeps it whatever the light/dark setting says
  const dark = t.only ? t.only === 'dark' : a === 2 || (a === 0 && darkQuery.matches);
  const p = palette(theme, season, dark);
  const root = document.documentElement;
  for (const [k, v] of Object.entries(p)) root.style.setProperty('--' + k, v);
  root.style.colorScheme = dark ? 'dark' : 'light';
  root.dataset.sharp = THEMES[theme]?.sharp ? 1 : '';
  root.dataset.strong = THEMES[theme]?.strong ? 1 : '';
  root.dataset.dark = dark ? 1 : '';
  // see-through windows (settings): the paper, the sidebar and the cards let the desktop show a little
  const which = wide ? 2 : label === 'hover' || label === 'notice' ? 1 : label === 'board' ? 0 : -1;
  // Windows has no clear glass to show (only a grey frost), so its windows stay solid
  const alpha = root.dataset.os === 'win' ? 100 : [100, 85, 70, 55][which < 0 ? 0 : (state.settings?.opacity?.[which] || 0)];
  // the system's glass under the page follows the app's light or dark
  if (!desk && applyTheme.dark !== dark) { applyTheme.dark = dark; invoke('window_theme', { dark }).catch(() => {}); }
  const see = (c, a) => a >= 100 ? c : `color-mix(in srgb, ${c} ${a}%, transparent)`;
  root.style.setProperty('--bg', see(p.paper, alpha));
  root.style.setProperty('--sidebar', see(p.sunk, alpha));
  root.style.setProperty('--card', see(p.surface, Math.round(alpha + (100 - alpha) / 2)));
  root.dataset.only = t.only ? 1 : '';
  // the theme's moving scene behind the page (not on desktop widgets or the tray menu)
  const scene = desk || label === 'menu' ? 'none' : t.scene || 'none';
  mountScene(scene, dark, season);
  if (scene !== 'none') {
    // the scene shows through the side bar and the cards, a little
    root.style.setProperty('--sidebar', see(p.sunk, Math.min(alpha, 72)));
    root.style.setProperty('--card', see(p.surface, Math.min(alpha, 80)));
  }
  root.classList.toggle('still', state.settings?.theme_motion === false || applyTheme.hidden === true);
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
function clockText() { return (state.clocks || []).map(([c, t]) => `${c} ${t}`).join(' ـ '); }
/** The same clocks one under another, for the sidebar's narrow card. */
function clockRows() { return (state.clocks || []).map(([c, t]) => `<div><span>${esc(c)}</span><b>${t}</b></div>`).join(''); }
async function refreshClocks() {
  state.clocks = await invoke('clocks');
  for (const c of document.querySelectorAll('.clock')) c.textContent = clockText();
  for (const c of document.querySelectorAll('.clock-rows')) c.innerHTML = clockRows();
}

// ---------- pages ----------
// Each page file adds a function here that fills the page's element.
const pages = {};
const PAGE_TITLES = { month: 'تقویم', upcoming: 'پیش رو', weather: 'آب‌وهوا', search: 'جست‌وجو', reminders: 'یادآور', notes: 'یادداشت', tools: 'ابزار', settings: 'تنظیمات' };
pages.soon = async main => { main.innerHTML = `<div class="page-head"><h1 class="heading">${PAGE_TITLES[state.page] || ''}</h1></div><p class="muted">این بخش هنوز به روزپاد ۲ منتقل نشده است.</p>`; };

async function render() {
  if (desk) return drawDesk();
  await flushNote().catch(() => {});   // a note being written is saved before the page is drawn again
  applyTheme(state.todayMonth);
  const app = document.getElementById('app');
  const page = pages[state.page] || pages.soon;
  // a new page rises into place; the same page drawn again stays still
  const fresh = state.page !== render.shown;
  render.shown = state.page;
  if (wide) {
    const old = document.getElementById('main');
    const scroll = old?.scrollTop || 0;
    const pillFrom = document.querySelector('.side-pill')?.style.transform;
    app.innerHTML = sidebar() + `<div class="titlebar" data-tauri-drag-region>${windowControls()}</div><div class="main page-${state.page}" id="main"></div>`;
    glidePill(pillFrom);
    const main = document.getElementById('main');
    await page(main);
    if (state.keepScroll && !fresh) main.scrollTop = scroll;
    state.keepScroll = false;
    if (fresh && old) enter(main);
  } else {
    if (!['month', 'settings', 'welcome'].includes(state.page)) state.page = 'month';
    app.innerHTML = '';
    const main = document.createElement('div');
    app.append(main);
    await page(main);
    if (fresh && !document.body.classList.contains('pre')) enter(main);
    requestAnimationFrame(() => invoke('fit_board', { height: app.offsetHeight + 1 }));   // offsetHeight: not shrunk by the entrance's scale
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
  if (from && from !== to) {
    pill.style.transition = 'none'; pill.style.transform = from; void pill.offsetWidth;
    pill.style.transition = ''; pill.style.transform = to;
  } else pill.style.transform = to;
}
/** Re-renders, keeping the page where it was scrolled to. */
function refresh() { state.keepScroll = true; return render(); }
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
    ? b('minimize', 'subtract', 'کوچک کردن') + b('maximize', state.maximized ? 'square_multiple' : 'square', state.maximized ? 'اندازهٔ قبل' : 'تمام‌صفحه') + b('hide', 'dismiss', 'بستن', 'close')
    : b('settings', 'settings', 'تنظیمات') + b('full', 'arrow_maximize', 'پنجرهٔ بزرگ') + b('hide', 'dismiss', 'بستن', 'close');
  return `<div class="winbar">${themeSwitch()}<div class="wc-group" role="group" aria-label="پنجره">${buttons}</div></div>`;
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
    ['reminders', 'یادآور', 'alert'], ['notes', 'یادداشت', 'note'], ['tools', 'ابزار', 'toolbox']];
  return `<aside class="sidebar"><div class="brand" data-tauri-drag-region><img src="assets/app-icon.svg" width="26" height="26" alt="" data-tauri-drag-region><span class="heading" data-tauri-drag-region>روزپاد</span></div>
    ${rows.map(([id, name, ic]) => `<button class="side-row ${state.page === id ? 'on' : pages[id] ? '' : 'soon'}" data-page="${id}">${icon(ic, state.page === id)}${name}</button>`).join('')}
    <div class="grow" data-tauri-drag-region></div>
    <div class="card today-card"><div class="k">امروز</div><div class="v">${esc(state.todayLabel || '')}</div><div class="clock-rows">${clockRows()}</div>${state.wx ? `<div class="today-wx">${weatherIcon(state.wx.icon, 24)}<b>${state.wx.temp}</b><span class="muted">${esc(state.wx.words)}</span></div>` : ''}</div>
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
  else if (t.dataset.act === 'theme') toggleTheme(t);
  else if (t.dataset.act === 'minimize') tauri.window.getCurrentWindow().minimize();
  else if (t.dataset.act === 'maximize') tauri.window.getCurrentWindow().toggleMaximize();
});

// Ctrl (⌘ on the Mac) with 1 to 6 for the pages, «,» settings, F search, T today and N a new note.
const SHORTCUT_PAGES = ['month', 'upcoming', 'reminders', 'notes', 'tools', 'search'];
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
  // arrows move the selection; right is back in time in a right-to-left calendar
  if (k === 'ArrowLeft') { state.day += 1; render(); }
  else if (k === 'ArrowRight') { state.day -= 1; render(); }
  else if (k === 'ArrowDown') { state.day += 7; render(); }
  else if (k === 'ArrowUp') { state.day -= 7; render(); }
  else if (k === 'PageDown') go(1);
  else if (k === 'PageUp') go(-1);
  else if (k === 'Home' || k === 't') go(0);
});

// The small window closes itself after 90 seconds in the background.
let idle;
addEventListener('blur', () => { if (!wide && !desk && label === 'board') idle = setTimeout(() => { state.day = state.today; invoke('hide_window', { label }); }, 90000); });
addEventListener('focus', () => clearTimeout(idle));
if (wide) addEventListener('resize', async () => {
  const m = await tauri.window.getCurrentWindow().isMaximized().catch(() => false);
  if (m !== !!state.maximized) {
    state.maximized = m;
    const b = document.querySelector('[data-act=maximize]');
    if (b) { const name = m ? 'اندازهٔ قبل' : 'تمام‌صفحه'; b.innerHTML = icon(m ? 'square_multiple' : 'square'); b.dataset.tip = name; b.setAttribute('aria-label', name); }
  }
});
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
