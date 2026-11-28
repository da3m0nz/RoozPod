"""Prepare platform-independent Persian glyph runs and coverage masks (2x artwork)."""
import json
import re
import struct
from pathlib import Path
import freetype
import uharfbuzz as hb

ROOT = Path(__file__).resolve().parents[1]
SIZES = [(12,0),(12,1),(13,0),(13,1),(15,0),(15,1),(17,0),(17,1),(20,0),(20,1),(22,1),(44,1)]
EVENT_SIZE, EVENT_WIDTH = 15, 286  # keep in sync with src/design.h
src = ''.join((ROOT/'src'/name).read_text(encoding='utf-8') for name in ('design.h','core.cpp','planner.h','planner_actions.h','feed_state.h'))
labels = set(re.findall(r'"([^"\n]*[\u0600-\u06ff][^"\n]*)"',src))
labels |= set('January February March April May June July August September October November December'.split())
labels |= {'تبدیل تاریخ','تنظیمات','خروج از روزپاد','بهار','تابستان','پاییز','زمستان','● تعطیل رسمی','تعطیل رسمی','تعطیلی قمری پیش‌بینی‌شده','(محاسباتی)','تاریخ معتبر وارد کنید، مانند ۱۴۰۵/۰۹/۰۷','بازهٔ تبدیل از ۱۳۰۴ تا ۱۴۹۸ شمسی است.'}
# Atomic words preserve contextual joins. Date numbers are composed left-to-right.
words = {w for s in labels for w in s.split()} | set('۰۱۲۳۴۵۶۷۸۹/()-') | {' '}
events = json.loads((ROOT/'assets/events.json').read_text(encoding='utf-8'))['data']
titles = [e['title'] for e in events if e['type'] in ('Iran','AncientIran','International')]
# Mixed-direction event lines are rasterized with RAQM by Pillow as a fallback below.
entries=[]; glyphs=[]; glyphdata=bytearray(); positions=[]
keys=bytearray()
def add_key(key):
    start=len(keys);keys.extend(key.encode()+b'\0');return start
def hash_key(size,bold,text):
    h=2166136261
    for b in bytes([size,bold])+text.encode():h=((h^b)*16777619)&0xffffffff
    return h
from PIL import ImageFont, ImageDraw, Image
for size,bold in SIZES:
    path=ROOT/'assets'/('Vazirmatn-Bold.ttf' if bold else 'Vazirmatn-Regular.ttf')
    face=freetype.Face(str(path)); face.set_pixel_sizes(0,size*2)
    font=hb.Font(hb.Face(path.read_bytes()));font.scale=(size*128,size*128)
    glyph_map={}
    def mask(width,height,left,top,data):
        idx=len(glyphs);glyphs.append((width,height,left,top,len(glyphdata)))
        glyphdata.extend(data);return idx
    def glyph(code):
        if code not in glyph_map:
            face.load_glyph(code,freetype.FT_LOAD_RENDER|freetype.FT_LOAD_NO_HINTING)
            g=face.glyph;bm=g.bitmap;glyph_map[code]=mask(bm.width,bm.rows,g.bitmap_left,-g.bitmap_top,bytes(bm.buffer))
        return glyph_map[code]
    def shape(text):
        buf=hb.Buffer();buf.add_str(text);buf.guess_segment_properties()
        if re.fullmatch(r"[۰-۹0-9/()٫:-]+",text):buf.direction="ltr"
        hb.shape(font,buf)
        run=[];x=0
        for info,pos in zip(buf.glyph_infos,buf.glyph_positions):
            run.append((glyph(info.codepoint),round((x+pos.x_offset)/64),round(-pos.y_offset/64)));x+=pos.x_advance
        return run,round(x/64)
    def record(t,runs,width,height):
        off=len(positions);positions.extend(runs)
        entries.append((hash_key(size,bold,t),add_key(t),off,len(runs),width,height))
    vocabulary=words | labels
    for t in sorted(vocabulary):
        if (' ' in t and re.search(r'[۰-۹0-9]',t)) or not t or '%' in t or '\\' in t or t in titles:continue
        # HarfBuzz shapes one direction per run; mixed Latin phrases go to the native renderer.
        if ' ' in t and re.search(r'[A-Za-z]',t):continue
        run,width=shape(t);record(t,run,width,round(size*2*1.6))
    if (size,bold)!=(EVENT_SIZE,0):continue
    pil=ImageFont.truetype(str(path),size*2)
    for t in sorted(set(titles)):
        lines=[];line=''
        for word in t.split():
            candidate=f'{line} {word}' if line else word
            if line and pil.getlength(candidate)>2*EVENT_WIDTH:lines.append(line);line=word
            else:line=candidate
        if line:lines.append(line)
        # Pre-shape complete lines with BiDi-aware RAQM, preserving punctuation and embedded numbers.
        lineheight=round(size*2*1.55);w=max(1,max(round(pil.getlength(v))+2 for v in lines));h=len(lines)*lineheight
        img=Image.new('L',(w,h));draw=ImageDraw.Draw(img)
        for i,v in enumerate(lines):draw.text((w-1,round(size*2*1.12)+i*lineheight),v,font=pil,anchor='rs',fill=255,direction='rtl')
        # Tile deduplication keeps the offline event corpus compact.
        runs=[]
        for y in range(0,h,12):
            for x in range(0,w,12):
                tile=img.crop((x,y,x+12,y+12)).tobytes()
                if not any(tile):continue
                if tile not in glyph_map:glyph_map[tile]=mask(12,12,0,0,tile)
                runs.append((glyph_map[tile],x,y-round(size*2*1.12)))
        record(t,runs,w,h)
entries.sort()
out=ROOT/'build/type.bin';out.parent.mkdir(exist_ok=True)
with out.open('wb') as f:
    f.write(struct.pack('<4s5I',b'RP03',len(entries),len(glyphs),len(positions),len(keys),len(glyphdata)))
    for t in entries:f.write(struct.pack('<IIIHHHxx',*t))
    for t in glyphs:f.write(struct.pack('<HHhhI',*t))
    for t in positions:f.write(struct.pack('<Ihh',*t))
    f.write(keys);f.write(glyphdata)
