"""Prepare platform-independent Persian glyph runs and coverage masks (2x artwork)."""
import json
import re
import struct
from pathlib import Path
import freetype
import uharfbuzz as hb

ROOT = Path(__file__).resolve().parents[1]
# weight 0 regular, 1 bold (Vazirmatn), 2 headings (Doran Bold)
SIZES = [(12,0),(12,1),(13,0),(13,1),(15,0),(15,1),(17,0),(17,1),(20,1),(38,1),(38,2),(18,2),(20,2),(24,2)]
FONTS = {0:'Vazirmatn-Regular.ttf',1:'Vazirmatn-Bold.ttf',2:'Doran-Bold.ttf'}
EVENT_SIZE, EVENT_WIDTH = 15, 286  # keep in sync with src/design.h
src = ''.join((ROOT/'src'/name).read_text(encoding='utf-8') for name in ('design.h','core.cpp','planner.h','planner_actions.h','feed_state.h','version.h'))+(ROOT/'tools/preview.c').read_text(encoding='utf-8')
labels = set(re.findall(r'"([^"\n]*[\u0600-\u06ff][^"\n]*)"',src))
labels |= set('January February March April May June July August September October November December'.split())
labels |= {'تبدیل تاریخ','تنظیمات','خروج از روزپاد','بهار','تابستان','پاییز','زمستان','● تعطیل رسمی','تعطیل رسمی','تعطیلی قمری پیش‌بینی‌شده','(محاسباتی)','تاریخ معتبر وارد کنید، مانند ۱۴۰۵/۰۹/۰۷','بازهٔ تبدیل از ۱۳۰۴ تا ۱۴۹۸ شمسی است.'}
# Atomic words preserve contextual joins. Date numbers are composed left-to-right.
words = {w for s in labels for w in s.split()} | set('۰۱۲۳۴۵۶۷۸۹/()-') | {' '}
events = json.loads((ROOT/'assets/events.json').read_text(encoding='utf-8'))['data']
titles = [e['title'] for e in events if e['type'] in ('Iran','AncientIran','International')]
titles += [t for m,d,t,url in json.loads((ROOT/'assets/cultural-events.json').read_text(encoding='utf-8'))]
titles += [e['title'] for e in json.loads((ROOT/'assets/us-events.json').read_text(encoding='utf-8'))['data']]
# Mixed-direction event lines are rasterized with RAQM by Pillow as a fallback below.
entries=[]; glyphs=[]; glyphdata=bytearray(); positions=[]
keys=bytearray()
def add_key(key):
    start=len(keys);keys.extend(key.encode()+b'\0');return start
def hash_key(size,bold,text):
    h=2166136261
    for b in bytes([size,bold])+text.encode():h=((h^b)*16777619)&0xffffffff
    return h
for size,bold in SIZES:
    path=ROOT/'assets'/FONTS[bold]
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
        if re.fullmatch(r"[۰-۹0-9/()٫:.-]+",text):buf.direction="ltr"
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
        # The percent sign needs the bidirectional algorithm: leave it to the native renderer.
        if '٪' in t:continue
        run,width=shape(t);record(t,run,width,round(size*2*1.6))
    if (size,bold)!=(EVENT_SIZE,0):continue
    # Event titles are pre-wrapped at EVENT_WIDTH. Persian words run right to
    # left; neighbouring Latin words and numbers form left-to-right groups.
    def shaped(text,rtl):
        buf=hb.Buffer();buf.add_str(text);buf.guess_segment_properties();buf.direction='rtl' if rtl else 'ltr'
        hb.shape(font,buf);run=[];x=0
        for info,pos in zip(buf.glyph_infos,buf.glyph_positions):
            run.append((glyph(info.codepoint),round((x+pos.x_offset)/64),round(-pos.y_offset/64)));x+=pos.x_advance
        return run,round(x/64)
    def groups(words):
        # (text, left-to-right, joined to the previous piece without a space). Brackets
        # around a number or Latin word stay with the right-to-left line, so they mirror:
        # «(۱۳۰۰ ه‍.ش)» keeps its parentheses on the outside.
        out=[]
        for word in words:
            m=re.fullmatch(r'([(\[«]*)(.*?)([)\]»]*)',word);lead,core,trail=m.groups()
            ltr=not re.search(r'[\u0620-\u064a\u0671-\u06d3]',core) and re.search(r'[A-Za-z0-9۰-۹]',core)
            if not ltr:core,lead,trail=word,'',''
            joined=False
            if lead:out.append((lead,False,False));joined=True
            if ltr and not joined and out and out[-1][1]:out[-1]=(out[-1][0]+' '+core,True,out[-1][2])
            else:out.append((core,bool(ltr),joined))
            if trail:out.append((trail,False,True))
        return out
    space=shaped(' ',True)[1]
    def line_width(words):
        parts=groups(words);return sum(shaped(t,not l)[1] for t,l,j in parts)+space*sum(1 for t,l,j in parts[1:] if not j)
    lineheight=round(size*2*1.55)
    for t in sorted(set(titles)):
        lines=[];line=[]
        for word in t.split():
            if line and line_width(line+[word])>2*EVENT_WIDTH:lines.append(line);line=[word]
            else:line.append(word)
        if line:lines.append(line)
        widths=[line_width(v) for v in lines];w=max(1,max(widths)+2);runs=[]
        for i,v in enumerate(lines):
            x=w-1
            for k,(text,ltr,joined) in enumerate(groups(v)):
                if k and not joined:x-=space
                run,width=shaped(text,not ltr);x-=width
                runs.extend((g,x+gx,gy+i*lineheight) for g,gx,gy in run)
        record(t,runs,w,len(lines)*lineheight)
entries.sort()
out=ROOT/'build/type.bin';out.parent.mkdir(exist_ok=True)
with out.open('wb') as f:
    f.write(struct.pack('<4s5I',b'RP03',len(entries),len(glyphs),len(positions),len(keys),len(glyphdata)))
    for t in entries:f.write(struct.pack('<IIIHHHxx',*t))
    for t in glyphs:f.write(struct.pack('<HHhhI',*t))
    for t in positions:f.write(struct.pack('<Ihh',*t))
    f.write(keys);f.write(glyphdata)
