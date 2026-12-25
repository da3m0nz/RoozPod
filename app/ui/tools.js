// «ابزار»: the tools in a list, the chosen one beside it.
'use strict';

const TOOLS = [
  ['convert', 'تبدیل تاریخ', 'arrow_swap'],
  ['distance', 'فاصلهٔ دو تاریخ', 'arrow_autofit_width'],
  ['shift', 'جابه‌جایی تاریخ', 'calendar_arrow_right'],
  ['age', 'چند سالمه؟', 'food_cake'],
  ['world', 'ساعت جهانی', 'globe_clock'],
  ['loan', 'اقساط', 'money'],
  ['text', 'متن فارسی', 'text_grammar_wand'],
  ['check', 'اعتبارسنجی', 'shield_checkmark'],
];
const CALS = [[0, 'شمسی'], [1, 'میلادی'], [2, 'قمری']];
const LOAN_KINDS = [[0, 'وام بانکی'], [1, 'قرض‌الحسنه'], [2, 'چهار قسطی']];

state.tool = { mode: 'convert', cal: 0, a: 0, b: 0, born: 0, days: 30, back: 0, live: true,
  loan: 0, amount: '', months: 12, rate: [23, 4, 0], text: '', number: '' };

/** A result card: label on the right, value on the left. */
const resultRows = rows => `<div class="card rows">${rows.map(r =>
  `<div class="row result"><span class="muted">${esc(r.label)}</span><b class="${r.accent ? 'accent' : ''}">${esc(r.value)}</b></div>`).join('')}</div>`;
const dateLabel = (label, key) => `<div class="label-row"><span class="label">${label}</span><button class="link" data-t="today" data-k="${key}">امروز</button></div>
  <div class="card pad" id="t-${key}"></div>`;
const stepper = (label, value, key) => `<div class="row"><span>${label}</span><span class="stepper">
  <button class="btn round" data-t="step" data-k="${key}" data-d="1" aria-label="بیشتر">+</button><b>${value}</b>
  <button class="btn round" data-t="step" data-k="${key}" data-d="-1" aria-label="کمتر">−</button></span></div>`;
const note = text => `<p class="caption">${text}</p>`;

async function copyText(s) {
  try { await navigator.clipboard.writeText(s); return true; } catch (_) {
    const t = document.createElement('textarea'); t.value = s; document.body.append(t); t.select();
    const ok = document.execCommand('copy'); t.remove(); return ok;
  }
}

const tools = {
  async convert(el, t) {
    el.innerHTML = `<h2 class="section">تقویم مبدأ</h2>${segmented('cal', CALS, t.cal)}
      ${dateLabel('تاریخ', 'a')}<div id="t-out"></div>`;
    const show = async () => { el.querySelector('#t-out').innerHTML = resultRows(await invoke('convert_date', { day: t.a, cal: t.cal })); };
    datePicker(el.querySelector('#t-a'), t.a, j => { t.a = j; show(); }, t.cal);
    show();
  },
  async distance(el, t) {
    el.innerHTML = `<h2 class="section">تقویم</h2>${segmented('cal', CALS, t.cal)}
      ${dateLabel('از تاریخ', 'a')}${dateLabel('تا تاریخ', 'b')}<div id="t-out"></div>
      ${note('روز کاری: بدون جمعه‌ها و تعطیلات رسمی.')}`;
    const show = async () => { el.querySelector('#t-out').innerHTML = resultRows(await invoke('distance', { a: t.a, b: t.b, cal: t.cal })); };
    datePicker(el.querySelector('#t-a'), t.a, j => { t.a = j; show(); }, t.cal);
    datePicker(el.querySelector('#t-b'), t.b, j => { t.b = j; show(); }, t.cal);
    show();
  },
  async shift(el, t) {
    const presets = [[7, 'یک هفته'], [30, 'یک ماه'], [90, 'سه ماه'], [365, 'یک سال']];
    el.innerHTML = `<h2 class="section">تقویم</h2>${segmented('cal', CALS, t.cal)}${dateLabel('از تاریخ', 'a')}
      <div class="card rows">
        <div class="row"><span>جهت</span>${segmented('back', [[0, 'بعد'], [1, 'قبل']], t.back)}</div>
        <div class="row"><span>چند روز</span><input id="t-days" class="num" inputmode="numeric" value="${fa(t.days)}" aria-label="چند روز"></div>
        <div class="row"><span>سریع</span>${segmented('preset', presets, presets.some(p => p[0] === t.days) ? t.days : -1)}</div>
      </div><div id="t-out"></div>`;
    const show = async () => {
      const r = await invoke('shift', { day: t.a, days: t.back ? -t.days : t.days });
      el.querySelector('#t-out').innerHTML = r ? `<div class="card pad shifted"><div class="heading">${esc(r.head)}</div>
        <div class="muted">${esc(r.line)}</div><b class="accent">${esc(r.relative)}</b></div>` : '';
    };
    datePicker(el.querySelector('#t-a'), t.a, j => { t.a = j; show(); }, t.cal);
    el.querySelector('[data-seg=back]').addEventListener('pick', e => { t.back = e.detail; show(); });
    el.querySelector('[data-seg=preset]').addEventListener('pick', e => { t.days = e.detail; refresh(); });
    el.querySelector('#t-days').addEventListener('input', e => {
      const n = Number(latin(e.target.value).replace(/\D/g, '')); t.days = Math.min(n, 36500); show();
    });
    show();
  },
  async age(el, t) {
    el.innerHTML = `<h2 class="section">تقویم تاریخ تولد</h2>${segmented('cal', CALS, t.cal)}
      <div class="label-row"><span class="label">تاریخ تولد</span></div><div class="card pad" id="t-born"></div><div id="t-out"></div>
      ${note('روش محاسبه: سال‌های کامل از روز تولد به تقویم میلادی، همان روشی که ادارات رسمی آمریکا و اروپا به کار می‌برند. متولدان ۲۹ فوریه در سال‌های غیرکبیسه از ۱ مارس یک سال بزرگ‌تر می‌شوند.')}`;
    const show = async () => {
      const r = await invoke('age', { born: t.born });
      el.querySelector('#t-out').innerHTML = r.future ? `<div class="card pad muted center">تاریخ تولد نمی‌تواند در آینده باشد.</div>`
        : `<div class="card age"><div class="age-head"><b class="hero accent">${r.years}</b><div><div class="heading">سن شما</div><div class="muted">سال تمام</div></div></div>${resultRows(r.rows).replace('card rows', 'rows')}</div>`;
    };
    datePicker(el.querySelector('#t-born'), t.born, j => { t.born = j; show(); }, t.cal);
    show();
  },
  async world(el, t) {
    const [home, homeOff, cities] = await invoke('world_time');
    const two = n => fa(String(n).padStart(2, '0'));
    const clock = sec => { sec = ((sec % 86400) + 86400) % 86400; const h = Math.floor(sec / 3600), rest = `${two(Math.floor(sec / 60) % 60)}:${two(sec % 60)}`;
      return state.settings?.hour12 ? `${fa(String(h % 12 || 12))}:${rest} ${h < 12 ? 'ق.ظ' : 'ب.ظ'}` : `${two(h)}:${rest}`; };
    // the moment shown, in seconds since UTC midnight of today (home's today)
    const moment = () => {
      const now = Date.now() / 1000;
      if (t.live) return Math.floor(now);
      const homeMidnight = Math.floor((now + homeOff * 60) / 86400) * 86400 - homeOff * 60;
      return homeMidnight + t.secs;
    };
    const dayOf = (m, off) => Math.floor((m + off * 60) / 86400);
    const rows = () => {
      const m = moment(), base = dayOf(m, homeOff);
      return cities.map(([c, off]) => { const d = dayOf(m, off) - base;
        return `<div class="card world"><span>${esc(c)}</span><span class="muted">${d < 0 ? 'دیروز' : d > 0 ? 'فردا' : 'امروز'}</span><b dir="ltr">${clock(m + off * 60)}</b></div>`; }).join('');
    };
    if (t.secs === undefined) { const n = new Date(); t.secs = n.getHours() * 3600 + n.getMinutes() * 60; }
    el.innerHTML = `${segmented('wmode', [[1, 'اکنون'], [0, 'زمان دلخواه']], t.live ? 1 : 0)}
      <div class="card rows">
        <div class="row result home-clock"><span>${esc(home)}</span><span class="spacer"></span>${t.live
          ? `<b class="big" dir="ltr" id="w-home">${clock(moment() + homeOff * 60)}</b>`
          : `<span class="timepick" dir="ltr" id="w-time">${[['h', 24, 'ساعت'], ['m', 60, 'دقیقه'], ['s', 60, 'ثانیه']].map(([k, n, label], i) => {
              const v = [Math.floor(t.secs / 3600), Math.floor(t.secs / 60) % 60, t.secs % 60][i];
              return `<select data-w="${k}" aria-label="${label}">${[...Array(n)].map((_, x) => `<option value="${x}" ${x === v ? 'selected' : ''}>${two(x)}</option>`).join('')}</select>`; }).join('<b>:</b>')}</span>`}</div>
      </div>
      <div class="world-grid" id="w-rows">${rows()}</div>
      ${note(t.live ? 'ساعت‌ها با ساعت کامپیوتر جلو می‌روند. ساعت دوم و سوم تنظیمات اول می‌آیند.' : 'ساعتی را در شهر خودتان، تا ثانیه، بنویسید تا همان لحظه را در شهرهای دیگر ببینید.')}`;
    el.querySelector('[data-seg=wmode]').addEventListener('pick', e => { t.live = e.detail === 1; refresh(); });
    clearInterval(state.worldTimer);
    if (t.live) {
      state.worldTimer = setInterval(() => {
        if (!el.isConnected) return clearInterval(state.worldTimer);
        el.querySelector('#w-home').textContent = clock(moment() + homeOff * 60);
        el.querySelector('#w-rows').innerHTML = rows();
      }, 1000);
    } else {
      el.querySelector('#w-time').addEventListener('change', () => {
        const [h, m, sec] = [...el.querySelectorAll('#w-time select')].map(x => Number(x.value));
        t.secs = h * 3600 + m * 60 + sec;
        el.querySelector('#w-rows').innerHTML = rows();
      });
    }
  },
  async loan(el, t) {
    const rate = t.rate[t.loan];
    el.innerHTML = `${segmented('loan', LOAN_KINDS, t.loan)}
      <div class="card rows">
        <label class="row"><span>مبلغ</span><input id="t-amount" class="num" inputmode="numeric" placeholder="به ${state.settings.rial ? 'ریال' : 'تومان'}، مثلاً ۵۰٬۰۰۰٬۰۰۰" value="${esc(groupDigits(t.amount))}"></label>
        ${t.loan < 2 ? stepper('تعداد قسط', fa(t.months) + ' ماه', 'months') : ''}
        ${stepper(t.loan < 2 ? 'سود سالانه' : 'کارمزد', fa(rate) + '٪', 'rate')}
      </div>
      ${note(t.loan === 2 ? '۲۵٪ هنگام خرید و سه قسط ماهانه، مثل اسنپ‌پی، ترب‌پی، و دیجی‌پی. کارمزد هر سرویس و هر خرید فرق دارد. آن را از خود سرویس بپرسید.'
        : t.loan ? 'قرض‌الحسنه معمولاً ۴٪ کارمزد سالانه دارد.' : 'سقف سود تسهیلات بانکی ۲۳٪ است. نرخ وام خودتان را از قرارداد ببینید.')}
      <div id="t-out"></div>`;
    const show = async () => {
      const rows = await invoke('loan', { amount: t.amount, rate: t.rate[t.loan], months: t.months, kind: t.loan });
      el.querySelector('#t-out').innerHTML = rows.length ? resultRows(rows)
        + (t.loan < 2 ? `<button class="btn tinted wide-btn" data-t="remind">یادآور ماهانهٔ اقساط</button><div class="feedback" id="t-fb" role="status"></div>` : '') : '';
    };
    el.querySelector('[data-seg=loan]').addEventListener('pick', e => { t.loan = e.detail; refresh(); });
    const input = el.querySelector('#t-amount');
    input.addEventListener('input', () => {
      // keep the caret after the same digit while the separators move
      const before = latin(input.value.slice(0, input.selectionStart)).replace(/\D/g, '').length;
      t.amount = latin(input.value).replace(/\D/g, '');
      input.value = groupDigits(t.amount);
      let i = 0, seen = 0;
      while (i < input.value.length && seen < before) { if (/[۰-۹0-9]/.test(input.value[i])) seen++; i++; }
      input.setSelectionRange(i, i);
      show();
    });
    show();
  },
  async text(el, t) {
    el.innerHTML = `<div class="card text-card"><textarea id="t-text" dir="auto" placeholder="متن را اینجا بچسبانید" aria-label="متن">${esc(t.text)}</textarea></div>
      <div class="buttons"><button class="btn prominent" data-t="fix" data-op="clean">ویرایش متن فارسی</button>
        <button class="btn" data-t="fix" data-op="fa">اعداد به فارسی</button><button class="btn" data-t="fix" data-op="en">اعداد به انگلیسی</button>
        <span class="spacer"></span><button class="btn" data-t="copy">${icon('copy')}کپی</button></div>
      <div class="feedback" id="t-fb" role="status"></div>
      ${note('«ویرایش متن فارسی» ی و ک عربی، اعداد عربی، فاصله‌های اضافی، فاصلهٔ پیش از نشانه‌ها، و نیم‌فاصلهٔ «می»، «نمی»، و «ها» را درست می‌کند.')}`;
    el.querySelector('#t-text').addEventListener('input', e => { t.text = e.target.value; });
  },
  async check(el, t) {
    el.innerHTML = `<label class="search-well">${icon('shield_checkmark')}<input id="t-number" dir="auto" placeholder="کد ملی، شماره کارت، شبا، یا موبایل" value="${esc(t.number)}" aria-label="شماره"></label>
      <div id="t-out"></div>${note('همه‌چیز روی همین کامپیوتر بررسی می‌شود و چیزی فرستاده نمی‌شود.')}`;
    const input = el.querySelector('#t-number');
    const show = async () => {
      if (!t.number.trim()) { el.querySelector('#t-out').innerHTML = ''; return; }
      const c = await invoke('check_number', { text: t.number });
      el.querySelector('#t-out').innerHTML = !c.known
        ? `<div class="card pad muted">این را نشناختم. کد ملی ۱۰ رقم، کارت ۱۶ رقم، شبا ۲۴ رقم پس از IR، و موبایل ۱۱ رقم است.</div>`
        : `<div class="card rows"><div class="row result"><span class="muted">${esc(c.kind)}</span><b class="${c.ok ? 'accent' : 'red'}">${c.ok ? 'درست است' : 'نادرست است'}</b></div>
          ${c.detail ? `<div class="row result"><span class="muted">${esc(c.detail_label)}</span><b>${esc(c.detail)}</b></div>` : ''}</div>`;
    };
    input.addEventListener('input', () => { t.number = input.value; show(); });
    show();
    input.focus();
  },
};

/** "50000000" → "۵۰٬۰۰۰٬۰۰۰", for the amount while it is typed. */
const groupDigits = s => fa(latin(s).replace(/\D/g, '').replace(/\B(?=(\d{3})+(?!\d))/g, '٬'));

/** Persian and Arabic digits to Latin ones. */

pages.tools = async function (main) {
  const t = state.tool;
  for (const k of ['a', 'b']) if (!t[k]) t[k] = state.today;
  if (!t.born) t.born = 2451290;   // 1 Ordibehesht 1378 (21 April 1999)
  main.innerHTML = `<div class="tools">
    <nav class="card tool-list" aria-label="ابزارها">${TOOLS.map(([id, name, ic]) =>
      `<button class="side-row ${t.mode === id ? 'on' : ''}" data-t="mode" data-k="${id}">${icon(ic, t.mode === id)}${name}</button>`).join('')}</nav>
    <section class="tool" id="t-body"><h1 class="heading">${TOOLS.find(x => x[0] === t.mode)[1]}</h1><div></div></section></div>`;
  const body = main.querySelector('#t-body > div');
  await tools[t.mode](body, t);
  const cal = body.querySelector('[data-seg=cal]');
  if (cal) cal.addEventListener('pick', e => { t.cal = e.detail; refresh(); });
  main.onclick = async e => {
    const b = e.target.closest('[data-t]');
    if (!b) return;
    e.stopPropagation();
    const k = b.dataset.k;
    switch (b.dataset.t) {
      case 'mode': t.mode = k; render(); break;
      case 'today': t[k] = state.today; refresh(); break;
      case 'step': {
        const d = Number(b.dataset.d);
        if (k === 'months') t.months = Math.min(120, Math.max(1, t.months + d * (t.months >= 24 ? 6 : 1)));
        else t.rate[t.loan] = Math.min(60, Math.max(0, t.rate[t.loan] + d));
        refresh(); break;
      }
      case 'remind': {
        const fb = main.querySelector('#t-fb');
        try {
          await invoke('add_reminder', { day: state.today + 30, minute: 540, repeat: 1, lead: 2, title: 'قسط وام', note: '' });
          feedback(fb, 'یادآور ماهانه از ماه بعد گذاشته شد.');
        } catch (err) { feedback(fb, String(err), true); }
        break;
      }
      case 'fix': {
        const [text, n] = await invoke('fix_text', { text: t.text, op: b.dataset.op });
        t.text = text; main.querySelector('#t-text').value = text;
        const copied = text && await copyText(text);
        feedback(main.querySelector('#t-fb'), n ? `${fa(n)} مورد درست شد${copied ? ' و متن کپی شد' : ''}.` : 'چیزی برای درست کردن نبود.');
        break;
      }
      case 'copy': feedback(main.querySelector('#t-fb'), t.text && await copyText(t.text) ? 'کپی شد.' : 'متنی نیست.', !t.text); break;
    }
  };
};
