"""Render interface previews: python tools/preview.py [out.png]

Builds tools/preview.c with the system C compiler, renders every page in light
and dark mode, and composes them into one image. Requires Pillow with RAQM."""
import os, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'
FONTS = {'0': str(ROOT/'assets/Vazirmatn-Regular.ttf'), '1': str(ROOT/'assets/Vazirmatn-Bold.ttf'), '2': str(ROOT/'assets/Doran-Bold.ttf')}

def compile_tool():
    exe = BUILD/'preview'
    subprocess.run(['cc', '-O2', '-w', '-o', str(exe), str(ROOT/'tools/preview.c'), str(ROOT/'src/core.cpp'),
                    str(ROOT/'src/feed.c'), str(BUILD/'ical/duktape.c'), '-I', str(BUILD/'ical'), '-lm', '-lstdc++'], check=True)
    return exe

def render(exe, page, dark, season, query=''):
    with tempfile.TemporaryDirectory() as tmp:
        prefix = os.path.join(tmp, 'p')
        args = [str(exe), str(BUILD/'type.bin'), prefix, page, str(int(dark)), str(season)] + ([query] if query else [])
        subprocess.run(args, check=True)
        img = Image.open(prefix+'.ppm').convert('RGB')
        pen = ImageDraw.Draw(img)
        for row in Path(prefix+'.txt').read_text(encoding='utf-8').splitlines():
            x, y, w, h, size, bold, color, align, wrap, text = row.split('\t', 9)
            x, y, w, h, size = (int(v)*2 for v in (x, y, w, h, size))
            target, at = pen, (0, 0)
            if text.startswith('\x02'):   # clipped text: draw it on the clip box alone
                clip, text = text[1:].split('\x02', 1)
                cx, cy, cw, ch = (int(v)*2 for v in clip.split(','))
                region = img.crop((cx, cy, cx+cw, cy+ch)); target, at = ImageDraw.Draw(region), (cx, cy)
            font = ImageFont.truetype(FONTS[bold], size)
            fill = '#'+color[2:]
            latin = not any('\u0600' <= ch <= '\u06ff' for ch in text) and any(ch.isascii() and ch.isalpha() for ch in text)
            way = 'ltr' if latin else 'rtl'   # English reads left to right, as in the app
            if text[:1] in ('\x03', '\x04'): way, text = ('ltr' if text[0] == '\x03' else 'rtl'), text[1:]   # a direction set by the app
            lines = [text]
            if wrap == '1':
                lines, line = [], ''
                for word in text.split():
                    cand = f'{line} {word}' if line else word
                    if line and pen.textlength(cand, font=font, direction=way) > w: lines.append(line); line = word
                    else: line = cand
                lines.append(line)
            lh = round(size*1.6)
            top = y if wrap == '1' else y + (h - lh*len(lines))//2
            for i, t in enumerate(lines):
                tw = pen.textlength(t, font=font, direction=way)
                while tw > w and len(t) > 1 and wrap != '1':
                    t = t[:-2]+'…'; tw = pen.textlength(t, font=font, direction=way)
                tx = x + (w-tw if align == '0' else (w-tw)/2 if align == '1' else 0)
                target.text((tx-at[0], top+i*lh+lh*0.78-at[1]), t, font=font, fill=fill, anchor='ls', direction=way)
            if at != (0, 0): img.paste(region, at)
        return img

def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else BUILD/'preview.png'
    exe = compile_tool()
    pages = sys.argv[2].split(',') if len(sys.argv) > 2 else ['month', 'search:یلدا', 'notes', 'convert', 'general', 'events', 'hover']
    season = int(os.environ.get('SEASON', '2'))
    rows = []
    for dark in (False, True):
        rows.append([render(exe, *(p.split(':')+[''])[:1], dark, season, *(p.split(':')[1:2])) for p in pages])
    gap = 40
    width = sum(i.width for i in rows[0]) + gap*(len(pages)+1)
    height = sum(max(i.height for i in r) for r in rows) + gap*3
    sheet = Image.new('RGB', (width, height), '#d8d8dc')
    y = gap
    for r in rows:
        x = gap
        for i in r: sheet.paste(i, (x, y)); x += i.width + gap
        y += max(i.height for i in r) + gap
    sheet.save(out); print(out)

if __name__ == '__main__':
    main()
