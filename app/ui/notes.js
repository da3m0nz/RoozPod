// «یادداشت»: the notes on one side, the open note in an editor beside it.
// The editor is Tiptap (MIT, tools/editor → vendor/editor.js), loaded the first time the page opens.
// Notes are kept as text with RoozPod 1's marks, so the tray, the day card and search can read them:
//   **bold**  ''italic''  __underline__  ~~strike~~  ==highlight==  [words](address)
//   lines: "# " "## " "### " headings, "- " list, "1. " numbered, "[ ] " / "[x] " checklist,
//   "> " quote, "---" divider; two spaces before a list line for each level it is nested in.
'use strict';

const NOTE_COLORS = [['زرد', '#E0A23B'], ['صورتی', '#E2664C'], ['آبی', '#3B4FD2'], ['سبز', '#4F8A5B']];
const MARKS = [['**', 'bold'], ["''", 'italic'], ['__', 'underline'], ['~~', 'strike'], ['==', 'highlight']];

// ---------- text → editor (Tiptap JSON) ----------

function inlineNodes(text) {
  const out = [], on = new Set();
  let buf = '';
  const flush = () => {
    if (!buf) return;
    const marks = [...on].map(type => ({ type }));
    out.push(marks.length ? { type: 'text', text: buf, marks } : { type: 'text', text: buf });
    buf = '';
  };
  let i = 0;
  while (i < text.length) {
    const mark = MARKS.find(([m]) => text.startsWith(m, i));
    if (mark) { flush(); on.has(mark[1]) ? on.delete(mark[1]) : on.add(mark[1]); i += 2; continue; }
    const link = text.slice(i).match(/^\[([^\]\n]+)\]\(((?:https?:\/\/|www\.)[^)\s]+)\)/);
    if (link) {
      flush();
      const href = link[2].startsWith('www.') ? 'https://' + link[2] : link[2];
      for (const n of inlineNodes(link[1])) {
        const marks = [...on].map(type => ({ type })).concat(n.marks || [], [{ type: 'link', attrs: { href } }]);
        out.push({ type: 'text', text: n.text, marks });
      }
      i += link[0].length;
      continue;
    }
    buf += text[i++];
  }
  flush();
  return out;
}

const para = text => { const c = inlineNodes(text); return c.length ? { type: 'paragraph', content: c } : { type: 'paragraph' }; };

function noteToDoc(text) {
  const doc = { type: 'doc', content: [] };
  let stack = [];   // the open lists, outermost first: { level, kind, node }
  let quote = null;
  for (const raw of (text || '').split('\n')) {
    const spaces = raw.match(/^ */)[0].length, level = Math.floor(spaces / 2), line = raw.slice(spaces);
    let m, kind = null, item = null, rest = line, start = 1;
    if ((m = line.match(/^- (.*)$/))) { kind = 'bulletList'; rest = m[1]; item = { type: 'listItem' }; }
    else if ((m = line.match(/^(\d+)[.)] (.*)$/))) { kind = 'orderedList'; rest = m[2]; start = Number(m[1]); item = { type: 'listItem' }; }
    else if ((m = line.match(/^\[([ xX])\] (.*)$/))) { kind = 'taskList'; rest = m[2]; item = { type: 'taskItem', attrs: { checked: m[1] !== ' ' } }; }
    if (kind) {
      quote = null;
      const top = () => stack[stack.length - 1];
      while (stack.length && (top().level > level || (top().level === level && top().kind !== kind))) stack.pop();
      if (!stack.length || top().level < level) {
        const list = { type: kind, content: [] };
        if (kind === 'orderedList' && start > 1) list.attrs = { start };
        if (stack.length) { const items = top().node.content; items[items.length - 1].content.push(list); }
        else doc.content.push(list);
        stack.push({ level: stack.length ? level : 0, kind, node: list });
      }
      item.content = [para(rest)];
      top().node.content.push(item);
      continue;
    }
    // an indented line under a list item carries on that item
    if (spaces && stack.length) { const items = stack[stack.length - 1].node.content; items[items.length - 1].content.push(para(line)); continue; }
    stack = [];
    if ((m = line.match(/^> ?(.*)$/))) {
      if (!quote) { quote = { type: 'blockquote', content: [] }; doc.content.push(quote); }
      quote.content.push(para(m[1]));
      continue;
    }
    quote = null;
    if ((m = line.match(/^(#{1,3}) (.*)$/))) { const c = inlineNodes(m[2]); doc.content.push({ type: 'heading', attrs: { level: m[1].length }, ...(c.length ? { content: c } : {}) }); }
    else if (line === '---') doc.content.push({ type: 'horizontalRule' });
    else doc.content.push(para(line));
  }
  if (!doc.content.length) doc.content.push({ type: 'paragraph' });
  return doc;
}

// ---------- editor → text ----------

function inlineText(node) {
  let out = '', cur = new Set(), link = null;
  const closeAll = () => { for (const [m, t] of [...MARKS].reverse()) if (cur.has(t)) out += m; cur = new Set(); };
  for (const n of node.content || []) {
    if (n.type === 'hardBreak') { out += ' '; continue; }
    const marks = new Set((n.marks || []).map(m => m.type).filter(t => t !== 'link'));
    const href = (n.marks || []).find(m => m.type === 'link')?.attrs.href || null;
    if (href !== link) { closeAll(); if (link) out += `](${link})`; if (href) out += '['; link = href; }
    for (const [m, t] of [...MARKS].reverse()) if (cur.has(t) && !marks.has(t)) { out += m; cur.delete(t); }
    for (const [m, t] of MARKS) if (marks.has(t) && !cur.has(t)) { out += m; cur.add(t); }
    out += n.text || '';
  }
  closeAll();
  if (link) out += `](${link})`;
  return out;
}

function docToNote(doc) {
  const lines = [];
  const block = (n, level) => {
    const pad = '  '.repeat(level);
    switch (n.type) {
      case 'paragraph': lines.push(pad + inlineText(n)); break;
      case 'heading': lines.push('#'.repeat(n.attrs.level) + ' ' + inlineText(n)); break;
      case 'horizontalRule': lines.push('---'); break;
      case 'blockquote': for (const c of n.content || []) lines.push('> ' + inlineText(c)); break;
      case 'bulletList': case 'orderedList': case 'taskList':
        (n.content || []).forEach((item, k) => {
          const mark = n.type === 'bulletList' ? '- ' : n.type === 'orderedList' ? `${(n.attrs?.start || 1) + k}. ` : `[${item.attrs?.checked ? 'x' : ' '}] `;
          (item.content || []).forEach((c, j) => {
            if (j === 0 && c.type === 'paragraph') lines.push(pad + mark + inlineText(c));
            else if (c.type === 'paragraph') lines.push('  '.repeat(level + 1) + inlineText(c));
            else block(c, level + 1);
          });
        });
        break;
      default: for (const c of n.content || []) block(c, level);
    }
  };
  for (const n of doc.content || []) block(n, 0);
  while (lines.length && !lines[lines.length - 1].trim()) lines.pop();
  return lines.join('\n');
}

/** A note's lines without marks, for its title and excerpt in the list. */
function notePlain(text) {
  return text.split('\n').map(l => l.trim().replace(/^(#{1,3}|-|\d+[.)]|>|\[[ xX]\])\s/, '').replace(/^---$/, ''))
    .map(l => l.replace(/\[([^\]\n]+)\]\(([^)\s]+)\)/g, '$1').replace(/\*\*|''|__|~~|==/g, '')).filter(l => l.trim());
}

// ---------- the page ----------

state.note = { index: null, color: 0, onDay: false, query: '', fresh: true };
let noteEditor = null, noteTimer = 0;

function loadEditor() {
  if (window.RoozEditor) return Promise.resolve();
  return new Promise((ok, fail) => { const s = document.createElement('script'); s.src = 'vendor/editor.js'; s.onload = ok; s.onerror = fail; document.head.append(s); });
}

/** Saves the note being written now, if it has changed since the last save. */
async function flushNote() {
  if (!noteTimer || !noteEditor || noteEditor.isDestroyed) return;
  clearTimeout(noteTimer);
  noteTimer = 0;
  const st = state.note, text = docToNote(noteEditor.getJSON());
  if (!notePlain(text).length) {
    // all of an open note's text was removed: the note goes, and what is written next is a new note
    if (st.index != null) { state.quietUntil = Date.now() + 1500; await invoke('delete_note', { index: st.index }); st.index = null; st.saved = ''; st.dirty = false; st.emptied = true; }
    return;
  }
  if (text === st.saved && !st.dirty) return;
  st.saved = text; st.dirty = false;
  state.quietUntil = Date.now() + 1500;
  await invoke('save_note', { index: st.index, text, color: st.color, day: st.onDay ? state.day : 0 });
  if (st.index == null) st.index = 0;   // a new note goes first
}

pages.notes = async function (main) {
  const st = state.note;
  if (state.newNote) { state.newNote = false; Object.assign(st, { index: null, onDay: false, fresh: true }); }
  if (state.openNote != null) {   // a double click on a sticky note
    const n = (await invoke('notes'))[state.openNote];
    if (n) { Object.assign(st, { index: state.openNote, color: n.color & 3, onDay: !!n.day, fresh: true }); if (n.day) state.day = n.day; }
    state.openNote = null;
  }
  await loadEditor();
  let rows = await invoke('notes');
  if (st.index != null && !rows[st.index]) Object.assign(st, { index: null, fresh: true });
  const day = (await invoke('day', { day: state.day })).date;
  const open = st.index != null ? rows[st.index] : null;
  const tools = [
    ['undo', 'arrow_undo', 'برگرداندن (Ctrl+Z)'], ['redo', 'arrow_redo', 'دوباره (Ctrl+Shift+Z)'], '|',
    ['h1', 'text_header_1', 'عنوان'], ['h2', 'text_header_2', 'زیرعنوان'], '|',
    ['bold', 'text_bold', 'درشت (Ctrl+B)'], ['italic', 'text_italic', 'کج (Ctrl+I)'], ['underline', 'text_underline', 'زیرخط (Ctrl+U)'],
    ['strike', 'text_strikethrough', 'خط‌خورده'], ['highlight', 'highlight', 'پررنگ‌نما'], '|',
    ['bulletList', 'text_bullet_list_rtl', 'فهرست'], ['orderedList', 'text_number_list_rtl', 'فهرست شماره‌دار'], ['taskList', 'task_list_rtl', 'چک‌لیست'], '|',
    ['blockquote', 'text_quote', 'نقل‌قول'], ['hr', 'line_horizontal_1', 'خط جداکننده'], ['link', 'link', 'لینک (Ctrl+K)'],
  ];
  main.innerHTML = `<div class="page-head"><h1 class="heading">یادداشت‌ها</h1><span class="muted">${rows.length ? fa(rows.length) + ' یادداشت' : ''}</span></div>
    <div class="notes-page">
      <aside class="notes-side">
        <button class="btn tinted wide-btn new-note" data-n="new">${icon('note_add')}یادداشت تازه</button>
        <div class="label-row"><span class="label">همهٔ یادداشت‌ها</span></div>
        <label class="search-well slim">${icon('search')}<input id="n-q" dir="auto" placeholder="جست‌وجو در یادداشت‌ها" value="${esc(st.query)}" aria-label="جست‌وجو در یادداشت‌ها"></label>
        <div class="note-list" id="n-list" role="listbox" aria-label="یادداشت‌ها"></div>
      </aside>
      <section class="notes-main">
        <div class="label-row"><span class="label" id="n-title">${open ? 'ویرایش یادداشت' : 'یادداشت تازه'}</span><span class="muted small-text" id="n-status" role="status"></span></div>
        <div class="card editor-card c${st.color}">
          <div class="toolbar" role="toolbar" aria-label="قالب‌بندی">${tools.map(t => t === '|' ? '<i class="sep"></i>'
            : `<button class="btn plain-icon" data-f="${t[0]}" title="${t[2]}" aria-label="${t[2]}">${icon(t[1])}</button>`).join('')}</div>
          <div class="linkbar" hidden><input id="n-url" dir="ltr" placeholder="https://…" aria-label="نشانی لینک"><button class="btn prominent" data-n="link-apply">افزودن</button><button class="btn" data-n="link-remove">برداشتن</button><button class="btn" data-n="link-cancel">انصراف</button></div>
          <div id="n-editor" class="editor-host"></div>
          <div class="editor-foot">
            <div class="colors" role="radiogroup" aria-label="رنگ">${NOTE_COLORS.map(([name, c], i) =>
              `<button class="dot ${i === st.color ? 'on' : ''}" style="--dot:${c}" data-n="color" data-i="${i}" role="radio" aria-checked="${i === st.color}" title="${name}" aria-label="${name}"></button>`).join('')}</div>
            <label class="day-toggle" title="این یادداشت در کارت روز ${esc(day)} هم دیده شود"><input type="checkbox" class="switch" id="n-day" ${st.onDay ? 'checked' : ''}>در کارت ${esc(day)}</label>
            <span class="grow"></span>
            <span class="muted small-text" id="n-count"></span>
            ${open ? `<button class="btn plain-icon ${open.pinned ? 'on' : ''}" data-n="pin" title="${open.pinned ? 'برداشتن از دسکتاپ' : 'روی دسکتاپ، مثل برگهٔ چسبان'}" aria-label="روی دسکتاپ">${icon('pin', open.pinned)}</button>
              <button class="btn plain-icon danger" data-n="delete" title="حذف یادداشت" aria-label="حذف یادداشت">${icon('delete')}</button>` : ''}
          </div>
        </div>
      </section>
    </div>`;

  const list = main.querySelector('#n-list');
  const drawList = () => {
    const q = st.query.trim().toLowerCase();
    const shown = rows.filter(n => !q || notePlain(n.text).join(' ').toLowerCase().includes(q));
    list.innerHTML = shown.length ? shown.map(n => {
      const [title = 'بی‌عنوان', ...rest] = notePlain(n.text);
      return `<div class="note-item ${n.index === st.index ? 'on' : ''}" data-n="open" data-i="${n.index}" role="option" tabindex="0" aria-selected="${n.index === st.index}" style="--dot:${NOTE_COLORS[n.color & 3][1]}">
        <b dir="auto">${esc(title)}</b><span class="muted" dir="auto">${esc(rest.join(' ـ ')) || '&nbsp;'}</span>
        <small class="faint">${n.pinned ? `${icon('pin', true)}<span>روی دسکتاپ</span>` : ''}${n.pinned && n.date ? '<span>ـ</span>' : ''}${n.date ? `<span>${esc(n.date)}</span>` : ''}</small>
        <span class="note-acts">
          <button class="btn plain-icon" data-n="share" data-i="${n.index}" title="هم‌رسانی متن" aria-label="هم‌رسانی متن">${icon('share')}</button>
          <button class="btn plain-icon" data-n="copy" data-i="${n.index}" title="رونوشت" aria-label="رونوشت از یادداشت">${icon('copy_add')}</button>
          <button class="btn plain-icon danger" data-n="remove" data-i="${n.index}" title="حذف" aria-label="حذف یادداشت">${icon('delete')}</button></span></div>`;
    }).join('') : `<p class="muted center pad">${q ? 'یادداشتی پیدا نشد.' : 'هنوز یادداشتی ندارید. همین‌جا بنویسید؛ خودکار ذخیره می‌شود.'}</p>`;
  };
  drawList();

  // the editor
  noteEditor?.destroy();
  const status = main.querySelector('#n-status'), count = main.querySelector('#n-count');
  const words = ed => { const d = ed.state.doc, t = d.textBetween(0, d.content.size, ' ', ' ').trim(); return t ? t.split(/\s+/).length : 0; };
  const showState = ed => {
    count.textContent = `${fa(words(ed))} واژه`;
    for (const b of main.querySelectorAll('[data-f]')) {
      const f = b.dataset.f;
      const on = f === 'h1' ? ed.isActive('heading', { level: 1 }) : f === 'h2' ? ed.isActive('heading', { level: 2 })
        : ['undo', 'redo', 'hr'].includes(f) ? false : ed.isActive(f);
      if (b.classList.contains('on') !== on) { b.classList.toggle('on', on); b.innerHTML = icon(tools.find(t => t[0] === f)[1], on); }
      if (f === 'undo') b.disabled = !ed.can().undo();
      if (f === 'redo') b.disabled = !ed.can().redo();
    }
  };
  const save = async () => {
    const wasNew = st.index == null;
    try {
      await flushNote();
      if (wasNew && st.index != null) main.querySelector('#n-title').textContent = 'ویرایش یادداشت';
      if (st.emptied) { st.emptied = false; main.querySelector('#n-title').textContent = 'یادداشت تازه'; rows = await invoke('notes'); drawList(); status.textContent = 'یادداشت خالی حذف شد'; return; }
      rows = await invoke('notes');
      drawList();
      if (!noteTimer) status.textContent = 'ذخیره شد';
    } catch (err) { status.textContent = err; }
  };
  const later = () => {
    if (docToNote(noteEditor.getJSON()) === st.saved && !(st.index != null && !notePlain(st.saved).length)) return;   // e.g. the editor adding an empty line after a list
    status.textContent = 'در حال نوشتن…'; clearTimeout(noteTimer); noteTimer = setTimeout(save, 700);
  };
  noteEditor = RoozEditor.create(main.querySelector('#n-editor'), {
    content: noteToDoc(open ? open.text : ''),
    placeholder: 'بنویسید… با # عنوان، با - فهرست، با [ ] چک‌لیست',
    onUpdate: ed => { showState(ed); later(); },
    onSelection: showState,
  });
  st.saved = open ? open.text : '';
  // Focus in two steps: in WebKitGTK, focusing the view changes the selection at once, so one
  // command that both focuses and moves the caret would apply a transaction that is already old.
  followKeyboard(main.querySelector('#n-editor'));
  if (st.fresh) setTimeout(() => { if (noteEditor.isDestroyed) return; noteEditor.view.focus(); noteEditor.commands.setTextSelection(open ? noteEditor.state.doc.content.size : 1); });
  showState(noteEditor);
  st.fresh = false;
  const touch = () => { st.dirty = true; noteTimer = noteTimer || -1; save(); };   // a change outside the text, saved now

  main.querySelector('#n-q').addEventListener('input', e => { st.query = e.target.value; drawList(); });
  main.querySelector('#n-day').addEventListener('change', e => { st.onDay = e.target.checked; if (st.index != null) touch(); });
  main.querySelector('.toolbar').addEventListener('mousedown', e => e.preventDefault());   // keep the selection
  const linkbar = main.querySelector('.linkbar'), url = main.querySelector('#n-url');
  const openLink = () => { linkbar.hidden = false; url.value = noteEditor.getAttributes('link').href || ''; url.focus(); };
  main.querySelector('.toolbar').addEventListener('click', e => {
    const f = e.target.closest('[data-f]')?.dataset.f;
    if (!f) return;
    if (f === 'link') { openLink(); return; }
    const c = noteEditor.chain().focus();
    ({
      undo: () => c.undo(), redo: () => c.redo(), h1: () => c.toggleHeading({ level: 1 }), h2: () => c.toggleHeading({ level: 2 }),
      bold: () => c.toggleBold(), italic: () => c.toggleItalic(), underline: () => c.toggleUnderline(), strike: () => c.toggleStrike(),
      highlight: () => c.toggleHighlight(), bulletList: () => c.toggleBulletList(), orderedList: () => c.toggleOrderedList(),
      taskList: () => c.toggleTaskList(), blockquote: () => c.toggleBlockquote(), hr: () => c.setHorizontalRule(),
    })[f]().run();
  });
  main.querySelector('#n-editor').addEventListener('keydown', e => { if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); openLink(); } });
  url.addEventListener('keydown', e => { if (e.key === 'Enter') main.querySelector('[data-n=link-apply]').click(); if (e.key === 'Escape') main.querySelector('[data-n=link-cancel]').click(); });

  list.onkeydown = e => { if ((e.key === 'Enter' || e.key === ' ') && e.target.matches('.note-item')) { e.preventDefault(); e.target.click(); } };
  main.onclick = async e => {
    // Ctrl+click (⌘+click) opens a link in the browser; a plain click puts the caret in it
    const a = e.target.closest('.note-editor a[href]');
    if (a && (e.ctrlKey || e.metaKey)) { e.preventDefault(); tauri.opener?.openUrl ? tauri.opener.openUrl(a.href) : invoke('plugin:opener|open_url', { url: a.href }); return; }
    const b = e.target.closest('[data-n]');
    if (!b) return;
    const i = Number(b.dataset.i);
    switch (b.dataset.n) {
      case 'link-apply': {
        let href = url.value.trim();
        if (!/^[a-z]+:/i.test(href) && /^[\w-]+(\.[\w-]+)+(\/\S*)?$/.test(href)) href = 'https://' + href;   // example.com
        if (!/^(https?:\/\/|mailto:)\S+$/.test(href)) { status.textContent = 'این نشانی درست نیست. مثلاً example.com'; return; }
        if (noteEditor.state.selection.empty && !noteEditor.isActive('link')) noteEditor.chain().focus().insertContent({ type: 'text', text: href, marks: [{ type: 'link', attrs: { href } }] }).run();
        else noteEditor.chain().focus().extendMarkRange('link').setLink({ href }).run();
        linkbar.hidden = true;
        break;
      }
      case 'link-remove': noteEditor.chain().focus().extendMarkRange('link').unsetLink().run(); linkbar.hidden = true; break;
      case 'link-cancel': linkbar.hidden = true; noteEditor.commands.focus(); break;
      case 'new': await flushNote(); Object.assign(st, { index: null, onDay: false, fresh: true }); refresh(); break;
      case 'open': {
        await flushNote();
        const n = (await invoke('notes'))[i];
        if (!n) return refresh();
        Object.assign(st, { index: i, color: n.color & 3, onDay: !!n.day, fresh: true });
        if (n.day) state.day = n.day;
        refresh();
        break;
      }
      case 'color':
        st.color = i;
        main.querySelector('.editor-card').className = `card editor-card c${i}`;
        for (const d of main.querySelectorAll('.dot')) { const on = Number(d.dataset.i) === i; d.classList.toggle('on', on); d.setAttribute('aria-checked', on); }
        if (st.index != null) touch();
        break;
      case 'share': case 'copy': case 'remove': {
        e.stopPropagation();
        const n = (await invoke('notes'))[i];
        if (!n) return refresh();
        if (b.dataset.n === 'share') {
          const text = notePlain(n.text).join('\n');
          try { if (navigator.share) await navigator.share({ text }); else throw 0; }
          catch (err) { if (err?.name === 'AbortError') return; try { await navigator.clipboard.writeText(text); toast('متن یادداشت کپی شد؛ هر جا خواستید بچسبانید.'); } catch (_) { toast('کپی انجام نشد.'); } }
          return;
        }
        if (b.dataset.n === 'copy') {
          await flushNote();
          await invoke('save_note', { index: null, text: n.text, color: n.color & 3, day: n.day || 0 });
          Object.assign(st, { index: 0, color: n.color & 3, onDay: !!n.day, fresh: true });
          toast('رونوشت ساخته شد.');
          return refresh();
        }
        if (!b.classList.contains('confirm')) { b.classList.add('confirm'); b.textContent = 'حذف؟'; setTimeout(() => { if (b.isConnected) { b.classList.remove('confirm'); b.innerHTML = icon('delete'); } }, 4000); return; }
        if (i === st.index) { clearTimeout(noteTimer); noteTimer = 0; Object.assign(st, { index: null, onDay: false, fresh: true }); }
        else if (st.index != null && i < st.index) st.index--;
        await invoke('delete_note', { index: i });
        return refresh();
      }
      case 'pin': await flushNote(); await invoke('pin_note', { index: st.index }); refresh(); break;
      case 'delete':
        if (!b.classList.contains('confirm')) { b.classList.add('confirm'); b.textContent = 'حذف؟'; setTimeout(() => { if (b.isConnected) { b.classList.remove('confirm'); b.innerHTML = icon('delete'); } }, 4000); return; }
        clearTimeout(noteTimer); noteTimer = 0;
        await invoke('delete_note', { index: st.index });
        Object.assign(st, { index: null, onDay: false, fresh: true });
        refresh();
        break;
    }
  };
};

// ---------- the caret follows the keyboard ----------
// Lines take their direction from their text; an empty line (where the caret waits) takes it from
// the keyboard: Persian or Arabic puts the caret on the right, a Latin keyboard on the left.
// Windows says which keyboard is in use; elsewhere the last letter typed decides.
let keyboardDir = localStorage.getItem('keyboard-dir') || 'rtl';
function followKeyboard(host) {
  const set = dir => { if (!dir || dir === keyboardDir && host.dataset.kbd === dir) return; keyboardDir = dir; host.dataset.kbd = dir; localStorage.setItem('keyboard-dir', dir); };
  const fromLetter = ch => /[\u0600-\u06FF\u0750-\u077F\uFB50-\uFDFF\uFE70-\uFEFF\u0590-\u05FF]/.test(ch) ? 'rtl' : /[A-Za-z\u00C0-\u024F\u0400-\u04FF]/.test(ch) ? 'ltr' : null;
  // Windows tells which keyboard is in use; the web view's layout map can't (it names an English
  // layout even while a Persian one is typing), so it is not asked.
  const ask = async () => {
    try { const rtl = await invoke('keyboard_rtl'); if (rtl != null) set(rtl ? 'rtl' : 'ltr'); } catch (_) {}
  };
  host.dataset.kbd = keyboardDir;
  host.addEventListener('keydown', e => { if (e.key.length === 1 && !e.ctrlKey && !e.metaKey) set(fromLetter(e.key)); });
  host.addEventListener('keyup', e => { if (['Shift', 'Alt', 'Control', 'Meta'].includes(e.key)) ask(); });   // Alt + Shift, Win + Space…
  host.addEventListener('focusin', ask);
  clearInterval(followKeyboard.timer);
  followKeyboard.timer = setInterval(() => { if (!host.isConnected) clearInterval(followKeyboard.timer); else if (host.contains(document.activeElement)) ask(); }, 1200);
}
