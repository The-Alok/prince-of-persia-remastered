"""Bake the launcher's ASCII glyphs at native size. No runtime font dependency."""
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
atlas = Image.new('RGBA', (32 * 32, 3 * 4 * 40))
draw = ImageDraw.Draw(atlas)
for row, (family, style, size) in enumerate([
        ('Sans', 'Regular', 14), ('Sans', 'Bold', 15),
        ('Sans', 'Regular', 16), ('Serif', 'Regular', 31)]):
    path = f'/usr/share/fonts/liberation-{family.lower()}-fonts/Liberation{family}-{style}.ttf'
    font = ImageFont.truetype(path, size)
    for i in range(95):
        x, y = i % 32 * 32, (row * 3 + i // 32) * 40
        draw.text((x, y), chr(32+i), font=font, fill='white')
        # Store advance outside the printable portion of the cell.
        atlas.putpixel((x, y+39), (round(font.getlength(chr(32+i))), 0, 0, 255))
atlas.save(ROOT / 'doc/images/launcher-type.png')
