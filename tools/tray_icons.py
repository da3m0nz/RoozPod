"""Render the Tauri app's daily tray icons: app/src-tauri/tray/<dark>-<size>.png, each a strip of
the 31 days side by side, drawn at that size (the app picks the size the taskbar uses, so the
system never has to shrink a large picture, which smears the digits).

The day of the month, large, on a rounded square: warm black on light taskbars (dark=0) and
warm white on dark ones (dark=1)."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root = Path(__file__).resolve().parents[1]
out = root / 'app/src-tauri/tray'
out.mkdir(parents=True, exist_ok=True)
for old in out.glob('*.png'): old.unlink()
fontfile = str(root / 'assets/Vazirmatn-Bold.ttf')
SIZES = (16, 20, 24, 32, 40, 48, 64)

def tile(size, day, dark):
    number = f'{day:02d}'.translate(str.maketrans('0123456789', '۰۱۲۳۴۵۶۷۸۹'))
    k = size * 4
    img = Image.new('RGBA', (k, k))
    p = ImageDraw.Draw(img)
    bg, fg = ('#f4f1ea', '#1f1e1c') if dark else ('#1f1e1c', '#f4f1ea')
    p.rounded_rectangle((0, 0, k - 1, k - 1), radius=k * .22, fill=bg)
    font = ImageFont.truetype(fontfile, round(k * .92))
    b = p.textbbox((0, 0), number, font=font)
    while b[2] - b[0] > k * .9 or b[3] - b[1] > k * .78:
        font = ImageFont.truetype(fontfile, font.size - 1)
        b = p.textbbox((0, 0), number, font=font)
    p.text((k * .5 - (b[0] + b[2]) / 2, k * .5 - (b[1] + b[3]) / 2), number, font=font, fill=fg)
    return img.resize((size, size), Image.Resampling.LANCZOS)

for dark in (0, 1):
    for size in SIZES:
        strip = Image.new('RGBA', (size * 31, size))
        for day in range(1, 32): strip.paste(tile(size, day, dark), ((day - 1) * size, 0))
        strip.save(out / f'{dark}-{size}.png', optimize=True)
