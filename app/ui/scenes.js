/* RoozPod: the moving scene behind each theme. A scene is plain HTML (shapes made of <i> and
   inline SVG) animated in scenes.css with transform and opacity only. It sits behind the page,
   pauses while its window is hidden, and stands still when motion is off or reduced. */

/** A small repeatable random source, so a scene looks the same every time it is drawn. */
function seeded(seed) {
  let a = seed >>> 0;
  return (lo = 0, hi = 1) => {
    a = (a + 0x6D2B79F5) >>> 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return lo + (((t ^ (t >>> 14)) >>> 0) / 4294967296) * (hi - lo);
  };
}

const SCENES = (() => {
  const many = (n, f) => Array.from({ length: n }, (_, i) => f(i)).join('');
  const pick = (R, list) => list[Math.floor(R(0, list.length))];
  // falling things: x across the width, a fall time, a start somewhere along the way
  const fall = (R, n, cls, extra = () => '') => many(n, () =>
    `<i class="${cls}" style="--x:${R(-5, 102).toFixed(1)}%;--t:${R(8, 15).toFixed(1)}s;--d:-${R(0, 15).toFixed(1)}s;--dx:${R(-40, 40).toFixed(0)}px;--r:${R(-300, 300).toFixed(0)}deg;${extra()}"></i>`);
  const stars = (R, n, top = 70) => many(n, () =>
    `<i class="sc-star" style="--x:${R(0, 100).toFixed(1)}%;--y:${R(0, top).toFixed(1)}%;--t:${R(2, 5.5).toFixed(1)}s;--d:-${R(0, 5).toFixed(1)}s;--s:${R(1, 2.4).toFixed(1)}px"></i>`);
  const cypress = (x, h, t, c) => `<svg class="sc-cypress" style="--x:${x}%;--h:${h}px;--t:${t}s" viewBox="0 0 30 120" preserveAspectRatio="none" aria-hidden="true"><path d="M15 0C22 25 28 55 26 85C25 100 20 112 17 114V120H13V114C10 112 5 100 4 85C2 55 8 25 15 0Z" fill="${c}"/></svg>`;
  const wave = (bottom, color, opacity, t) => `<svg class="sc-wave" style="--b:${bottom}px;--t:${t}s" viewBox="0 0 800 40" preserveAspectRatio="none" aria-hidden="true"><path d="M0 20Q50 6 100 20T200 20T300 20T400 20T500 20T600 20T700 20T800 20V40H0Z" fill="${color}" opacity="${opacity}"/></svg>`;
  const hills = (colors) => `<svg class="sc-hills" viewBox="0 0 400 120" preserveAspectRatio="none" aria-hidden="true">
    <path d="M0 70C60 40 120 50 180 66S300 40 400 58V120H0Z" fill="${colors[0]}"/>
    <path d="M0 92C80 70 150 84 230 90S340 72 400 84V120H0Z" fill="${colors[1]}"/></svg>`;
  let gid = 0;
  const girih = (stroke, accent) => { const id = `sc-g${++gid}`; return `<svg class="sc-girih" aria-hidden="true"><defs><pattern id="${id}" width="56" height="56" patternUnits="userSpaceOnUse">
    <path d="M28 3L35 21L53 28L35 35L28 53L21 35L3 28L21 21Z" fill="none" stroke="${stroke}" stroke-width="1.1"/>
    <rect x="18" y="18" width="20" height="20" transform="rotate(45 28 28)" fill="none" stroke="${accent}" stroke-width=".8"/></pattern></defs>
    <rect width="100%" height="100%" fill="url(#${id})"/></svg>`; };
  const rosette = (c) => `<svg class="sc-rosette" viewBox="-50 -50 100 100" aria-hidden="true">${many(16, i => `<ellipse rx="8" ry="44" transform="rotate(${i * 11.25})" fill="none" stroke="${c}" stroke-width=".7"/>`)}<circle r="12" fill="none" stroke="${c}"/></svg>`;
  const palm = (x, h, flip) => `<svg class="sc-palm" style="--x:${x}%;--h:${h}px;${flip ? 'transform:scaleX(-1)' : ''}" viewBox="0 0 60 120" aria-hidden="true"><path d="M31 120C30 90 30 60 34 34" stroke="#12051f" stroke-width="4" fill="none"/>
    <g fill="#12051f"><path d="M34 34C20 24 8 26 0 36C12 30 22 30 34 36Z"/><path d="M34 34C46 22 56 22 60 30C50 28 42 30 34 36Z"/><path d="M34 34C30 18 22 10 12 8C22 16 28 24 32 36Z"/><path d="M34 34C40 20 50 14 58 14C48 20 42 26 36 36Z"/><path d="M34 34C24 36 16 44 12 54C20 46 26 42 34 38Z"/></g></svg>`;
  const city = (R, base, lit) => `<div class="sc-city">${many(14, i => {
    const w = R(16, 30), h = R(30, 92);
    return `<span style="--w:${w.toFixed(0)}px;--hh:${h.toFixed(0)}%;background:${base}">${many(Math.floor(h / 14), () => R() > .55 ? `<b style="--x:${R(15, 70).toFixed(0)}%;--y:${R(8, 90).toFixed(0)}%;--t:${R(3, 9).toFixed(1)}s;--d:-${R(0, 9).toFixed(1)}s;background:${lit}"></b>` : '').toString()}</span>`;
  })}</div>`;

  return {
    // «فصل»: what falls follows the season
    season(R, dark, season) {
      if (season === 0) return `<i class="sc-sky sc-season0"></i>` + fall(R, 16, 'sc-petal');
      if (season === 1) return `<i class="sc-sky sc-season1"></i>` + many(18, () => `<i class="sc-mote" style="--x:${R(0, 100).toFixed(0)}%;--y:${R(0, 100).toFixed(0)}%;--t:${R(5, 11).toFixed(1)}s;--d:-${R(0, 10).toFixed(1)}s;--bx:${R(-30, 30).toFixed(0)}px;--by:${R(-40, -10).toFixed(0)}px"></i>`);
      if (season === 2) return `<i class="sc-sky sc-season2"></i>` + fall(R, 16, 'sc-leaf', () => `--c:${pick(R, ['#C8642E', '#E0A23B', '#A8452A', '#D98A3A'])}`);
      return `<i class="sc-sky sc-season3"></i>` + fall(R, 34, 'sc-flake', () => `--s:${R(2, 5).toFixed(1)}px`);
    },
    simple: () => `<i class="sc-orb" style="--x:-8%;--y:-10%;--c:var(--sc-a);--t:18s"></i><i class="sc-orb" style="--x:62%;--y:58%;--c:var(--sc-b);--t:22s;--d:-7s"></i>`,
    blossom: (R) => `<i class="sc-sky"></i><svg class="sc-branch" viewBox="0 0 200 120" aria-hidden="true"><path d="M200 8C160 14 130 30 104 54C86 70 70 76 48 78" stroke="#6B4A45" stroke-width="3.2" fill="none" stroke-linecap="round"/><path d="M132 34C126 18 118 12 106 10M100 58C104 74 100 86 92 94" stroke="#6B4A45" stroke-width="2" fill="none" stroke-linecap="round"/>
      ${many(11, () => `<circle cx="${R(50, 196).toFixed(0)}" cy="${R(6, 90).toFixed(0)}" r="${R(3, 6).toFixed(1)}" fill="#F7B6C8"/>`)}</svg>` + fall(R, 18, 'sc-petal'),
    garden(R, dark) {
      const c = dark ? '#2F4A33' : '#5E8F5C';
      return `<i class="sc-sky"></i>` + cypress(6, 150, 5.5, c) + cypress(16, 190, 6.8, c) + cypress(84, 170, 6, c) + cypress(93, 130, 7.4, c)
        + (dark ? many(14, () => `<i class="sc-firefly" style="--x:${R(5, 95).toFixed(0)}%;--y:${R(35, 95).toFixed(0)}%;--t:${R(3, 6).toFixed(1)}s;--d:-${R(0, 6).toFixed(1)}s;--bx:${R(-24, 24).toFixed(0)}px;--by:${R(-24, 24).toFixed(0)}px"></i>`)
          : `<i class="sc-bfly" style="--x:22%;--y:24%"><b></b><b></b></i><i class="sc-bfly" style="--x:70%;--y:46%;--d:-2s;--c:#7FB0E0"><b></b><b></b></i>`);
    },
    meadow(R, dark) {
      return `<i class="sc-sky"></i>` + many(4, i => `<i class="sc-cloud big" style="--y:${(6 + i * 9).toFixed(0)}%;--w:${R(90, 150).toFixed(0)}px;--t:${R(60, 90).toFixed(0)}s;--d:-${R(0, 80).toFixed(0)}s"></i>`)
        + hills(dark ? ['#20402E', '#183424'] : ['#9CCB7E', '#7DB565'])
        + many(26, () => `<i class="sc-blade" style="--x:${R(0, 100).toFixed(1)}%;--h:${R(10, 24).toFixed(0)}px;--t:${R(2.4, 4).toFixed(1)}s;--d:-${R(0, 4).toFixed(1)}s"></i>`)
        + many(3, () => `<i class="sc-wind" style="--y:${R(25, 60).toFixed(0)}%;--t:${R(7, 11).toFixed(1)}s;--d:-${R(0, 10).toFixed(1)}s"></i>`);
    },
    nowruz(R, dark) {
      return `<i class="sc-sky"></i>` + fall(R, 10, 'sc-petal')
        + `<div class="sc-sabzeh">${many(40, () => `<i class="sc-blade" style="--x:${R(0, 100).toFixed(1)}%;--h:${R(14, 30).toFixed(0)}px;--t:${R(2.4, 4).toFixed(1)}s;--d:-${R(0, 4).toFixed(1)}s"></i>`)}</div>`
        + `<i class="sc-bowl"><i class="sc-goldfish"></i></i>`
        + many(3, i => `<i class="sc-egg" style="--x:${12 + i * 7}%;--c:${['#E0A23B', '#C2456E', '#3F7FB8'][i]};--d:-${i}s"></i>`);
    },
    sea: () => `<i class="sc-sky"></i><i class="sc-gull" style="--y:16%"></i><i class="sc-gull" style="--y:24%;--d:-6s"></i>`
      + wave(0, 'var(--sc-w1)', .55, 13) + wave(14, 'var(--sc-w2)', .45, 17) + wave(30, 'var(--sc-w3)', .4, 21) + `<i class="sc-fish"></i>`,
    rain: (R) => `<i class="sc-sky"></i>` + many(44, () => `<i class="sc-drop" style="--x:${R(-10, 115).toFixed(1)}%;--t:${R(.7, 1.3).toFixed(2)}s;--d:-${R(0, 1.3).toFixed(2)}s"></i>`)
      + many(6, i => `<i class="sc-ripple" style="--x:${R(5, 90).toFixed(0)}%;--b:${R(4, 40).toFixed(0)}px;--d:-${(i * .4).toFixed(1)}s"></i>`),
    snow: (R) => `<i class="sc-sky"></i>` + fall(R, 46, 'sc-flake', () => `--s:${R(2, 6).toFixed(1)}px`) + `<i class="sc-drift"></i>`,
    dusk: (R) => `<i class="sc-sky"></i><i class="sc-sun"></i>` + many(5, () => `<i class="sc-cloud" style="--y:${R(18, 55).toFixed(0)}%;--w:${R(50, 100).toFixed(0)}px;--t:${R(30, 46).toFixed(0)}s;--d:-${R(0, 40).toFixed(0)}s"></i>`)
      + many(3, i => `<i class="sc-bird" style="--y:${R(20, 38).toFixed(0)}%;--d:-${i * 6}s"></i>`),
    night: (R) => `<i class="sc-sky"></i>` + stars(R, 60) + `<i class="sc-moon"></i><i class="sc-shoot"></i>`,
    vangogh: (R) => `<i class="sc-sky"></i>` + many(6, i => `<svg class="sc-swirl" style="--x:${[8, 38, 66, 20, 52, 82][i]}%;--y:${[6, 14, 4, 34, 30, 22][i]}%;--s:${R(80, 150).toFixed(0)}px;--t:${R(40, 70).toFixed(0)}s;--dir:${i % 2 ? -1 : 1}" viewBox="-50 -50 100 100" aria-hidden="true">
      <path d="M0 0C6 -4 10 4 4 10C-6 16 -16 4 -12 -8C-6 -22 16 -22 22 -6C30 14 12 32 -8 30C-30 28 -40 6 -32 -16C-22 -40 14 -46 34 -30" fill="none" stroke="#9EB8E8" stroke-width="3" stroke-linecap="round" opacity=".55"/>
      <path d="M-4 4C-10 -2 -2 -12 8 -8C20 -2 16 16 2 18" fill="none" stroke="#F2E6A8" stroke-width="2.2" stroke-linecap="round" opacity=".6"/></svg>`)
      + many(9, () => `<i class="sc-halo" style="--x:${R(4, 92).toFixed(0)}%;--y:${R(4, 50).toFixed(0)}%;--s:${R(10, 22).toFixed(0)}px;--t:${R(3, 6).toFixed(1)}s;--d:-${R(0, 5).toFixed(1)}s"></i>`)
      + `<i class="sc-vmoon"></i>` + cypress(8, 230, 9, '#0B1426') + `<svg class="sc-village" viewBox="0 0 400 60" preserveAspectRatio="none" aria-hidden="true"><path d="M0 40L40 34L80 40L120 30L150 36L150 26L156 18L162 26L162 36L200 32L250 40L300 30L340 38L400 32V60H0Z" fill="#0E1A33"/>${many(8, () => `<rect x="${R(20, 380).toFixed(0)}" y="${R(40, 52).toFixed(0)}" width="3" height="3" fill="#F2C14E" class="sc-window"/>`)}</svg>`,
    tile(R, dark) {
      const [s, a] = dark ? ['#4FC7C0', '#2E5C8F'] : ['#2C7A86', '#1F4E8C'];
      return girih(s, a) + rosette(a) + `<i class="sc-shine"></i>`;
    },
    yalda: (R) => `<i class="sc-sky"></i>` + fall(R, 18, 'sc-seed') + `<i class="sc-candle"></i><i class="sc-pomegranate"></i>`,
    halloween: (R) => `<i class="sc-sky"></i><i class="sc-fullmoon"></i>` + stars(R, 20, 40)
      + many(4, i => `<i class="sc-bat" style="--y:${R(10, 40).toFixed(0)}%;--t:${R(12, 18).toFixed(0)}s;--d:-${(i * 4.5).toFixed(1)}s"><b></b><b></b></i>`)
      + `<i class="sc-ghost"></i>` + many(3, i => `<i class="sc-pumpkin" style="--x:${[6, 18, 86][i]}%;--s:${[34, 26, 30][i]}px;--d:-${i * .7}s"></i>`),
    christmas: (R) => `<i class="sc-sky"></i>` + fall(R, 30, 'sc-flake', () => `--s:${R(2, 5).toFixed(1)}px`)
      + `<div class="sc-lights">${many(14, i => `<i style="--c:${['#E0393E', '#F2C14E', '#3FAE6A', '#4F8FE0'][i % 4]};--d:-${(i * .37).toFixed(2)}s"></i>`)}</div>`
      + `<i class="sc-tree" style="--x:4%;--s:1"></i><i class="sc-tree" style="--x:86%;--s:.8"></i><i class="sc-xstar"></i>`,
    tokyo: (R) => `<i class="sc-sky"></i>` + city(R, '#121628', '#FFD58A') + `<i class="sc-tower"></i><i class="sc-neon"></i>`
      + many(26, () => `<i class="sc-drop" style="--x:${R(-10, 115).toFixed(1)}%;--t:${R(.8, 1.4).toFixed(2)}s;--d:-${R(0, 1.4).toFixed(2)}s"></i>`),
    neon: () => `<i class="sc-sky"></i><i class="sc-retrosun"></i><div class="sc-grid"><i></i></div>` + palm(4, 150) + palm(84, 120, true) + palm(92, 90),
    cyber: (R) => `<i class="sc-sky"></i><div class="sc-grid cyan"><i></i></div>`
      + many(12, () => `<i class="sc-code" style="--x:${R(0, 100).toFixed(0)}%;--t:${R(6, 12).toFixed(1)}s;--d:-${R(0, 12).toFixed(1)}s">${many(10, () => pick(R, ['۰', '۱', '۷', 'ア', 'ン', 'λ', '#', '¥', 'ϟ']))}</i>`)
      + many(3, i => `<i class="sc-glitch" style="--y:${R(10, 80).toFixed(0)}%;--d:-${i * 2.3}s"></i>`),
    space: (R) => `<i class="sc-sky"></i>` + stars(R, 70, 100)
      + `<div class="sc-warp">${many(18, i => `<i style="--a:${(i * 20 + R(-6, 6)).toFixed(0)}deg;--d:-${R(0, 8).toFixed(1)}s"></i>`)}</div>`
      + `<i class="sc-planet"></i><i class="sc-nebula"></i>`,
    yorha: () => `<i class="sc-sky"></i><i class="sc-scan"></i><i class="sc-ring"></i><i class="sc-bracket a"></i><i class="sc-bracket b"></i><i class="sc-ticks"></i>`,
    none: () => '',
  };
})();

/** Draws the scene of a theme into a box: the window (none given) or a preview tile. */
function sceneHTML(key, dark, season, seed = 7) {
  const f = SCENES[key];
  if (!f) return '';
  return `<div class="scene sc-${key}${dark ? ' dark' : ''}" aria-hidden="true">${f(seeded(seed), dark, season)}</div>`;
}

/** Puts the theme's scene behind the page, once per theme, light or dark and season. */
function mountScene(key, dark, season) {
  const id = `${key}/${dark}/${season}`;
  let el = document.getElementById('scene');
  if (el && el.dataset.id === id) return;
  if (!key || key === 'none') { el?.remove(); document.documentElement.classList.remove('has-scene'); return; }
  const tmp = document.createElement('div');
  tmp.innerHTML = sceneHTML(key, dark, season);
  const fresh = tmp.firstElementChild;
  fresh.id = 'scene';
  fresh.dataset.id = id;
  if (el) el.replaceWith(fresh); else document.body.prepend(fresh);
  document.documentElement.classList.add('has-scene');
}
