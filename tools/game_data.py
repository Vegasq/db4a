"""Data boundaries established by the campaign and battlefield routines.

The manifest uses byte addresses. A known stride or pointer does not imply
that every field has a known meaning. Preserve untyped words in the parts.
"""
from struct import unpack_from

from rom_assets import long, word


def names(cart):
    """Six 30-byte house records, two initial lists and 14 actions.

    $160B0, $16650 and $130B0 use these four tables. The pointers
    traverse one continuous string pool. Repeated initials are legal.
    """
    rom = cart.rom
    next_name = 0x13004
    groups = {}
    for key, start, count, stride, offset in (
            ('houses', 0x6c752, 6, 30, 0), ('movement', 0x6ce4e, 6, 4, 0),
            ('team-orders', 0x6ce66, 5, 4, 0), ('actions', 0x6cef2, 14, 12, 2)):
        cart.part(start, count*stride, f'game/{key}.bin', 'records')
        first = next_name
        entries = []
        for record in range(start, start+count*stride, stride):
            addr = long(rom, record+offset)
            if addr != next_name:
                raise ValueError(f'unexpected {key} string pointer at {record:#x}')
            end = rom.index(0, addr, 0x130b0)
            entries.append(dict(record=record, name=rom[addr:end].decode('ascii'), address=addr))
            next_name = end+1
        groups[key] = entries
        cart.part(first, next_name-first, f'names/{key}.bin', 'names')
    if next_name != 0x130b0:
        raise ValueError('unexpected end of gameplay names')
    return groups


def menus(cart):
    """$20EE4 menu, $218FE resume handler and $21A6A confirmation.

    Store the menu labels and selectors as opaque bytes. The resume
    table contains 24 campaign entries followed by five special selectors.
    """
    rom = cart.rom
    start = 0x20870
    for group, base, count, size in (('menu-a', 0x87f3c, 18, 16),
                                     ('menu-b', 0x87fd4, 40, 16),
                                     ('resume', 0x8811c, 29, 11)):
        for i in range(count):
            addr = long(rom, base+i*8)
            if addr != start+i*size or rom.index(0, addr, addr+size) != addr+size-1:
                raise ValueError(f'unexpected menu string at {addr:#x}')
            if group == 'resume' and i < 24:
                if unpack_from('>HH', rom, base+i*8+4) != (i%3, 2+i//3):
                    raise ValueError('unexpected campaign selector')
        if long(rom, base+count*8):
            raise ValueError(f'unterminated {group} records')
        cart.part(base, (count+1)*8, f'index/{group}.bin', 'records')
        cart.part(start, count*size, f'names/{group}.bin', 'names')
        start += count*size
    # $20EB6 and $20EC8 refer directly to the question strings.
    if start != 0x20d4f or rom[start:0x20da2].count(0) != 14:
        raise ValueError('unexpected options string list')
    cart.part(start, 0x20da2-start, 'names/options.bin', 'names')
    cart.palettes.add(0x8820c)
    cart.color_tables[0x8828c] = (8, 1)


def zoom(cart):
    """$256AA consumes 17 of 21 records per region. The adjacent
    8-byte series lacks the two signed deltas. Its use remains unknown.
    """
    records = {}
    for region in range(10):
        start = 0x24b8a + region*252
        cart.part(start, 252, f'campaign/zoom-{region:02d}.bin', 'zoom')
        frames = []
        for p in range(start, start+252, 12):
            dx, dy, step, cols, rows = unpack_from('>hhIHH', cart.rom, p)
            if not (0 < step <= 65536 and 0 < cols <= 33 and 0 < rows <= 14):
                raise ValueError(f'invalid region zoom at {p:#x}')
            frames.append(dict(dx=dx, dy=dy, step=step, columns=cols, rows=rows))
        records[str(region)] = dict(address=start, frames=frames)
    return records


def extract(cart):
    rom = cart.rom
    cart.game_names = names(cart)
    menus(cart)
    cart.zoom = zoom(cart)
    # The ending loop at $117BC reads the control stream as bytes.
    # Its terminator precedes two zero bytes before the next routine.
    end = rom.index(0, 0x1192c, 0x11e78)+1
    cart.part(0x1192c, end-0x1192c, 'campaign/credits.bin', 'text-stream')
    cart.part(0x6c6e4, 5*4, 'names/languages.bin', 'names')
    # $127D2 and $127E6 fade indices 1..9 in four 10-entry palettes.
    cart.color_tables[0x6c6f8] = (10, 4)

    # The unit drawing paths use paired frame and flip words, then
    # a walk sequence and the projectile pattern indices.
    for key, start, size in (('walk', 0x6c640, 32), ('octants', 0x6c660, 32),
                             ('angles', 0x6c680, 64), ('gait', 0x6c6c0, 4),
                             ('projectiles', 0x6c6c4, 16*2)):
        cart.part(start, size, f'game/{key}.bin', 'sprite-selection')

    # $19F64 indexes two parallel arrays by a clamped footprint size.
    # $16AE4 multiplies the terrain class by 28 to index the flags.
    cart.part(0x6c806, 33*32, 'game/footprint-samples.bin', 'coordinates')
    cart.part(0x6cc26, 33*4, 'game/footprint-origins.bin', 'coordinates')
    cart.part(0x6ccaa, 15*28, 'game/terrain-classes.bin', 'records')
    cart.part(0x6ce7a, 2*8, 'game/map-bounds.bin', 'coordinates')
    cart.part(0x714a0, 4, 'game/scenario-offsets.bin', 'coordinates')
    for axis, start, tiles in [('x', 0x6cfa4, 0x714c6), ('y', 0x6d0a4, 0x714d6)]:
        cart.part(start, 256, f'game/heading-{axis}.bin', 'coordinates')
        cart.part(tiles, 16, f'game/neighbour-{axis}.bin', 'coordinates')
    # $11638 uses all 256 signed byte pairs. Y is negated by the caller.
    if rom[0x6d0a4:0x6d1a4] != rom[0x6cfe4:0x6d0a4] + rom[0x6cfa4:0x6cfe4]:
        raise ValueError('unexpected displacement axis relation')
