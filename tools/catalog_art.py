"""Construction and Starport previews loaded by $8302 and $9054.

An artist edits one indexed image, including its palette. Multiple selector
slots can point at one record. Relocate those records as a unit so that
an edit can introduce unique tiles or remove a horizontal reflection.
"""
from dataclasses import dataclass
import struct

from PIL import Image

import lcw
from mission_art import label
from rom_assets import Chunk, Sheet, long, word
from tile_art import palette, palette_bytes, render_map, sheet_bytes


@dataclass(frozen=True)
class Card:
    start: int
    chunk: Chunk
    selectors: list[dict]

    def pixels(self, rom):
        data = self.chunk.read(rom)
        # Two cards have transfer lengths different from their decoded
        # length. Preview the visible part after a cleared VRAM load.
        return data[:self.chunk.transfer].ljust(len(data), b'\0')

    def image(self, rom):
        a = self.start
        colors = palette(rom[a:a+32])
        words = b''.join(struct.pack('>H', word(rom, p) & 0x9fff)
                         for p in range(a+32, a+200, 2))
        return render_map(words, self.pixels(rom), colors, 12)


def cards(cart):
    rom = cart.rom
    cart.cards = {}
    by_address = {}
    objects = {(o['kind'], o['id']): o for o in cart.objects}
    cart.part(0x82fa, 8, 'index/catalog-cards.bin', 'pointers')
    for kind, table, n in (('building', 0x82fe, 19), ('unit', 0x82fa, 33)):
        addr = long(rom, table)
        cart.part(addr, n*4, f'index/{kind}-cards.bin', 'pointers')
        for i in range(n):
            ptr = addr+4*i
            a = long(rom, ptr)
            # Out-of-range entries for non-purchasable units point at the
            # following data table or use a null. Neither starts a picture.
            if a in (0, 0x95cd0):
                continue
            if a not in by_address:
                name = label(objects[kind, i])
                cart.part(a, 32, f'catalog/{name}/colors.bin', 'card-palette')
                cart.part(a+32, 168, f'catalog/{name}/map.bin', 'card-map')
                cart.part(a+200, 2, f'catalog/{name}/length.bin', 'length')
                chunk = cart.compressed(a+202, word(rom, a+200), None, 'patterns')
                if chunk.decoded % 32 or chunk.transfer & 1 or chunk.transfer > 0x1000:
                    raise ValueError(f'invalid catalog card at {a:#x}')
                for p in range(a+32, a+200, 2):
                    attr = word(rom, p)
                    if attr >> 11 not in (4, 5) or (attr & 2047)*32 >= chunk.decoded:
                        raise ValueError(f'unknown card tile at {p:#x}')
                cart.cards[name] = by_address[a] = Card(a, chunk, [])
            obj = objects.get((kind, i))
            use = label(obj) if obj else f'unit-menu-{i}'
            by_address[a].selectors.append(dict(kind=kind, id=i, label=use, pointer=ptr))


def replace(rom, base, card, image):
    if image.size != (96, 56) or image.mode != 'P' or max(image.tobytes()) > 15:
        raise ValueError('expected 96 by 56 indexed PNG using indices 0..15')
    rgb = image.getpalette()
    if rgb is None or len(rgb) < 48:
        raise ValueError('keep all 16 card palette entries')
    colors = palette_bytes(Image.frombytes('RGB', (16, 1), bytes(rgb[:48])), 1)
    if image.tobytes() == card.image(base).tobytes():
        rom[card.start:card.start+32] = colors
        return

    # Rebuild all 84 cells in row order. Reserve a blank pattern zero.
    # 85 patterns fit the largest existing card footprint.
    sheet = Sheet(12, False, [Chunk(0, 84*32, 84*32, 84*32, False)])
    data = bytes(32) + sheet_bytes(sheet, image)
    packed = lcw.encode(data)
    if lcw.decode(packed, 0, len(data)) != (data, len(packed)):
        raise ValueError('catalog card failed LCW round trip')
    start = len(rom)
    for use in card.selectors:
        struct.pack_into('>I', rom, use['pointer'], start)
    rom.extend(colors)
    rom.extend(struct.pack('>85H', *range(0x2001, 0x2055), len(data)))
    rom.extend(packed)
    if len(rom) & 1:
        rom.append(0)
