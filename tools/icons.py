"""Render RoozPod's folded calendar page at native launcher and tray resolutions."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import math
root=Path(__file__).resolve().parents[1]
out=root/'build/icons';out.mkdir(parents=True,exist_ok=True)
fontfile=str(root/'assets/Vazirmatn-Bold.ttf')
def centered(pen,xy,glyph,font,color):
    b=pen.textbbox((0,0),glyph,font=font)
    pen.text((xy[0]-(b[0]+b[2])/2,xy[1]-(b[1]+b[3])/2),glyph,font=font,fill=color)
def launcher(size):
    n=size*2
    def pt(v):return round(v*n/128)
    def coords(*points):return tuple(pt(v) for v in points)
    rgba=Image.new('RGBA',(n,n));mask=Image.new('L',(n,n))
    ImageDraw.Draw(mask).rounded_rectangle(coords(8,8,120,120),radius=pt(27),fill=255)
    low=(37,55,111);high=(44,166,166)
    grad=Image.new('RGB',(n,n));pen=ImageDraw.Draw(grad)
    for y in range(n):
        t=y/(n-1)
        pen.line((0,y,n,y),fill=tuple(round(a+(b-a)*t) for a,b in zip(high,low)))
    rgba.paste(grad,(0,0),mask);pen=ImageDraw.Draw(rgba)
    def rr(x1,y1,x2,y2,r,col):pen.rounded_rectangle(coords(x1,y1,x2,y2),radius=pt(r),fill=col)
    rr(33,37,102,101,13,'#23556d');rr(30,33,99,97,12,'#a6e1df')
    rr(25,28,94,92,12,'#f4faf4')
    pen.polygon([coords(73,92),coords(94,72),coords(94,83),coords(85,92)],fill='#3a838e')
    pen.polygon([coords(73,92),coords(76,77),coords(94,72)],fill='#b7dfda')
    for x in (40,72):rr(x,22,x+5,34,2.5,'#c2ebe0')
    centered(pen,coords(58,61),'۷',ImageFont.truetype(fontfile,pt(47)),'#294d68')
    return rgba.resize((size,size),Image.Resampling.LANCZOS)
launcher(1024).save(out/'launcher.png')
sizes=[16,20,24,32,48,64,128,256]
launcher(256).save(out/'launcher.ico',sizes=[(s,s) for s in sizes],append_images=[launcher(s) for s in sizes[:-1]])
import shutil
shutil.copy2(root/'tools/RoozPod.manifest',out/'RoozPod.manifest')
import re
header=(root/'src/version.h').read_text(encoding='utf-8')
define=lambda k:re.search(r'#define '+k+r' "([^"]*)"',header).group(1)
version,publisher,year=define('RP_VERSION'),define('RP_PUBLISHER'),define('RP_YEAR')
numbers=','.join((version.split('.')+['0'])[:4])
# Windows shows these under Properties > Details. The "Verified publisher" in
# security prompts needs a code-signing certificate and cannot be set here.
lines=['#pragma code_page(65001)','1 ICON "launcher.ico"','1 24 "RoozPod.manifest"',
 f'1 VERSIONINFO FILEVERSION {numbers} PRODUCTVERSION {numbers} FILEOS 0x40004 FILETYPE 0x1',
 'BEGIN','BLOCK "StringFileInfo"','BEGIN','BLOCK "040904b0"','BEGIN',
 f'VALUE "CompanyName", "{publisher}"',f'VALUE "LegalCopyright", "{publisher} \u00a9 {year}"'.replace('\\u00a9','\u00a9'),
 'VALUE "FileDescription", "RoozPod Persian calendar"','VALUE "ProductName", "RoozPod"',
 f'VALUE "FileVersion", "{version}"',f'VALUE "ProductVersion", "{version}"','VALUE "OriginalFilename", "RoozPod.exe"','VALUE "InternalName", "RoozPod"',
 'END','END','BLOCK "VarFileInfo"','BEGIN','VALUE "Translation", 0x409, 1200','END','END']
for dark in (0,1):
    for day in range(1,32):
        number=f'{day:02d}'.translate(str.maketrans('0123456789','۰۱۲۳۴۵۶۷۸۹'))
        def tray(size):
            # Two-digit day on a full-bleed tile: warm black on light taskbars,
            # warm white on dark ones (the YoRHa paper and ink colours).
            k=size*4;img=Image.new('RGBA',(k,k));p=ImageDraw.Draw(img)
            bg,fg=('#f4f1ea','#1f1e1c') if dark else ('#1f1e1c','#f4f1ea')
            p.rounded_rectangle((0,0,k-1,k-1),radius=k*.24,fill=bg)
            font=ImageFont.truetype(fontfile,round(k*.74))
            b=p.textbbox((0,0),number,font=font)
            while b[2]-b[0]>k*.86:
                font=ImageFont.truetype(fontfile,font.size-1);b=p.textbbox((0,0),number,font=font)
            centered(p,(k*.5,k*.5),number,font,fg)
            return img.resize((size,size),Image.Resampling.LANCZOS)
        name=f'{dark}-{day}';sizes=[16,20,24,32,48,64];frames=[tray(s) for s in sizes]
        frames[-1].save(out/(name+'.ico'),sizes=[(s,s) for s in sizes],append_images=frames[:-1])
        frames[-1].save(out/(name+'.png'))
        lines.append(f'{100+dark*31+day} ICON "{name}.ico"')
(out/'icons.rc').write_text('\n'.join(lines)+'\n',encoding='utf-8')
