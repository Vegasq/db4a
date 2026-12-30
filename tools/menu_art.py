"""Build the SDL menus from the same extracted patterns as the game."""
import argparse
from dataclasses import replace
import json
from pathlib import Path
import struct

from assets import apply_art, write_file
from link_assets import art_layout, read_data
from tile_art import indices, scene_preview, sheet_image


def background(cart, name):
    scene = next(s for s in cart.scenes if s.name == name)

    # A replacement compressed stream can outgrow its original slot.
    for chunks in (cart.sheets[scene.tiles].chunks, cart.maps[scene.tilemap]):
        for i, chunk in enumerate(chunks):
            if chunk.pointer is not None:
                addr, = struct.unpack_from('>I', cart.rom, chunk.pointer)
                chunks[i] = replace(chunk, address=addr)
    return scene_preview(cart, scene)[0]


def generate(folder, art):
    manifest = json.loads((folder / 'manifest.json').read_text())
    data, _ = read_data(folder, manifest)
    cart = art_layout(data, manifest)
    if art:
        cart.rom = apply_art(data, art, cart)

    desert = background(cart, 'resume')
    options = background(cart, 'options')
    # Both tile maps bake the same START instruction into the ground.
    # Extend the adjacent terrain through its lettering only. The password
    # scene distinguishes the shadow (9) from the black terrain (7).
    for x in range(72, 240):
        for y in range(192, 200):
            if desert.getpixel((x, y)) in (8, 9, 13):
                for scene in (desert, options):
                    scene.putpixel((x, y), scene.getpixel((x, 191 if y < 196 else 200)))

    font = bytearray(indices(cart.sheets['dialog-font'].pixels(cart.rom)))
    # The dialog percent sign is a thin alternate-palette glyph. Use
    # the heavier HUD glyph with the dialog's one-pixel drop shadow.
    start = ord('%') * 64
    percent = indices(cart.sheets['shared-font'].pixels(cart.rom))[start:start+64]
    for i, value in enumerate(percent):
        shadow = i >= 8 and i % 8 and percent[i-9] == 9
        font[start+i] = 8 if value == 9 else 15 if shadow else 0
    cursor = sheet_image(cart.rom, cart.sheets['cursor-008'])
    palette = bytes(desert.getpalette())
    colors = ','.join('0x'+palette[i:i+3].hex() for i in range(0, len(palette), 3))
    lines = ['#include "menu_art.h"', f'const unsigned menu_palette[64] = {{{colors}}};']

    def array(name, raw, width):
        lines.append(f'const uint8_t {name}[{len(raw)//width}][{width}] = {{')
        for i in range(0, len(raw), width):
            lines.append('    {' + ','.join(map(str, raw[i:i+width])) + '},')
        lines.append('};')

    array('menu_font', font, 64)
    array('menu_selector', cursor.tobytes(), 16)
    array('menu_desert', desert.crop((0, 128, 320, 224)).tobytes(), 320)
    array('menu_options_footer', options.crop((72, 192, 240, 200)).tobytes(), 168)
    return ('\n'.join(lines)+'\n').encode('ascii')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--art', type=Path)
    args = parser.parse_args()
    source = generate(args.folder, args.art)
    out = Path('build/menu_art.c')
    if not out.exists() or source != out.read_bytes():
        write_file(out, source)
