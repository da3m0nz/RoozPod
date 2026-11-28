from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root=Path(__file__).resolve().parents[1]
out=root/'build/icons'
out.mkdir(parents=True,exist_ok=True)
lines=[]
for dark in (0,1):
    for day in range(1,32):
        number=str(day).translate(str.maketrans('0123456789','۰۱۲۳۴۵۶۷۸۹'))
        def draw(size):
            scale=4
            image=Image.new('RGBA',(size*scale,)*2,(0,0,0,0))
            pen=ImageDraw.Draw(image)
            bg,fg=('white','black') if dark else ('black','white')
            pen.rounded_rectangle((0,0,size*scale-1,size*scale-1),radius=size*scale//5,fill=bg)
            font=ImageFont.truetype(str(root/'assets/Vazirmatn.ttf'),int(size*scale*(.83 if day<10 else .68)))
            font.set_variation_by_axes([700])
            box=pen.textbbox((0,0),number,font=font)
            pen.text(((size*scale-box[0]-box[2])/2,(size*scale-box[1]-box[3])/2),number,font=font,fill=fg)
            return image.resize((size,size),Image.Resampling.LANCZOS)
        name=f'{dark}-{day}'
        sizes=[16,20,24,32,48,64]
        frames=[draw(s) for s in sizes]
        frames[-1].save(out/(name+'.ico'),sizes=[(s,s) for s in sizes],append_images=frames[:-1])
        frames[-1].save(out/(name+'.png'))
        lines.append(f'{100+dark*31+day} ICON "{name}.ico"')
(out/'icons.rc').write_text('\n'.join(lines)+'\n')
