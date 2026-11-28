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
lines=['1 ICON "launcher.ico"','1 24 "RoozPod.manifest"']
for dark in (0,1):
    for day in range(1,32):
        number=str(day).translate(str.maketrans('0123456789','۰۱۲۳۴۵۶۷۸۹'))
        def tray(size):
            k=size*4;img=Image.new('RGBA',(k,k));p=ImageDraw.Draw(img);bg,fg=('#fcfcfc','#12181b') if dark else ('#161b20','#ffffff')
            p.rounded_rectangle((0,0,k-1,k-1),radius=k*.25,fill=bg)
            p.rounded_rectangle((k*.28,k*.115,k*.72,k*.158),radius=k*.025,fill='#b0babe' if dark else '#7c878d')
            centered(p,(k*.50,k*.57),number,ImageFont.truetype(fontfile,round(k*(.78 if day<10 else .66))),fg)
            return img.resize((size,size),Image.Resampling.LANCZOS)
        name=f'{dark}-{day}';sizes=[16,20,24,32,48,64];frames=[tray(s) for s in sizes]
        frames[-1].save(out/(name+'.ico'),sizes=[(s,s) for s in sizes],append_images=frames[:-1])
        frames[-1].save(out/(name+'.png'))
        lines.append(f'{100+dark*31+day} ICON "{name}.ico"')
(out/'icons.rc').write_text('\n'.join(lines)+'\n')
