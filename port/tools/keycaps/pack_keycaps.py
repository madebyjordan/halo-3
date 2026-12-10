#!/usr/bin/env python3
"""Bake the keycaps of generate_keycap.py into native font-cache records for the PC port.

The pack is checked in as port/sdk/input/keycaps_pack.h (a C byte array that port/sdk/input/keycap.c includes), so
building the game needs none of this script's tools. Run it again after changing generate_keycap.py, this script or
port/data/fonts/halo3.otf:

    python port/tools/keycaps/pack_keycaps.py port/sdk/input/keycaps_pack.h

It needs Python 3 with fontTools and Pillow, and an SVG renderer: rsvg-convert (librsvg), or ImageMagick's `magick`
built with librsvg (its Windows builds are). Ported from ODST Reloaded's port/tools/pack_keycaps.py, which writes the
same pack as a binary file at build time.
"""
import argparse
import itertools
import shutil
import string
import struct
import subprocess
import tempfile
from pathlib import Path
from xml.etree import ElementTree as ET

from PIL import Image
from generate_keycap import COLOR, HEIGHT, keycap

# Compact labels from keyboard_mouse.c, plus the unbound-to-a-button mouse-look prompt.
LABELS = (*string.ascii_uppercase, *string.digits, *(f'F{i}' for i in range(1, 13)),
          *'Esc Tab Space Enter Bksp Up Down Left Right Shift RShift Ctrl RCtrl Alt RAlt'.split(),
          *'Caps Home End Ins Del PgUp PgDn LMB RMB MMB M4 M5 WheelUp WheelDn Wheel Mouse'.split(),
          *"`-=[]\\;',./")
HEIGHTS = (14, 18, 21, 24, 30, 42)


def packed_pixels(image):
    """Retail literal ARGB4444 followed by transparent or opaque repeat runs."""
    data = bytearray()
    for pixel, group in itertools.groupby(getattr(image, 'get_flattened_data', image.getdata)(), lambda p:
            ((p[3] >> 4) << 12 | (p[0] >> 4) << 8 | (p[1] >> 4) << 4 | p[2] >> 4) if p[3] >= 16 else 0):
        count = sum(1 for _ in group)
        if pixel >> 12 in (0, 15):
            if pixel:
                data.extend(struct.pack('>BH', 0, pixel))
                count -= 1
            while count:
                n = min(count, 63)
                data.append(n | (64 if pixel else 0))
                count -= n
        else:
            data.extend(struct.pack('>BH', 0, pixel) * count)
    return data


def render(svg, png, width):
    """The SVG sheet as a PNG `width` pixels wide, with librsvg."""
    if shutil.which('rsvg-convert'):
        subprocess.run(['rsvg-convert', '-w', str(width), '-o', str(png), str(svg)], check=True)
        return
    magick = shutil.which('magick')
    if not magick:
        raise SystemExit('pack_keycaps.py needs rsvg-convert or ImageMagick (magick) to draw the keycaps')
    # librsvg through ImageMagick: an SVG of N CSS pixels at 96 dpi is N pixels wide, so 3x is 288 dpi.
    density = 96 * width / int(ET.parse(svg).getroot().get('width'))
    subprocess.run([magick, '-background', 'none', '-density', f'{density:g}', f'RSVG:{svg}', f'PNG32:{png}'],
                   check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('output', type=Path, help='the C header to write (port/sdk/input/keycaps_pack.h)')
    output = parser.parse_args().output
    assets = {label: keycap(label) for label in LABELS}
    labels = sorted(assets)
    assert len(labels) <= 128
    # Render every key at 3x once, then downsample each strike with premultiplied alpha. Every action shares one
    # style, so e_port_keycap_color does not select a record.
    row = []
    for i, label in enumerate(labels):
        row.append(f'<g transform="translate(0 {HEIGHT*i})">{assets[label]}</g>')
    width, height = max(int(ET.fromstring(svg).get('width')) for svg in assets.values()), HEIGHT*len(labels)
    sheet = f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}">' + ''.join(row) + '</svg>'
    with tempfile.TemporaryDirectory() as tmp:
        src, png = Path(tmp)/'sheet.svg', Path(tmp)/'sheet.png'
        src.write_text(sheet)
        render(src, png, width * 3)
        master = Image.open(png).convert('RGBA')
        master.load()
    if master.size != (width * 3, height * 3):
        raise SystemExit(f'the keycap sheet rendered at {master.size}, not {(width * 3, height * 3)}')
    header = struct.pack('<HH', len(labels), len(HEIGHTS)) + bytes(HEIGHTS)
    header += b''.join(struct.pack('12s', label.encode('ascii')) for label in labels)
    header += bytes(-len(header) % 4)
    records = bytearray()
    offsets = []
    start = len(header) + 4*len(HEIGHTS)*len(labels)
    for h, (i, label) in itertools.product(HEIGHTS, enumerate(labels)):
        w = int(ET.fromstring(assets[label]).get('width'))
        y = 3*HEIGHT*i
        glyph = master.crop((0,y,3*w,y+3*HEIGHT)).resize((round(w*h/HEIGHT),h), getattr(Image, 'Resampling', Image).LANCZOS)
        pixels = packed_pixels(glyph)
        offsets.append(start + len(records))
        records.extend(struct.pack('<hH4h', glyph.width+1, len(pixels), glyph.width, h, 0, round(h*.81)))
        records.extend(pixels)
        records.extend(bytes(-len(records)%2))
    pack = header + struct.pack(f'<{len(offsets)}I', *offsets) + records
    lines = ['// Generated by port/tools/keycaps/pack_keycaps.py from generate_keycap.py and port/data/fonts/halo3.otf;',
             '// do not edit. Regenerate with: python port/tools/keycaps/pack_keycaps.py port/sdk/input/keycaps_pack.h',
             f'// {len(labels)} keys at {len(HEIGHTS)} strikes ({", ".join(map(str, HEIGHTS))} pixels), color {COLOR}.',
             f'static const _Alignas(4) unsigned char pack[{len(pack)}] = {{']
    for i in range(0, len(pack), 40):
        lines.append(','.join(map(str, pack[i:i+40])) + ',')
    lines.append('};')
    output.write_text('\n'.join(lines) + '\n', newline='\n')


if __name__ == '__main__':
    main()
