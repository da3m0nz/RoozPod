// «یادداشت»: write a note on one side, the notes beside it.
// Notes keep RoozPod 1's marks (**bold**, ''italic'', __underline__, ~~strike~~,
// [words](address), "- " lists, "[ ] " / "[x] " checklists); the editor shows them as they look.
'use strict';

const NOTE_COLORS = ['زرد', 'صورتی', 'آبی', 'سبز'];
const MARKS = { '**': 'b', "''": 'i', '__': 'u', '~~': 's' };
const PREFIX_SHOWN = [['- ', '• '], ['[ ] ', '☐ '], ['[x] ', '☑ '], ['[X] ', '☑ ']];

// ---------- marks to HTML ----------

function inlineHtml(text) {
  const on = new Set();
  let out = '';
  const open = () => [...on].map(t => `<${t}>`).join('');
  const close = () => [...on].reverse().map(t => `</${t}>`).join('');
  let i = 0;
  while (i < text.length) {
    const two = text.slice(i, i + 2);
    if (MARKS[two]) { out += close(); on.has(MARKS[two]) ? on.delete(MARKS[two]) : on.add(MARKS[two]); out += open(); i += 2; continue; }
    const link = text.slice(i).match(/^\[([^\]\n]+)\]\(((?:https?:\/\/|www\.)[^)\s]+)\)/);
    if (link) {
      const href = link[2].startsWith('www.') ? 'https://' + link[2] : link[2];
      out += `<a href="${esc(href)}">${inlineHtml(link[1])}</a>`;
      i += link[0].length;
      continue;
    }
    out += esc(text[i]);
    i++;
  }
  return out + close();
}

/** For the editor: a div a line, list and checklist starts shown as • ☐ ☑. */
function noteToEditor(text) {
  return text.split('\n').map(line => {
    let pre = '';
    for (const [m, shown] of PREFIX_SHOWN) if (line.startsWith(m)) { pre = shown; line = line.slice(m.length); break; }
    return `<div>${esc(pre)}${inlineHtml(line) || (pre ? '' : '<br>')}</div>`;
  }).join('');
}

/** For a note's card: checklist boxes that can be ticked. */
function noteToCard(text, index) {
  return text.split('\n').map((line, k) => {
    let cls = '', box = '';
    if (line.startsWith('- ')) { cls = 'li'; line = line.slice(2); }
    else if (/^\[[ xX]\] /.test(line)) {
      const done = line[1] !== ' ';
      cls = done ? 'check done' : 'check';
      box = `<button class="box" data-n="tick" data-i="${index}" data-line="${k}" aria-label="${done ? 'برداشتن تیک' : 'تیک'}">${done ? '☑' : '☐'}</button>`;
      line = line.slice(4);
    }
    return `<div class="${cls}" dir="auto">${box}${inlineHtml(line) || '<br>'}</div>`;
  }).join('');
}

// ---------- HTML back to marks ----------

function editorToNote(root) {
  const lines = [[]];
  const walk = (node, style) => {
    if (node.nodeType === 3) { if (node.data) lines[lines.length - 1].push({ text: node.data.replace(/ /g, ' '), ...style }); return; }
    if (node.nodeType !== 1) return;
    const tag = node.tagName;
    if (tag === 'BR') { lines.push([]); return; }
    const s = { ...style };
    const w = node.style?.fontWeight;
    if (tag === 'B' || tag === 'STRONG' || w === 'bold' || Number(w) >= 600) s.b = true;
    if (tag === 'I' || tag === 'EM' || node.style?.fontStyle === 'italic') s.i = true;
    if (tag === 'U' || (node.style?.textDecoration || '').includes('underline')) s.u = true;
    if (tag === 'S' || tag === 'STRIKE' || tag === 'DEL' || (node.style?.textDecoration || '').includes('line-through')) s.s = true;
    if (tag === 'A' && node.getAttribute('href')) s.href = node.getAttribute('href');
    const block = tag === 'DIV' || tag === 'P' || tag === 'LI';
    if (block && lines[lines.length - 1].length) lines.push([]);
    for (const c of node.childNodes) walk(c, s);
    if (block && lines[lines.length - 1].length) lines.push([]);
  };
  for (const c of root.childNodes) walk(c, {});
  while (lines.length > 1 && !lines[lines.length - 1].length) lines.pop();
  const markOf = { b: '**', i: "''", u: '__', s: '~~' };
  return lines.map(runs => {
    let out = '', cur = {}, link = null;
    const toggle = next => { for (const k of ['b', 'i', 'u', 's']) if (!!cur[k] !== !!next[k]) out += markOf[k]; cur = next; };
    for (const r of runs) {
      if (r.href !== link) {
        if (link) { toggle({}); out += `](${link})`; }
        link = r.href || null;
        if (link) { toggle({}); out += '['; }
      }
      toggle(r);
      out += r.text.replace(/\n/g, ' ');
    }
    toggle({});
    if (link) out += `](${link})`;
    for (const [m, shown] of PREFIX_SHOWN) if (out.startsWith(shown)) { out = m + out.slice(shown.length); break; }
    return out;
  }).join('\n').replace(/\s+$/, '');
}

// ---------- the page ----------

state.note = { index: null, color: 0, onDay: false, html: '' };

pages.notes = async function (main) {
  const st = state.note;
  const rows = await invoke('notes');
  if (st.index != null && !rows[st.index]) st.index = null;
  const day = (await invoke('day', { day: state.day })).date;
  const formats = [['bold', 'text_bold', 'درشت'], ['italic', 'text_italic', 'کج'], ['underline', 'text_underline', 'زیرخط'],
    ['strikeThrough', 'text_strikethrough', 'خط‌خورده'], ['list', 'text_bullet_list_rtl', 'فهرست'], ['check', 'task_list_rtl', 'چک‌لیست'], ['link', 'link', 'لینک']];
  main.innerHTML = `<div class="two">
    <section class="form">
      <h1 class="heading">${st.index != null ? 'ویرایش یادداشت' : 'یادداشت تازه'}</h1>
      <div class="card editor-card">
        <div class="toolbar" role="toolbar" aria-label="قالب‌بندی">${formats.map(([cmd, ic, name]) =>
          `<button class="btn plain-icon" data-f="${cmd}" title="${name}" aria-label="${name}">${icon(ic)}</button>`).join('')}</div>
        <div class="linkbar" hidden><input id="n-url" dir="ltr" placeholder="https://…"><button class="btn prominent" data-n="link-apply">افزودن</button><button class="btn" data-n="link-cancel">انصراف</button></div>
        <div id="n-editor" class="editor" contenteditable="true" dir="auto" role="textbox" aria-multiline="true" data-placeholder="هر چه می‌خواهید بنویسید…"></div>
        <div class="hint muted">برای لینک، واژه‌ها را انتخاب کنید و «لینک» را بزنید.</div>
        <div class="row"><span>رنگ</span>${segmented('color', NOTE_COLORS.map((c, i) => [i, c]), st.color)}</div>
        <label class="row switch-row"><span class="grow-label">در کارت روز ${esc(day)}</span><input type="checkbox" class="switch" id="n-day" ${st.onDay ? 'checked' : ''}></label>
      </div>
      ${st.index != null ? `<div class="pair"><button class="btn prominent wide-btn" data-n="save">ذخیرهٔ تغییرات</button><button class="btn wide-btn" data-n="cancel">انصراف</button></div>`
        : `<button class="btn prominent wide-btn" data-n="save">افزودن یادداشت</button>`}
      <div class="feedback" id="n-feedback" role="status"></div>
    </section>
    <section class="list">
      <h2 class="section">یادداشت‌ها</h2>
      ${rows.length ? rows.map(n => `
        <article class="note-card c${n.color}">
          <div class="note-body">${noteToCard(n.text, n.index)}</div>
          <div class="note-foot">${n.date ? `<span class="muted">${esc(n.date)}</span>` : ''}<span class="grow"></span>
            <button class="btn small" data-n="pin" data-i="${n.index}">${n.pinned ? 'برداشتن از دسکتاپ' : 'روی دسکتاپ'}</button>
            <button class="btn small" data-n="edit" data-i="${n.index}">ویرایش</button>
            <button class="btn plain-icon danger" data-n="delete" data-i="${n.index}" title="حذف یادداشت">${icon('delete')}</button></div>
        </article>`).join('')
      : `<div class="card pad muted">هنوز یادداشتی ندارید. با «روی دسکتاپ»، یادداشت به‌صورت برگهٔ چسبان کنار کارهایتان می‌ماند.</div>`}
    </section></div>`;

  const ed = main.querySelector('#n-editor');
  ed.innerHTML = st.html || '<div><br></div>';
  document.execCommand('defaultParagraphSeparator', false, 'div');
  ed.addEventListener('input', () => { st.html = ed.innerHTML; if (!ed.textContent && !ed.querySelector('div')) ed.innerHTML = '<div><br></div>'; });
  main.querySelector('[data-seg=color]').addEventListener('pick', e => { st.color = e.detail; });
  main.querySelector('#n-day').addEventListener('change', e => { st.onDay = e.target.checked; });

  // the line (a div directly in the editor) the caret is on
  const caretLine = () => {
    const sel = getSelection();
    let n = sel.anchorNode;
    while (n && n.parentNode !== ed) n = n.parentNode;
    if (!n || n === ed) { if (!ed.firstChild) ed.innerHTML = '<div><br></div>'; n = ed.firstChild; }
    if (n.nodeType === 3) { const d = document.createElement('div'); n.replaceWith(d); d.append(n); n = d; }
    return n;
  };
  const setPrefix = (line, shown) => {
    const text = line.textContent;
    const had = ['• ', '☐ ', '☑ '].find(p => text.startsWith(p));
    // remove the old start from the first text
    if (had) {
      const walker = document.createTreeWalker(line, NodeFilter.SHOW_TEXT);
      let left = had.length, t;
      while (left && (t = walker.nextNode())) { const k = Math.min(left, t.data.length); t.data = t.data.slice(k); left -= k; }
    }
    if (had === shown) return;
    line.prepend(document.createTextNode(shown));
    if (line.lastChild?.nodeName === 'BR' && line.textContent) line.lastChild.remove();
  };
  let savedRange = null;
  main.querySelector('.toolbar').addEventListener('mousedown', e => e.preventDefault());   // keep the selection
  main.querySelector('.toolbar').addEventListener('click', e => {
    const b = e.target.closest('[data-f]');
    if (!b) return;
    ed.focus();
    const f = b.dataset.f;
    if (f === 'list' || f === 'check') {
      const lines = new Set();
      const sel = getSelection();
      if (sel.rangeCount && !sel.isCollapsed) { for (const l of ed.children) if (sel.containsNode(l, true)) lines.add(l); }
      if (!lines.size) lines.add(caretLine());
      for (const l of lines) setPrefix(l, f === 'list' ? '• ' : '☐ ');
    } else if (f === 'link') {
      const sel = getSelection();
      if (!sel.rangeCount || sel.isCollapsed) { feedback(main.querySelector('#n-feedback'), 'اول واژه‌هایی را که لینک می‌شوند انتخاب کنید.', true); return; }
      savedRange = sel.getRangeAt(0).cloneRange();
      main.querySelector('.linkbar').hidden = false;
      main.querySelector('#n-url').focus();
    } else document.execCommand(f);
    st.html = ed.innerHTML;
  });
  // a click on ☐ or ☑ at a line's start ticks it
  ed.addEventListener('click', e => {
    let line = e.target;
    while (line && line.parentNode !== ed) line = line.parentNode;
    if (!line || line.nodeType !== 1) return;
    const t = line.textContent, r = line.getBoundingClientRect();
    if ((t.startsWith('☐ ') || t.startsWith('☑ ')) && r.right - e.clientX < 22) { setPrefix(line, t.startsWith('☐') ? '☑ ' : '☐ '); st.html = ed.innerHTML; }
  });
  // Enter on a list or checklist line starts the next one the same way
  ed.addEventListener('keydown', e => {
    if (e.key !== 'Enter' || e.shiftKey) return;
    const line = caretLine(), t = line.textContent;
    const pre = ['• ', '☐ ', '☑ '].find(p => t.startsWith(p));
    if (!pre) return;
    if (t === pre) { e.preventDefault(); setPrefix(line, pre); return; }   // an empty item ends the list
    setTimeout(() => { const next = caretLine(); if (next !== line && !next.textContent) { next.textContent = pre === '☑ ' ? '☐ ' : pre; const r = document.createRange(); r.setStart(next.firstChild, next.firstChild.length); r.collapse(true); getSelection().removeAllRanges(); getSelection().addRange(r); } });
  });

  const fb = main.querySelector('#n-feedback');
  main.onclick = async e => {
    const b = e.target.closest('[data-n]');
    if (!b) return;
    const i = Number(b.dataset.i);
    switch (b.dataset.n) {
      case 'link-apply': {
        let url = main.querySelector('#n-url').value.trim();
        if (!/^(https?:\/\/|www\.)\S+$/.test(url)) { feedback(fb, 'نشانی باید با https:// شروع شود.', true); return; }
        if (url.startsWith('www.')) url = 'https://' + url;
        const sel = getSelection(); sel.removeAllRanges(); if (savedRange) sel.addRange(savedRange);
        document.execCommand('createLink', false, url);
        st.html = ed.innerHTML;
      } // falls through
      case 'link-cancel': main.querySelector('.linkbar').hidden = true; main.querySelector('#n-url').value = ''; break;
      case 'save': {
        const text = editorToNote(ed);
        try {
          await invoke('save_note', { index: st.index, text, color: st.color, day: st.onDay ? state.day : 0 });
          Object.assign(st, { index: null, html: '', onDay: false });
          await refresh();
          feedback(document.getElementById('n-feedback'), 'یادداشت ذخیره شد.');
        } catch (err) { feedback(fb, err, true); }
        break;
      }
      case 'cancel': Object.assign(st, { index: null, html: '', onDay: false }); refresh(); break;
      case 'edit': {
        const n = rows[i];
        Object.assign(st, { index: i, color: n.color, onDay: !!n.day, html: noteToEditor(n.text) });
        if (n.day) state.day = n.day;
        refresh();
        break;
      }
      case 'pin': await invoke('pin_note', { index: i }); refresh(); break;
      case 'tick': await invoke('toggle_check', { index: i, line: Number(b.dataset.line) }); refresh(); break;
      case 'delete':
        if (!b.classList.contains('confirm')) { b.classList.add('confirm'); b.innerHTML = 'حذف؟'; setTimeout(() => b.isConnected && refresh(), 4000); return; }
        await invoke('delete_note', { index: i }); if (st.index === i) Object.assign(st, { index: null, html: '' }); refresh(); break;
    }
  };
  // links in notes open in the browser
  main.querySelector('.list').addEventListener('click', e => {
    const a = e.target.closest('a[href]');
    if (!a) return;
    e.preventDefault();
    tauri.opener?.openUrl ? tauri.opener.openUrl(a.href) : invoke('plugin:opener|open_url', { url: a.href });
  });
};
