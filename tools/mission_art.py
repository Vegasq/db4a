"""Mission sprites, shared HUD pictures and terrain grids.

The address of a compressed source plus a decoded frame offset is not an
LCW stream. Use the destination pattern from each sprite descriptor to
locate the real preload, including after a user edit relocates that stream.
"""
import re

from rom_assets import Chunk, Sheet, long, word


def label(obj):
    slug = re.sub('[^a-z0-9]+', '-', obj['name'].lower()).strip('-')
    return f"{obj['kind']}-{obj['id']:02d}-{slug}"


def objects(cart):
    rom = cart.rom
    result = []
    for kind, table, count in (('unit', 0x6c5b4, 27), ('building', 0x6b94c, 19)):
        cart.part(table, count*4, f'index/{kind}-types.bin', 'pointers')
        for i in range(count):
            addr = long(rom, table+4*i)
            n = long(rom, addr+2)
            name = rom[n:rom.index(0, n)].decode('ascii').strip()
            item = dict(kind=kind, id=i, record=addr, name=name, icon=word(rom, addr+0x14))
            if kind == 'unit':
                item['base'] = word(rom, addr+0x46)
                item['mode'] = word(rom, addr+0x4c)
                if i in (9, 10):
                    # The first piece has sprite priority and varies with
                    # the inner (turret) octant of each descriptor table.
                    item['turret'] = item['base']
                    item['hull'] = word(rom, addr+0x48)
            result.append(item)
    cart.objects = result


def icons(cart):
    # $98DC and $9942 use the same image in two sprite slots. $8276
    # and $8FE8 use type indices, including negative control indices.
    rom = cart.rom
    names = {}
    for obj in cart.objects:
        names.setdefault(obj['icon'], label(obj))
    seen = {}
    for slot in cart.sprites[64:107]:
        addr = slot['source']
        i = slot['index']
        if addr not in seen:
            key = 'hud-' + names.get(i, f'icon-{i:03d}')
            cart.raw(key, addr, 384, 4, True)
            seen[addr] = key
        slot.update(sheet=seen[addr], palette={0xfe: 1, 0xff: 3}[slot['descriptor'] >> 24])
    for i in range(5):
        addr = long(rom, 0x70c9c + 4*(28+i))
        if not addr == long(rom, 0x70c88 + 4*(4-i)) == long(rom, 0x6e824 + 4*(4-i)):
            raise ValueError('unexpected catalog button pointer')
        key = f'hud-button-{i+1}'
        cart.raw(key, addr, 384, 4, True)
        seen[addr] = key
    cart.buttons = {}
    for kind, table, count in (('building', 0x6e838, 19), ('unit', 0x70c9c, 33)):
        cart.part(table-20, (count+5)*4, f'index/{kind}-icons.bin', 'pointers')
        cart.buttons[kind] = {str(i): seen.get(long(rom, table+4*i)) for i in range(-5, count)}
    for obj in cart.objects:
        if obj['icon']:
            key = cart.sprites[obj['icon']]['sheet']
            button = cart.buttons[obj['kind']][str(obj['id'])]
            if button and button != key:
                raise ValueError(f'icon mismatch for {label(obj)}')


def frames(count, slots, address):
    """The artist sees frames in a row, with each sprite in column order."""
    if address == 0xa4b0:
        return 11, list(range(11))  # two 4x1 and one 3x1
    if address == 0xa568:
        return 3, [0, 3, 1, 4, 2]  # one 2x2 and one 1x1
    codes = {slot['size'] for slot in slots}
    if address == 0xa4a8:
        codes = {15}  # fourth frigate frame in the separate $A6F4 table
    if len(codes) != 1:
        raise ValueError(f'unrecognized bank layout at {address:#x}')
    code, = codes
    width, height = (code >> 2) + 1, (code & 3) + 1
    total, extra = divmod(count, width*height)
    if extra or any(slot['offset'] % (width*height) for slot in slots):
        raise ValueError(f'partial frame at {address:#x}')
    cols = width * total
    return cols, [frame*width + col + row*cols for frame in range(total)
                  for col in range(width) for row in range(height)]


def banks(cart):
    rom = cart.rom
    cart.banks = {}
    cart.part(0xa488, 36*8+4, 'index/mission-banks.bin', 'descriptors')
    if long(rom, 0xa5a8):
        raise ValueError('missing preload terminator')
    for p in range(0xa488, 0xa5a8, 8):
        dest = word(rom, p)
        size = word(rom, p+2)*2
        src = long(rom, p+4)
        key = f'mission-{dest:04x}'
        if src & 0x80000000:
            src &= 0xffffff
            cart.part(src, size, f'patterns/{key}.bin', 'patterns')
            chunk = Chunk(src, size, size, size, False)
        else:
            chunk = cart.compressed(src, size, p+4, 'patterns')
        if chunk.decoded != size or (dest | size) % 32:
            raise ValueError(f'invalid pattern bank at {p:#x}')
        slots = []
        for s in cart.sprites:
            a = s['descriptor'] & 0xffffff
            if not s['source'] or s['source'] >> 31 or 64 <= s['index'] <= 106:
                continue
            attr = word(rom, a+10)
            tile = (attr & 0x7ff) * 32
            if not dest <= tile < dest+size:
                continue
            code = rom[a+8]
            length = ((code >> 2)+1) * ((code & 3)+1) * 32
            if s['sheet'] or code > 15 or tile+length > dest+size:
                raise ValueError(f'invalid sprite at {a:#x}')
            s.update(sheet=key, offset=(tile-dest)//32, size=code, attributes=attr)
            slots.append(s)
        cols, cells = frames(size//32, slots, p)
        cart.sheets[key] = Sheet(cols, False, [chunk], cells)
        cart.banks[key] = dict(destination=dest, slots=[s['index'] for s in slots])
    cart.part(0xa6f4, 16, 'index/frigate.bin', 'pointers')
    cart.frigate = [cart.sprites[i]['sheet'] for i in (298, 299, 300)] + ['mission-7fc0']
    for i, key in enumerate(cart.frigate):
        if cart.sheets[key].chunks[0].address != long(rom, 0xa6f4+4*i):
            raise ValueError('unrecognized frigate frame')
    # $2EBF4..$2EC6C select combined hull/turret descriptors, separately
    # for each tank type and firing state, for all 64 direction pairs.
    cart.tanks = {'tank': 0x2ec72, 'siege-tank': 0x2f2f2,
                  'tank-firing': 0x2f972, 'siege-tank-firing': 0x2fff2}
    for key, start in cart.tanks.items():
        cart.part(start, 26*64, f'index/{key}.bin', 'sprites')


def pointers(cart):
    # $4B34 selects two 256-byte cursor DMA slots. The 4x4 cursor
    # occupies both halves. Smaller graphics end before their descriptors.
    sources = {}
    for s in cart.sprites:
        if not s['source'] or s['sheet']:
            continue
        a = s['source']
        if s['index'] > 30 or a >> 24:
            raise ValueError(f'unexpected remaining sprite {a:#x}')
        code = cart.rom[(s['descriptor'] & 0xffffff) + 8]
        width, height = (code >> 2)+1, (code & 3)+1
        if a not in sources:
            name = ('sprite-' if s['index'] == 7 else 'cursor-') + f"{s['index']:03d}"
            cart.raw(name, a, width*height*32, width, True)
            sources[a] = name
        s['sheet'] = sources[a]


def terrain(cart):
    # The 27 scenarios do not use 27 different grids. Parse the actual
    # map selection after the scenario's length-prefixed and scalar fields.
    rom = cart.rom
    cart.terrain = {}
    cart.part(0x1b276, 27*4, 'index/terrain.bin', 'pointers')
    for i in range(1, 28):
        src = long(rom, 0x1b276+4*(i-1))
        side = 32 if src >> 31 else 64
        addr = src & 0xffffff
        path = f'terrain/{i:02d}.bin'
        cart.part(addr, side**2, path, 'terrain')
        cart.terrain[str(i)] = dict(path=path, address=addr, side=side, scenarios=[])
    for part in cart.parts.values():
        if part.kind != 'scenario':
            continue
        pos = part.start
        for i in range(9):
            if word(rom, pos) != i:
                raise ValueError(f'unexpected header for {part.path}')
            pos += 4 + (word(rom, pos+2) if i < 3 else 0)
        while word(rom, pos) in (0x142, 0x146):
            pos += 4 + word(rom, pos+2)*2
        if pos+4 > part.start+part.size or word(rom, pos) != 0x153:
            raise ValueError(f'no map selector in {part.path}')
        cart.terrain[str(word(rom, pos+2))]['scenarios'].append(part.path)


def mission(cart):
    objects(cart)
    icons(cart)
    banks(cart)
    pointers(cart)
    terrain(cart)


def harvester(cart):
    """Join $123BC body octants to $9678 harvesting effects."""
    rom = cart.rom
    base = cart.objects[16]['base']
    sheets = dict(body=cart.sprites[base]['sheet'], dust=cart.sprites[223]['sheet'])
    poses = []
    for phase in range(3):
        for direction in range(8):
            p = 0x6c660 + 4*direction
            body = cart.sprites[base+word(rom, p)]
            dust = long(rom, 0x641e6 + phase*32 + direction*4)
            pose = dict(body=body['record'], flip=word(rom, p+2), dust=f'{dust:06x}')
            for part, size in [('body', 32), ('dust', 16)]:
                piece, = cart.pieces[pose[part]]
                offset = piece['attributes']*32 - cart.banks[sheets[part]]['destination']
                frame, extra = divmod(offset, size*size//2)
                if (piece['width'], piece['height']) != (size, size) or extra or frame not in range(3):
                    raise ValueError(f'invalid harvester {part} frame')
                pose[part+'_frame'] = frame
            poses.append(pose)
    return dict(sheets=sheets, poses=poses, banks=[word(rom, 0x9584+2*i) >> 13 for i in range(3)])


def harvester_image(cart, house):
    """Eight directions across, three phases down. Index zero is transparent."""
    from PIL import Image
    from tile_art import palette, sheet_image

    data = cart.harvester
    images = {part: sheet_image(cart.rom, cart.sheets[key]) for part, key in data['sheets'].items()}
    result = Image.new('P', (8*48, 3*48))
    result.putpalette(palette(cart.rom[0xa6c90:0xa6d10]))
    for i, pose in enumerate(data['poses']):
        for part in ('dust', 'body'):
            piece, = cart.pieces[pose[part]]
            size = piece['width']
            x = pose[part+'_frame'] * size
            frame = images[part].crop((x, 0, x+size, size))
            if part == 'body':
                if pose['flip'] & 1:
                    frame = frame.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
                if pose['flip'] & 2:
                    frame = frame.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
                bank = data['banks'][house] * 16
                frame = frame.point([0] + [bank + (v & 15) for v in range(1, 256)])
            where = (i%8*48 + 24 + piece['x'], i//8*48 + 24 + piece['y'])
            result.paste(frame, where, frame.point([0]+[255]*255, 'L'))
    return result


def tank_image(cart, name, bank):
    """Compose all 64 heading combinations from the live piece attributes."""
    from struct import unpack_from
    from PIL import Image
    from tile_art import palette, sheet_image

    rom = cart.rom
    start = cart.tanks[name]
    obj = cart.objects[10 if name.startswith('siege-') else 9]
    layers = []
    for part in ('hull', 'turret'):
        key = cart.sprites[obj[part]]['sheet']
        layers.append((cart.banks[key]['destination']//32, sheet_image(rom, cart.sheets[key])))
    result = Image.new('P', (256, 256))
    for i in range(64):
        a = start + i*26
        if word(rom, a) != 1:
            raise ValueError('expected two tank pieces')
        for j, (first, image) in enumerate(layers):
            width, height, dy, shape, attr, dx = unpack_from('>HHhHHh', rom, a + 14 - 12*j)
            index, extra = divmod((attr & 2047) - first, 9)
            if (width, height, shape) != (24, 24, 0xa00) or extra or index not in range(3):
                raise ValueError(f'unrecognized tank piece at {a:#x}')
            frame = image.crop((index*24, 0, (index+1)*24, 24))
            if attr & 0x800:
                frame = frame.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            if attr & 0x1000:
                frame = frame.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
            where = (i%8*32 + 16 + dx, i//8*32 + 16 + dy)
            result.paste(frame, where, frame.convert('L').point(lambda v: 255 if v else 0))
    colors = 0xa6c90 + bank*32
    result.putpalette(palette(rom[colors:colors+32]))
    return result


def usages(cart):
    """Index the type records and actual sprite slots which share a sheet."""
    uses = {key: [] for key in cart.sheets}
    for obj in cart.objects:
        name = label(obj)
        if obj['icon']:
            uses[cart.sprites[obj['icon']]['sheet']].append(name)
        if 'base' in obj:
            for key in (('turret', 'hull') if 'hull' in obj else ('base',)):
                uses[cart.sprites[obj[key]]['sheet']].append(f'{name}-{key}')
    for i, key in enumerate(cart.frigate):
        uses[key].append(f'frigate-frame-{i+1}')
    for key in uses:
        ids = [str(s['index']) for s in cart.sprites if s['sheet'] == key]
        if ids:
            uses[key].append('sprite ' + ', '.join(ids))
    return uses
