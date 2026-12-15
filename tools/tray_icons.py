"""Render the Tauri app's daily tray icons (app/src-tauri/tray/<dark>-<day>.png).

The same tile as tools/icons.py: the day of the month on a rounded square,
warm black on light taskbars (dark=0) and warm white on dark ones (dark=1)."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root = Path(__file__).resolve().parents[1]
out = root / 'app/src-tauri/tray'
out.mkdir(parents=True, exist_ok=True)
fontfile = str(root / 'assets/Vazirmatn-Bold.ttf')
size = 64
for dark in (0, 1):
    for day in range(1, 32):
        number = f'{day:02d}'.translate(str.maketrans('0123456789', '۰۱۲۳۴۵۶۷۸۹'))
        k = size * 4
        img = Image.new('RGBA', (k, k))
        p = ImageDraw.Draw(img)
        bg, fg = ('#f4f1ea', '#1f1e1c') if dark else ('#1f1e1c', '#f4f1ea')
        p.rounded_rectangle((0, 0, k - 1, k - 1), radius=k * .24, fill=bg)
        font = ImageFont.truetype(fontfile, round(k * .74))
        b = p.textbbox((0, 0), number, font=font)
        while b[2] - b[0] > k * .86:
            font = ImageFont.truetype(fontfile, font.size - 1)
            b = p.textbbox((0, 0), number, font=font)
        p.text((k * .5 - (b[0] + b[2]) / 2, k * .5 - (b[1] + b[3]) / 2), number, font=font, fill=fg)
        img.resize((size, size), Image.Resampling.LANCZOS).save(out / f'{dark}-{day}.png', optimize=True)
