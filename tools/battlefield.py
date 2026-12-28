"""Ground, overlays and animated footprint layouts from the 68000 tables."""
from collections import Counter
from struct import unpack_from, iter_unpack

from mission_art import label
from rom_assets import long, word

CELLS = 0x4ade8
FLAGS = 0x4dae8
CELL_COUNT = (FLAGS - CELLS)//32
FOOTPRINTS = 0x6b738
SIZES = 0x6b826
TILES = 0x6a9b4
EFFECTS = 0xc80a2


def sequencer(cart, table, count, end, name):
    """A pair is a picture number and a signed delay. Stop on delay <= 0."""
    rom = cart.rom
    cart.part(table, 4*count, f'index/{name}-sequences.bin', 'pointers')
    seq = {}
    for i in range(count):
        start = pos = long(rom, table + 4*i)
        commands = []
        while pos + 4 <= end:
            picture, delay = unpack_from('>Hh', rom, pos)
            pos += 4
            if delay <= 0:
                break
            commands.append([picture, delay])
        else:
            raise ValueError(f'unterminated {name} sequence {i}')
        cart.part(start, pos-start, f'sequences/{name}-{start:06x}.bin', 'sequence')
        seq[str(i)] = dict(start=start, frames=commands)
    return seq


def cycles(cart):
    # $AFCA sends three 3×3 sprites per frame. The first set also
    # appears in the preload table. $B028 reuses direct sprite sources.
    rom = cart.rom
    cart.part(0xaf76, 72, 'index/aircraft-transfers.bin', 'descriptors')
    cart.part(0xafbe, 12, 'index/aircraft-frames.bin', 'pointers')
    cart.part(0xb01c, 12, 'index/effect-frames.bin', 'pointers')
    cart.cycles = []
    for i in range(3):
        src = long(rom, 0xafbe + i*4)
        fx = cart.sprites[180+i]['sheet']
        if cart.sheets[fx].chunks[0].address != long(rom, 0xb01c+4*i):
            raise ValueError('unexpected fixed effect transfer')
        frame = [fx]
        for j in range(3):
            addr, dest, size = unpack_from('>IHH', rom, src+8*j)
            preload = f'mission-{dest:04x}'
            if size != 144 or preload not in cart.banks:
                raise ValueError(f'invalid aircraft transfer at {src:#x}')
            if i:
                key = f'{preload}-frame-{i+1}'
                cart.raw(key, addr, size*2, 3, True)
            else:
                key = preload
                if addr != cart.sheets[key].chunks[0].address:
                    raise ValueError('unrecognized initial aircraft frame')
            frame.append(key)
        cart.cycles.append(frame)
    cart.raw('radar-dot', 0x6a80c, 32, 1)


def battlefield(cart):
    rom = cart.rom
    # $57E6 reads a signed byte per ground cell. The top seven
    # bits of a map word can select an overriding class 13 overlay.
    cart.part(0x5818, CELL_COUNT, 'game/cell-classes.bin', 'selectors')
    classes = list(unpack_from(f'>{CELL_COUNT}b', rom, 0x5818))
    if set(classes) != set(range(-1, 15)):
        raise ValueError('unexpected terrain class')
    start = long(rom, 0x4aa24)
    cart.part(0x4aa24, 4, 'index/icon-map.bin', 'pointers')
    cart.part(start, CELLS-start, 'index/icon-groups.bin', 'selectors')
    offsets = [word(rom, start+i*2) for i in range(word(rom, start))] + [(CELLS-start)//2]
    if len(offsets) != 28 or offsets != sorted(set(offsets)):
        raise ValueError('invalid icon groups')
    groups = {}
    for i, (first, last) in enumerate(zip(offsets, offsets[1:])):
        entries = [word(rom, start+2*j) for j in range(first, last)]
        if max(entries) >= CELL_COUNT:
            raise ValueError(f'icon group {i} exceeds the cell table')
        groups[str(i)] = entries

    cart.part(CELLS, FLAGS-CELLS, 'maps/battlefield.bin', 'cell-maps')
    cart.part(FLAGS, 64, 'index/flag-rows.bin', 'pointers')
    words = [v for v, in iter_unpack('>H', rom[CELLS:FLAGS])]
    count = sum(chunk.decoded//32 for chunk in cart.sheets['mission'].chunks)
    if {w & 0x7ff for w in words} != set(range(count)):
        raise ValueError('unexpected battlefield pattern references')
    cart.part(FOOTPRINTS, 7*18, 'index/footprints.bin', 'offsets')
    cart.part(SIZES, 14, 'index/footprint-sizes.bin', 'sizes')
    cart.part(0x6ba0c, 96, 'index/active-cells.bin', 'selectors')
    cart.tiles = sequencer(cart, TILES, 64, 0x6ae28, 'tile')
    cart.effects = sequencer(cart, EFFECTS, 24, EFFECTS, 'effect')
    cart.structures = {}
    for obj in cart.objects:
        kind, i, p = obj['kind'], obj['id'], obj['record']
        size = 92 if kind == 'unit' else 102
        cart.part(p, size, f'types/{label(obj)}.bin', 'type')
        if kind != 'building':
            continue
        layout = word(rom, p + 0x3c)
        group = word(rom, p + 0x3e)
        obj.update(layout=layout, group=group)
        if group < 11:
            continue  # the two slabs and wall have separate placement logic
        n = word(rom, SIZES + 2*layout)
        offsets = [word(rom, FOOTPRINTS + 18*layout + j*2) for j in range(n)]
        width = max(o%64 for o in offsets) + 1
        height = max(o//64 for o in offsets) + 1
        if (offsets != [64*y+x for y in range(height) for x in range(width)]
                or n != rom[0xb09c+layout]+1):
            raise ValueError(f'inconsistent building footprint {layout}')
        # $AE58 uses the type's group as the animation number. The
        # animation's starting cell is authoritative for each frame.
        frames = cart.tiles[str(group)]['frames']
        if not frames or any(a < 128 or a+n > CELL_COUNT for a, _ in frames):
            raise ValueError(f'unexpected construction sequence {group}')
        stages = list(dict.fromkeys(a for a, _ in frames))
        variants = [list(range(a, a+n)) for a in stages]
        names = ['Construction', 'Completed']
        if i in (15, 16):
            variants[1:] = [[cell] for cell in groups[str(group)][2:]]
            names[1:] = [f'Facing {j+1}' for j in range(8)]
        if i in (11, 12):
            # At $D7C4 the refinery changes two cells and Starport four.
            positions = [2, 5] if i == 12 else [4, 5, 7, 8]
            base = 0x6ba0c if i == 12 else 0x6ba2c
            for phase in range(4):
                cells = variants[1].copy()
                for j, index in enumerate(positions):
                    cells[index] = word(rom, base + 16*j + 2*phase)
                if phase == 0:
                    if cells != variants[1]:
                        raise ValueError('building phase zero differs from completed layout')
                else:
                    variants.append(cells)
                    names.append(f'Active {phase}')
        if len(variants) != len(names):
            raise ValueError('incomplete building variants')
        cart.structures[label(obj)] = dict(width=width, height=height, group=group,
                                            variants=variants, stages=names)
    cart.battlefield = dict(base=CELLS, count=CELL_COUNT, groups=groups, classes=classes)
    cycles(cart)


def atlas(cart):
    """Rearrange the 4×4 pattern blocks as 18 columns of 32-pixel cells."""
    from tile_art import palette, render_map
    data = cart.rom[CELLS:FLAGS]
    columns = 18
    rows = bytearray()
    for group in range(0, CELL_COUNT, columns):
        for row in range(4):
            for cell in range(group, group+columns):
                pos = 32*cell + row*8
                rows.extend(data[pos:pos+8])
    image = render_map(rows, cart.sheets['mission'].pixels(cart.rom),
                       palette(cart.rom[0xa6c90:0xa6d10]), columns*4)
    return image


def grids(cart):
    """Yield views in cell units. A negative ID denotes empty padding."""
    yield 'All 360 cells', 18, list(range(CELL_COUNT))
    for name, info in cart.structures.items():
        w = info['width']
        cells = []
        for y in range(info['height']):
            for v in info['variants']:
                cells.extend(v[y*w:(y+1)*w] + [-1])
            cells.pop()
        title = name.replace('-', ' ').title()
        yield title, (w+1)*len(info['variants'])-1, cells
    for key, record in cart.terrain.items():
        a, n = record['address'], record['side']
        cells = [0x7f if x == 0xb0 else 0xbf if x == 0xc0 else x
                 for x in cart.rom[a:a+n*n]]
        names = ' / '.join(x[10:14] for x in record['scenarios']) or 'Unused by scenarios'
        yield f'Grid {int(key):02d} · {names}', n, cells


def battlefield_view(cart, folder):
    """Only store each pattern once. The local browser draws the large grids."""
    image = atlas(cart)
    path = 'preview/battlefield.png'
    image.save(folder/path)
    words = [x for x, in iter_unpack('>H', cart.rom[CELLS:FLAGS])]
    counts = Counter(x & 0x7ff for x in words)
    uses = [counts[i] for i in range(len(counts))]
    views, layouts = [], []
    for index, (name, width, cells) in enumerate(grids(cart)):
        views.append([path, name])
        if not index:
            note = 'Ground and overlays · Select any 8×8 pattern'
        elif index <= len(cart.structures):
            note = ' · '.join(list(cart.structures.values())[index-1]['stages'])
        else:
            note = 'Base terrain before fields, buildings, visibility and units'
        layouts.append(dict(width=width, cells=cells, note=note))
    return dict(group='battlefield', views=views, grids=layouts, columns=72,
                patterns=words, counts=uses, classes=cart.battlefield['classes'])
