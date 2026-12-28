"""Editable house-selection plane. Rebuild the patterns and tilemap together.

The house picker has a private pattern table and map. Its cursor and text
are loaded independently. Leave shared scenes and their aliases untouched.
"""
import struct

from PIL import Image

import lcw
from rom_assets import SCENES, word
from tile_art import palette_bytes, scene_preview

SOURCE = 'backgrounds/house-select.png'
CONFLICTS = ('tiles/house-select.png', 'colors/0a6a10.png')
# Leave the window at $6000 and the font at $8000 alone.
MAX_TILES = 0x6000 // 32


def patterns(image, old_map):
    """Return unique 4-bit patterns and a plane of VDP attribute words."""
    if image.mode != 'P' or image.size != (512, 224):
        raise ValueError('expected a 512 by 224 indexed PNG')
    if len(old_map) != 64*28*2:
        raise ValueError('unexpected house selection plane size')
    data = image.tobytes()
    tiles = bytearray(32)
    lookup = {bytes(64): 0}
    layout = bytearray()
    for y in range(0, 224, 8):
        for x in range(0, 512, 8):
            p = y*512 + x
            source = b''.join(data[i:i+8] for i in range(p, p+4096, 512))
            banks = {v//16 for v in source if v}
            if any(v >= 64 or v in (16, 32, 48) for v in source):
                raise ValueError(f'use index 0 for blank pixels and indices 1–15, 17–31, '
                                 f'33–47 or 49–63 for colors at ({x}, {y})')
            if len(banks) > 1:
                raise ValueError(f'8 by 8 tile at pixel ({x}, {y}) mixes palette banks')
            raw = bytes(v & 15 for v in source)
            if raw not in lookup:
                index = len(tiles)//32
                if index >= MAX_TILES:
                    raise ValueError(f'over {MAX_TILES} distinct tiles including blank at ({x}, {y}). '
                                     'Reuse tiles, flipped copies or blank areas')
                tiles.extend((a << 4) | b for a, b in zip(raw[::2], raw[1::2]))
                rows = [raw[i:i+8] for i in range(0, 64, 8)]
                for flags, pixels in ((0, raw), (0x800, b''.join(row[::-1] for row in rows)),
                                      (0x1000, b''.join(reversed(rows))), (0x1800, raw[::-1])):
                    lookup.setdefault(pixels, index | flags)
            old = word(old_map, len(layout))
            bank = next(iter(banks), old >> 13 & 3)
            attr = (old & 0x8000) | (bank << 13) | lookup[raw]
            layout.extend(struct.pack('>H', attr))
    return bytes(tiles), bytes(layout)


def append_stream(rom, raw):
    addr = len(rom)
    stream = lcw.encode(raw)
    if lcw.decode(stream, 0, len(raw)) != (raw, len(stream)):
        raise ValueError('background compression failed verification')
    rom.extend(stream)
    if len(rom) & 1:
        rom.append(0)
    return addr


def replace(rom, cart, image):
    scene = cart.scenes[0]
    original, old_map = scene_preview(cart, scene)
    if image.mode != 'P' or image.size != original.size:
        raise ValueError('expected a 512 by 224 indexed PNG')
    rgb = image.getpalette()
    if rgb is None or len(rgb) < 192:
        raise ValueError('keep the four 16-color palette banks')
    pal = palette_bytes(Image.frombytes('RGB', (16, 4), bytes(rgb[:192])))
    rom[scene.palette:scene.palette+128] = pal
    if image.tobytes() == original.tobytes():
        return
    data, layout = patterns(image, old_map)
    # $CD8 consumes pattern counts, $C7D4E consumes bytes. $FF0000
    # is shared scratch RAM. Waits in both loops keep the chunks apart.
    descriptors = bytearray()
    for start in range(0, len(data), 4096):
        block = data[start:start+4096]
        offset = append_stream(rom, block)
        descriptors.extend(struct.pack('>HI', 0x8000 | (len(block)//32), offset))
    struct.pack_into('>I', rom, SCENES, len(rom))
    rom.extend(descriptors + bytes(2))
    chunk, = cart.maps[scene.tilemap]
    if chunk.pointer is None or chunk.transfer != len(layout):
        raise ValueError('unexpected house selection map descriptor')
    addr = append_stream(rom, layout)
    struct.pack_into('>I', rom, chunk.pointer, addr)
