/* RoozPod: scroll bars in the style of macOS. A thin pill appears over whatever is scrolling,
   fades out a moment after it stops, grows under the pointer and can be dragged. */
(() => {
  const bar = document.createElement('div');
  bar.id = 'sbar';
  bar.setAttribute('aria-hidden', 'true');
  let el = null, timer = 0, drag = null;

  const root = () => document.scrollingElement || document.documentElement;
  const box = (t) => t === root() || t === document.body
    ? { top: 0, left: 0, width: innerWidth, height: innerHeight }
    : t.getBoundingClientRect();

  function place() {
    if (!el) return;
    const max = el.scrollHeight - el.clientHeight;
    if (max <= 1) { bar.classList.remove('on'); return; }
    const r = box(el), inset = 3;
    const track = el.clientHeight - inset * 2;
    const h = Math.max(32, track * el.clientHeight / el.scrollHeight);
    const top = r.top + inset + (track - h) * (el.scrollTop / max);
    // the bar sits on the side the text starts from: the left for Persian, as macOS does
    const rtl = getComputedStyle(el).direction === 'rtl';
    const w = bar.offsetWidth || 7;
    bar.style.height = h + 'px';
    bar.style.top = top + 'px';
    bar.style.left = (rtl ? r.left + inset : r.left + r.width - inset - w) + 'px';
  }

  function show(t) {
    if (!bar.isConnected) document.body.appendChild(bar);
    el = t;
    place();
    if (el.scrollHeight - el.clientHeight > 1) bar.classList.add('on');
    clearTimeout(timer);
    timer = setTimeout(() => { if (!drag && !bar.matches(':hover')) bar.classList.remove('on'); }, 900);
  }

  document.addEventListener('scroll', (e) => {
    const t = e.target === document ? root() : e.target;
    if (t && t.nodeType === 1) show(t);
  }, true);

  bar.addEventListener('pointerleave', () => { if (!drag && el) show(el); });
  bar.addEventListener('pointerdown', (e) => {
    if (!el) return;
    e.preventDefault();
    drag = { y: e.clientY, top: el.scrollTop };
    bar.classList.add('drag');
    bar.setPointerCapture(e.pointerId);
  });
  bar.addEventListener('pointermove', (e) => {
    if (!drag || !el) return;
    const track = el.clientHeight - 6, h = bar.offsetHeight;
    const per = (el.scrollHeight - el.clientHeight) / Math.max(1, track - h);
    el.scrollTop = drag.top + (e.clientY - drag.y) * per;
  });
  const end = () => { if (!drag) return; drag = null; bar.classList.remove('drag'); if (el) show(el); };
  bar.addEventListener('pointerup', end);
  bar.addEventListener('pointercancel', end);
  addEventListener('resize', place);
})();
