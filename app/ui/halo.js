// RoozPod: the light under the pointer, as RoozPod 1 drew it. The card or day tile under the
// pointer gets a soft glow where the pointer is and a brighter rim nearby. One listener, at most
// one update a frame, and only the lit element repaints.
'use strict';
(() => {
  const PICK = '.card, .full .day:not(.blank), .side-row, .wx-row, .note-card';
  let lit = null, frame = 0, last = null;
  const off = () => { if (lit) lit.classList.remove('lit'); lit = null; };
  addEventListener('pointermove', e => {
    last = e;
    if (frame) return;
    if (document.documentElement.dataset.lite) { off(); return; }   // no light in the light mode
    frame = requestAnimationFrame(() => {
      frame = 0;
      const el = last.target.closest?.(PICK);
      if (el !== lit) { off(); if (el) { lit = el; el.classList.add('lit'); } }
      if (!lit) return;
      const r = lit.getBoundingClientRect();
      lit.style.setProperty('--mx', (last.clientX - r.left) + 'px');
      lit.style.setProperty('--my', (last.clientY - r.top) + 'px');
    });
  }, { passive: true });
  document.addEventListener('pointerleave', off);
  addEventListener('blur', off);
})();
