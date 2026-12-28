"""Animated training planes, pointer graphics and title menu sprites.

$041662 expands up to two LCW delta streams into work RAM. $0417E0
applies just one packet to the previous plane. The packet count is a byte
count. A word need not be aligned and a packet can start at an odd address.
"""
from dataclasses import asdict
import struct

from commands import streams
from rom_assets import long, word, Sheet
from tile_art import palette, render_map


def frames(raw):
    """Emit just the 40 visible columns from each 64-column plane."""
    p = 0
    plane = bytearray(40*28*2)
    while p+2 <= len(raw):
        size = word(raw, p)
        p += 2
        if size == 0xffff:
            if p != len(raw):
                raise ValueError('trailing tutorial packet data')
            return
        end, cell = p + size, 0
        if end > len(raw):
            raise ValueError('truncated tutorial packet')
        while p < end:
            op = raw[p]
            p += 1
            if not op:
                raise ValueError('zero tutorial run')
            if op == 128:
                if p >= end:
                    raise ValueError('truncated tutorial skip')
                cell += raw[p]
                p += 1
            else:
                n = op & 127
                count = 2*n if op > 128 else 2
                if p + count > end:
                    raise ValueError('truncated tutorial tiles')
                data = raw[p:p+count]
                p += count
                plane[2*cell:2*(cell+n)] = data if op > 128 else data*n
                cell += n
            if cell > 40*28:
                raise ValueError('tutorial delta exceeds visible plane')
        if cell != 40*28:
            raise ValueError('incomplete tutorial frame')
        yield bytes(plane)
    raise ValueError('missing tutorial terminator')


def sprite_frame(rom, addr, tile_base, count):
    """Make a tilemap from $1000's 12-byte sprite descriptors, respecting
    local flips and VDP column order. The caller controls screen position.
    """
    pieces = []
    for n in range(word(rom, addr)+1):
        w, h, y, code, attr, x = struct.unpack_from('>6H', rom, addr+2+12*n)
        if (x | y | w | h) & 7 or (w//8-1)*4 + h//8-1 != code >> 8:
            raise ValueError(f'invalid sprite dimensions at {addr:06X}')
        pieces.append((x//8, y//8, w//8, h//8, attr))
    cols = max(x+w for x, y, w, h, attr in pieces)
    rows = max(y+h for x, y, w, h, attr in pieces)
    grid = [-1] * (cols*rows)
    for x, y, w, h, attr in pieces:
        for col in range(w):
            for row in range(h):
                tile = (attr & 2047) - tile_base + col*h + row
                dx = x + (w-1-col if attr & 0x800 else col)
                dy = y + (h-1-row if attr & 0x1000 else row)
                if not 0 <= tile < count or grid[dy*cols+dx] != -1:
                    raise ValueError(f'invalid sprite tile at {addr:06X}')
                grid[dy*cols+dx] = (attr & 0xf800) | tile
    return dict(columns=cols, cells=grid, address=addr)


def extract(cart):
    rom = cart.rom
    cart.tutorial = {}
    cart.tutorial_sprites = {}
    cart.part(0x416da, 12*12, 'index/training-scenes.bin', 'descriptors')
    palettes, owners = {}, {}
    for _, cmds in streams(rom):
        current = owner = None
        for cmd in cmds:
            if cmd.opcode == 4:
                current = word(rom, cmd.pc+2)
                if current >= 12:
                    raise ValueError('invalid training scene')
                if long(rom, 0x416da + current*12):
                    owner = current
                if owner is None or owners.setdefault(current, owner) != owner:
                    raise ValueError('invalid training pattern reference')
            elif cmd.opcode in (0x10, 0x2c):
                address = long(rom, cmd.pc+2)
                cart.palettes.add(address)
                if cmd.opcode == 0x10:
                    if palettes.setdefault(current, address) != address:
                        raise ValueError('changed training palette reference')
    for i in range(12):
        record = 0x416da + i*12
        start, a, b = struct.unpack_from('>III', rom, record)
        if not any((start, a, b)):
            continue
        key = f'training-{i:02d}'
        sheet = f'training-{owners[i]:02d}'
        if start:
            cart.sheets[sheet] = Sheet(16, False, cart.descriptors(start, 'patterns'))
        planes = []
        for pointer, plane in ((record+4, a), (record+8, b)):
            if plane:
                chunk = cart.compressed(plane, 0, pointer, 'deltas')
                n = sum(1 for _ in frames(chunk.read(rom)))
                if planes and n != planes[0]['frames']:
                    raise ValueError('training plane lengths disagree')
                planes.append(dict(**asdict(chunk), frames=n))
        cart.tutorial[key] = dict(sheet=sheet, palette=palettes[owners[i]], planes=planes)

    # All three menu animations have fifteen frames. The first fifteen
    # addresses also occur in an older 8-byte directory at $019048.
    cart.part(0x13216, 48, 'index/training-overlay.bin', 'sprites')
    cart.part(0x19048, 120, 'index/menu-overlay.bin', 'sprites')
    cart.part(0x19576, 192, 'index/menu-frames.bin', 'sprites')
    cart.part(0x19636, 12, 'index/menu-motion.bin', 'pointers')
    for i in range(3):
        motion = long(rom, 0x19636+i*4)
        if motion != 0x19642 + 210*i:
            raise ValueError('unexpected title animation bounds')
        cart.part(motion, 210, f'motion/menu-{i}.bin', 'motion')
    cart.part(0x137f2, 128, 'index/training-palette-copy.bin', 'retained-palette')
    for name, address, base, starts in (
            ('training-overlay', 0x13872, 0x5960, [long(rom, a) for a in range(0x1321a, 0x13246, 8)]),
            ('menu-overlay', 0x17f2a, 0x6200,
             [long(rom, long(rom, group)+4*i) for group in range(0x19576, 0x19582, 4)
              for i in range(15)])):
        chunks = cart.descriptors(address, 'patterns')
        count = sum(chunk.decoded//32 for chunk in chunks)
        cart.sheets[name] = Sheet(16, False, chunks)
        cart.tutorial_sprites[name] = []
        for i, start in enumerate(starts):
            cart.part(start, 2+12*(word(rom, start)+1), f'sprites/{name}-{i:02d}.bin', 'sprites')
            cart.tutorial_sprites[name].append(sprite_frame(rom, start, base//32, count))


def plane_frames(cart, plane):
    import lcw
    data, _ = lcw.decode(cart.rom, plane['address'], plane['decoded'])
    return frames(data)


def views(cart, folder):
    """Render individual planes as well as composites. A mixed tile can
    have two sources, so only single planes are used for click-through.
    """
    from PIL import Image
    from tile_art import preview_palette

    for name, entry in cart.tutorial.items():
        key, pal = entry['sheet'], entry['palette']
        patterns = cart.sheets[key].pixels(cart.rom)
        colors = palette(cart.rom[pal:pal+128])
        framesets = [plane_frames(cart, p) for p in entry['planes']]
        item = dict(name=name, sheet=key, group='training', columns=40, views=[], frameWords=[],
                    type='Tutorial · Backgrounds', palette=f'colors/{pal:06x}.png',
                    paletteNote=f'Initial colors ${pal:06X}', note='Choose an individual plane to locate a tile.')
        for i, maps in enumerate(zip(*framesets, strict=True)):
            planes = [render_map(raw, patterns, colors, 40) for raw in maps]
            if len(planes) == 2:
                a, b = planes
                # Plane A wins ties. A high-priority B pixel can cover a
                # low-priority A pixel. Index zero is transparent on both.
                mask = bytearray(a.point([0]+[255]*255, 'L').tobytes())
                pixels = b.tobytes()
                for cell in range(40*28):
                    if word(maps[0], cell*2) & 0x8000 or not word(maps[1], cell*2) & 0x8000:
                        continue
                    x, y = cell % 40, cell // 40
                    for row in range(8):
                        start = (y*8+row)*320 + x*8
                        for col in range(start, start+8):
                            if pixels[col]:
                                mask[col] = 0
                image = Image.composite(a, b, Image.frombytes('L', a.size, bytes(mask)))
                path = f'preview/{name}-{i:02d}.png'
                image.save(folder/path)
                item['views'].append([path, f'Frame {i+1:02d} · Combined'])
                item['frameWords'].append(None)
            for plane, image, data in zip('AB', planes, maps):
                path = f'preview/{name}-{i:02d}-{plane}.png'
                image.save(folder/path)
                item['views'].append([path, f'Frame {i+1:02d} · Plane {plane}'])
                item['frameWords'].append([v for v, in struct.iter_unpack('>H', data)])
        yield item

    for name, sprites in cart.tutorial_sprites.items():
        cols = max(s['columns'] for s in sprites)
        rows = max(len(s['cells'])//s['columns'] for s in sprites)
        patterns = cart.sheets[name].pixels(cart.rom)
        if name == 'menu-overlay':
            colors = palette(preview_palette(cart, next(s for s in cart.scenes if s.tiles == 'title')))
            path, note = 'preview/title-a-palette.png', 'Preview with title colors after fade'
        else:
            colors = palette(cart.rom[0x36dea:0x36e6a])
            path, note = 'colors/036dea.png', 'Preview with training colors $036DEA'
        item = dict(name=name, sheet=name, group=name, columns=cols, views=[], frameWords=[],
                    type='Tutorial overlay' if name == 'training-overlay' else 'Title menu sprites',
                    palette=path, paletteNote=note, note='Select a tile to locate its pattern.')
        for i, sprite in enumerate(sprites):
            words = [-1]*(cols*rows)
            for j, value in enumerate(sprite['cells']):
                y, x = divmod(j, sprite['columns'])
                words[y*cols+x] = value
            # One synthetic blank tile pads the preview only.
            data = b''.join(struct.pack('>H', v if v != -1 else len(patterns)//32) for v in words)
            image = render_map(data, patterns+bytes(32), colors, cols)
            path = f'preview/{name}-{i:02d}.png'
            image.save(folder/path)
            label = f'Set {i//15+1} · Frame {i%15+1:02d}' if name == 'menu-overlay' else f'Frame {i+1:02d}'
            item['views'].append([path, label])
            item['frameWords'].append(words)
        yield item
