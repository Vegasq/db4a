"""Sprite layouts, construction controls and small pattern uploads."""
import struct

from rom_assets import Sheet, long, word


def record(rom, start):
    """$1088 reads one more than the count. Width and height here come
    from the hardware size byte. The first words are clipping extents.
    """
    count = word(rom, start)+1
    if count > 80:
        raise ValueError(f'impossible sprite count at {start:06X}')
    pieces = []
    for i in range(count):
        w, h, y, code, attr, x = struct.unpack_from('>HHhHHh', rom, start+2+12*i)
        if code & ~0x0f00:
            raise ValueError(f'bad sprite size at {start:06X} piece {i}')
        pieces.append(dict(x=x, y=y, width=8*(1+(code >> 10)), height=8*(1+(code >> 8 & 3)),
                           clip_width=w, clip_height=h, attributes=attr))
    return pieces


def descriptors(cart):
    """Some slots name a particular piece of a combined descriptor.
    The word immediately before that piece can be an X coordinate.
    """
    rom = cart.rom
    roots = set()
    cart.pieces = {}
    def add(start, separate=True):
        if start in roots:
            return
        pieces = record(rom, start)
        if separate:
            cart.part(start, 2+len(pieces)*12, f'sprites/{start:06x}.bin', 'sprites')
        cart.pieces[f'{start:06x}'] = pieces
        roots.add(start)

    # Each tank table is stored in full under index/. The hull pointer
    # starts 12 bytes after the turret pointer in the same record.
    for table in cart.tanks.values():
        for start in range(table, table+64*26, 26):
            add(start, False)
    for sprite in cart.sprites:
        if not sprite['source']:
            if sprite['descriptor'] != 0xffffffff:
                raise ValueError('invalid unused sprite slot')
            continue
        address = sprite['descriptor'] & 0xffffff
        start = address
        if 0x65ca6 <= address <= 0x65cbe:
            start = 0x65ca6
        for table in cart.tanks.values():
            if table <= address < table + 64*26:
                start = table + (address-table)//26*26
                break
        add(start)
        index, extra = divmod(address-start, 12)
        if extra or index > word(rom, start):
            raise ValueError(f'bad sprite slot {sprite["index"]}')
        sprite.update(record=f'{start:06x}', piece=index)

    # $9678 indexes by phase first. Only the north-facing records
    # appear in the regular sprite directory (slots 223..225).
    cart.part(0x641e6, 3*8*4, 'index/harvester-frames.bin', 'pointers')
    for p in range(0x641e6, 0x64246, 4):
        add(long(rom, p))
    cart.part(0x9584, 16, 'index/sprite-palettes.bin', 'selectors')
    cart.part(0x1164, 32, 'index/sprite-offsets.bin', 'positions')

    # Negative cursor selections at $4BFA bypass the ordinary directory.
    cart.part(0x64fe2, 64, 'index/placement-outlines.bin', 'pointers')
    cart.outlines = [long(rom, p) for p in range(0x64fe2, 0x65022, 4)]
    for start in cart.outlines:
        add(start)
    for start in (0x42b48, 0x4a13c, 0x4a2dc, 0x4a2fa, 0x4a68e, 0x4a69c,
                  0x4a6aa, 0x4a6c4, 0x4a6ea, 0x4a704):
        add(start)
    for first, n, stride, name in [(0x4a14a, 18, 8, 'catalog'), (0x4a56e, 12, 8, 'starport'),
                                   (0x4a514, 3, 16, 'catalog-controls')]:
        cart.part(first, n*stride, f'index/{name}-positions.bin', 'positions')
        for p in range(first, first+n*stride, stride):
            add(long(rom, p+4))
    cart.part(0x4a5ce, 24, 'index/starport-extra.bin', 'positions')
    cart.part(0x7e52, 28, 'index/footprint-shapes.bin', 'pointers')
    cart.part(0x8834, 6, 'index/footprint-position.bin', 'positions')
    for p in range(0x7e52, 0x7e6e, 4):
        add(long(rom, p))


def interface(cart):
    rom = cart.rom
    descriptors(cart)
    cart.part(0x42ac8, 128, 'index/caption-letters.bin', 'character-map')
    cart.raw('caption-font', 0x42cfa, 32*(1+max(rom[0x42ac8:0x42b48])), 17)
    cart.raw('catalog-cursor', 0x49fbc, 384, 4, True)
    cart.controls = []
    buttons = {}
    for p in range(0x4a514, 0x4a544, 16):
        dest = (word(rom, long(rom, p+4)+10) & 2047) * 32
        sources = []
        for start in (long(rom, p+8), long(rom, p+12)):
            if start not in buttons:
                key = f'catalog-button-{len(buttons)}'
                cart.raw(key, start, 128, 2, True)
                buttons[start] = key
            sources.append(buttons[start])
        cart.controls.append(dict(destination=dest, modes=sources))
    # Four 16x16 icons. A 2x2 sprite takes its left column first.
    cart.raw('catalog-footprints', 0x8634, 512, 8)
    cells = [2*n + row*8 + col for n in range(4) for col in range(2) for row in range(2)]
    cart.sheets['catalog-footprints'] = Sheet(8, False, cart.sheets['catalog-footprints'].chunks, cells)
    cart.raw('frame-animation', 0x690c, 8*128, 4)

    # The engine scans 73 building slots. Five more consecutive address
    # constants follow the same stride before the zero at $04A84E.
    for start, n, step, name in [(0x4a716, 78, 98, 'building'), (0x4a852, 102, 140, 'unit'),
                                 (0x4a9f2, 5, 32, 'building-count'), (0x4aa06, 5, 32, 'unit-count')]:
        base = long(rom, start)
        if base >> 16 != 255 or any(long(rom, start+i*4) != base+i*step for i in range(n)):
            raise ValueError(f'unexpected {name} pool layout')
        cart.part(start, n*4, f'index/{name}-ram.bin', 'ram-addresses')
