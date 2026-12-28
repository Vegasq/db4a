"""Campaign artwork reconstructed from 68000 sprite and map loaders.

The sheet cell lists preserve cartridge order separately from the artist's
view. All positions are in 8-pixel cells except the facial offsets.
"""
from struct import unpack_from

from rom_assets import Chunk, Sheet, long, word

# PLAYER_HOUSE ($FFC274). The selection screen presents these as 1, 2, 0.
HOUSES = ('harkonnen', 'atreides', 'ordos')
TEMPLATE = 0x257e8
OWNERS = 0x95f64
SIZES = 0x962fc


def rectangle(x, y, code):
    """VDP sprite cells advance down a column before moving to the right."""
    if not 0 <= code <= 15 or x % 8 or y % 8:
        raise ValueError('invalid campaign sprite rectangle')
    for col in range((code >> 2) + 1):
        for row in range((code & 3) + 1):
            yield x//8 + col, y//8 + row


def layout(points):
    left, top = min(x for x, y in points), min(y for x, y in points)
    width = max(x for x, y in points) - left + 1
    height = max(y for x, y in points) - top + 1
    # The final foreground piece contains two overlapping cells. Keep the
    # earlier sources in a separate row instead of losing them in the PNG.
    cells, seen = [], {}
    spare = width * height
    for x, y in points:
        pos = (y - top) * width + x - left
        if pos in seen:
            cells[seen[pos]] = spare
            spare += 1
        seen[pos] = len(cells)
        cells.append(pos)
    return width, height, cells


def template(rom, first, end):
    # The base portrait is split between three VRAM transfers. Sprite
    # attributes select the bank for each piece. The eye and mouth slots
    # use the same layout for each of their five successive frames.
    points = []
    for slot in range(first, end):
        y, size, attr, x = unpack_from('>4H', rom, TEMPLATE + slot*8)
        if attr & 0x1800:
            raise ValueError('unexpected flipped portrait tile')
        points.extend(rectangle(x & ~7, y & ~7, (size >> 8) & 15))
    width, height, cells = layout(points)
    if sorted(cells) != list(range(width * height)):
        raise ValueError('incomplete campaign sprite grid')
    return width, height, cells


def portraits(cart):
    rom = cart.rom
    cart.part(TEMPLATE, 41*8, 'index/briefing-sprites.bin', 'sprites')
    cart.part(0x25930, 60, 'index/portraits.bin', 'descriptors')
    cart.portraits = {}
    for house, name in enumerate(HOUSES):
        colors = 0xa2c36 + 128*house
        cart.strips[colors] = 2
        info = dict(colors=colors)
        for part, ptr, first, end, frames in (('face', 0x25930, 15, 40, 1),
                                              ('eyes', 0x2593c, 9, 11, 5),
                                              ('mouth', 0x25948, 11, 15, 5)):
            key = f'{name}-{part}'
            pointer = ptr + 4*house
            width, height, tiles = template(rom, first, end)
            n = width * height
            cells = [i + frame*n for frame in range(frames) for i in tiles]
            chunk = cart.compressed(long(rom, pointer), n*32*frames, pointer, 'patterns')
            if chunk.decoded != chunk.transfer:
                raise ValueError(f'{key} does not fit sprite grid')
            cart.sheets[key] = Sheet(width, False, [chunk], cells)
            x, y = 0, 0
            if part != 'face':
                sprite = TEMPLATE + first*8
                dx, dy = unpack_from('>hh', rom, (0x25954 if part == 'eyes' else 0x25960)+4*house)
                x = word(rom, sprite+6) - word(rom, TEMPLATE+15*8+6) + dx
                y = word(rom, sprite) - word(rom, TEMPLATE+15*8) + dy
            info[part] = dict(sheet=key, frames=frames, width=8*width, height=8*height, x=x, y=y)
        cart.portraits[name] = info

    # $25BF4 and $25F84 use embedded addresses and cannot be relocated.
    for name, a, first, end, count in (('choice-border', 0xa27f4, 0, 3, 1),
                                        ('choice-upper', 0xa2810, 3, 6, 2),
                                        ('choice-lower', 0xa2a3c, 3, 6, 2),
                                        ('campaign-marker', 0x9cf20, 40, 41, 4)):
        width, height, tiles = template(rom, first, end)
        n = width*height
        cells = [i + frame*n for frame in range(count) for i in tiles]
        chunk = cart.compressed(a, len(cells)*32, None, 'patterns')
        if chunk.decoded != chunk.transfer:
            raise ValueError(f'wrong size for {name}')
        cart.sheets[name] = Sheet(width, False, [chunk], cells)


def territories(cart):
    rom = cart.rom
    cart.territories = []
    cart.palettes.update((0xa2d76, 0xa2df6))
    cart.part(0x95cf8, 20, 'index/shadow-selectors.bin', 'selectors')
    cart.part(OWNERS, 12, 'index/owner-pointers.bin', 'pointers')
    for i, name in enumerate(HOUSES):
        cart.part(long(rom, OWNERS+4*i), 180, f'index/{name}-owners.bin', 'selectors')
    cart.part(0x96054, 0x96150-0x96054, 'index/shadow-rectangles.bin', 'descriptors')
    cart.part(0x96178, 0x962d4-0x96178, 'index/territory-rectangles.bin', 'descriptors')
    cart.part(SIZES, 32, 'index/territory-sizes.bin', 'sizes')
    for layer, table, start, limit in (('shadow', 0x96150, 0x9631c, 0x986dc),
                                        ('territory', 0x962d4, 0x986de, 0x9cf1e)):
        cart.part(table, 40, f'index/{layer}-pointers.bin', 'pointers')
        for i in range(10):
            p = long(rom, table + i*4)
            points = []
            x = y = 0
            while p+6 <= table and long(rom, p):
                dx, dy, code = unpack_from('>hhH', rom, p)
                x += dx
                y += dy
                tiles = list(rectangle(x, y, code))
                if len(tiles) != word(rom, SIZES + 2*code):
                    raise ValueError(f'bad campaign size {code}')
                points.extend(tiles)
                p += 6
            if not points or p+4 > table or long(rom, p):
                raise ValueError('missing campaign rectangle terminator')
            width, height, cells = layout(points)
            name = f'{layer}-{i:02d}'
            size = len(cells)*32
            cart.part(start, size, f'patterns/{name}.bin', 'patterns')
            chunk = Chunk(start, size, size, size, False)
            cart.sheets[name] = Sheet(width, False, [chunk], cells)
            # The drawing origin is pixel (24,48), the row pitch 33 tiles.
            dest = [(y-6)*33 + x-3 for x, y in points]
            if not all(0 <= k < 462 for k in dest):
                raise ValueError(f'{name} outside campaign planes')
            cart.territories.append(dict(sheet=name, index=i, shadow=layer == 'shadow',
                                         destinations=dest, height=height))
            start += size
        if start != limit:
            raise ValueError(f'{layer} does not consume its pattern range')


def campaign(cart):
    portraits(cart)
    territories(cart)


def territory_planes(cart, house, mission, mask=0x3ff):
    """Reproduce $23F5C and $2427E before the map goes to VRAM."""
    if house not in range(3) or mission not in range(9):
        raise ValueError('invalid campaign selection')
    rom = cart.rom
    owners = long(rom, OWNERS+4*house) + mission*20
    out = bytearray(2*0x39c0)
    remap = rom[0x2407e:0x2417e]
    keep = rom[0x2417e:0x2427e]
    for part in cart.territories:
        i = part['index']
        if not (mask & (0x200 >> i)):
            continue
        selector = word(rom, (0x95cf8 if part['shadow'] else owners) + i*2)
        if selector > 3:
            raise ValueError('unexpected territory owner')
        src = cart.sheets[part['sheet']].pixels(rom)
        if selector & 1:
            src = src.translate(remap)
        for j, tile in enumerate(part['destinations']):
            base = (selector >> 1)*0x39c0 + tile*32
            for k, value in enumerate(src[j*32:j*32+32], base):
                out[k] = (out[k] & keep[value]) | value
    return bytes(out)
def portrait_image(cart, house, eye_frame, mouth_frame):
    """Compose three layers in the sprite template's coordinate space."""
    from tile_art import palette, sheet_image
    info = cart.portraits[house]

    def read(part):
        return sheet_image(cart.rom, cart.sheets[info[part]['sheet']])

    face = read('face')
    for part, frame in [('mouth', mouth_frame), ('eyes', eye_frame)]:
        spec = info[part]
        if not 0 <= frame < spec['frames']:
            raise ValueError('portrait frame out of range')
        y = frame*spec['height']
        sprite = read(part).crop((0, y, spec['width'], y+spec['height']))
        opacity = sprite.convert('L').point(lambda p: 255 if p else 0)
        face.paste(sprite, (spec['x'], spec['y']), opacity)
    start = info['colors'] + 32
    face.putpalette(palette(cart.rom[start:start+32]))
    return face


def map_image(cart, house, mission):
    """Compose the two 33 by 14 pattern planes for a static ownership view."""
    from tile_art import palette, render_map
    from struct import pack
    planes = territory_planes(cart, house, mission)
    addr = 0xa2df6 if mission == 8 else 0xa2d76
    colors = palette(cart.rom[addr:addr+128])
    top = render_map(pack('>462H', *range(462)), planes, colors, 33)
    under = render_map(pack('>462H', *(0x2000+i for i in range(462, 924))), planes, colors, 33)
    # The mask depends on index 0, including when another index is black.
    mask = top.point([0]+[255]*255, 'L')
    under.paste(top, mask=mask)
    return under
