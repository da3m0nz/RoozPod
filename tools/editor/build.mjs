// node build.mjs → ../../app/ui/vendor/editor.js (window.RoozEditor) and the licenses of what it bundles.
import { build } from 'esbuild';
import fs from 'node:fs';
import path from 'node:path';

const result = await build({
  entryPoints: ['entry.js'], bundle: true, minify: true, format: 'iife', globalName: 'RoozEditor',
  target: ['safari15', 'chrome100'], outfile: '../../app/ui/vendor/editor.js', legalComments: 'eof', metafile: true,
  banner: { js: '/* RoozPod notes editor: Tiptap and ProseMirror (MIT). Built by tools/editor; see vendor/LICENSES-editor.txt. */' },
});

// every package with a file in the bundle, and its license text
const packages = new Set(Object.keys(result.metafile.inputs).map(f => f.match(/node_modules\/((?:@[^/]+\/)?[^/]+)/)?.[1]).filter(Boolean));
const texts = new Map();
for (const name of [...packages].sort()) {
  const dir = path.join('node_modules', name);
  const pkg = JSON.parse(fs.readFileSync(path.join(dir, 'package.json')));
  if (pkg.license !== 'MIT') throw new Error(`${name} is ${pkg.license}: check it is GPL-compatible first`);
  const file = fs.readdirSync(dir).find(f => /^licen[cs]e/i.test(f));
  const text = file ? fs.readFileSync(path.join(dir, file), 'utf8').trim() : `MIT License (see https://www.npmjs.com/package/${name})`;
  if (!texts.has(text)) texts.set(text, []);
  texts.get(text).push(`${name} ${pkg.version}`);
}
const out = ['The notes editor (app/ui/vendor/editor.js) bundles these packages, all under the MIT license.',
  'Rebuild it with: cd tools/editor && npm ci && npm run build', ''];
for (const [text, names] of texts) out.push('='.repeat(70), names.join(', '), '', text, '');
fs.writeFileSync('../../app/ui/vendor/LICENSES-editor.txt', out.join('\n'));
console.log(`bundled ${packages.size} packages`);
