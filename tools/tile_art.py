"""Convert Mega Drive tiles to artist-facing indexed sheets and map previews."""
from PIL import Image
from struct import iter_unpack, pack

# Matches LVL_NORMAL in src/render.c. Zero is transparent to the layer
# behind a pattern. Keep all 16 indices distinct in the authoring sheet.
RAMP = bytes(x*17 for x in range(16) for _ in range(3))


def palette(data):
    return bytes(((w >> shift) & 7) * 34 for w, in iter_unpack('>H', data)
                 for shift in (1, 5, 9))


def palette_bytes(image, rows=4, columns=16):
    if image.size != (columns, rows) or image.mode != 'RGB':
        raise ValueError(f'expected {columns} by {rows} RGB palette swatches')
    def level(x):
        return min(7, (x + 17) // 34)

    out = bytearray()
    for r, g, b in iter_unpack('3B', image.tobytes()):
        out.extend(pack('>H', level(r) << 1 | level(g) << 5 | level(b) << 9))
    return bytes(out)


def coordinates(sheet):
    """Yield the top left byte of each 8x8 pattern in cartridge order."""
    length = sum(c.decoded for c in sheet.chunks)
    tiles = length // 32
    cols = sheet.columns
    rows = (tiles + cols - 1) // cols
    if length % 32 or not tiles or (sheet.column_major and tiles != cols * rows):
        raise ValueError('incomplete pattern or sprite')
    if sheet.cells is not None:
        if (len(sheet.cells) != tiles or len(set(sheet.cells)) != tiles
                or min(sheet.cells) < 0 or sheet.column_major):
            raise ValueError('invalid sheet layout')
        rows = max(sheet.cells)//cols + 1
    yield (8 * cols, 8 * rows)
    for index in range(tiles):
        if sheet.column_major:
            x, y = divmod(index, rows)
        else:
            y, x = divmod(sheet.cells[index] if sheet.cells is not None else index, cols)
        yield y * 64 * cols + 8 * x


def indices(raw):
    return bytes(x for v in raw for x in (v >> 4, v & 15))


def sheet_image(rom, sheet):
    offsets = coordinates(sheet)
    width, height = next(offsets)
    buf = bytearray(width * height)
    pixels = indices(sheet.pixels(rom))
    for i, offset in enumerate(offsets):
        for row in range(8):
            x = offset + row * width
            src = i * 64 + 8 * row
            buf[x:x+8] = pixels[src:src+8]
    image = Image.frombytes('P', (width, height), bytes(buf))
    image.putpalette(RAMP)
    return image


def sheet_bytes(sheet, image):
    offsets = coordinates(sheet)
    size = next(offsets)
    if image.size != size or image.mode != 'P':
        raise ValueError(f'expected {size[0]} by {size[1]} indexed PNG')
    pixels = bytearray(image.tobytes())
    if max(pixels) > 15:
        raise ValueError('pattern indices must be in 0..15')
    out = bytearray()
    for offset in offsets:
        for row in range(8):
            x = offset + row * image.width
            out.extend((pixels[j] << 4) | pixels[j+1] for j in range(x, x+8, 2))
            pixels[x:x+8] = bytes(8)
    if any(pixels):
        raise ValueError('nonzero pixels outside the source tiles')
    return bytes(out)


def render_map(data, patterns, colors, columns):
    """Full map in ROM order. No camera, sprites or live HUD."""
    if len(data) % (2 * columns):
        raise ValueError('map has incomplete rows')
    pix = indices(patterns)
    width, height = columns * 8, len(data) * 4 // columns
    out = bytearray(width * height)
    for i, (attr,) in enumerate(iter_unpack('>H', data)):
        source = (attr & 0x7ff) * 64
        if source + 64 > len(pix):
            raise ValueError(f'missing pattern {source//64} at map cell {i}')
        start = (i // columns) * width * 8 + (i % columns) * 8
        bank = (attr >> 9) & 48
        for row in range(8):
            p = source + (7-row if attr & 0x1000 else row) * 8
            line = pix[p:p+8]
            if attr & 0x800:
                line = line[::-1]
            target = start + width * row
            out[target:target+8] = bytes(bank | x if x else 0 for x in line)
    image = Image.frombytes('P', (width, height), bytes(out))
    image.putpalette(colors)
    return image

def preview_palette(cart, scene):
    """Preview the title after its fade and the menus with inherited colors.

    The isolated DMA comparison in scene_memory uses only the immediate
    loader writes. Menus can change individual palette entries later.
    """
    rom = cart.rom
    if scene.tiles == 'title':
        # $1750A fades the last 48 colors after loading plane A.
        return rom[0xa6d90:0xa6db0] + rom[0xa6e30:0xa6e90]
    if scene.tiles in ('catalog', 'starport'):
        # $80A4 copies the mission palette and $80B6 replaces bank 2.
        return rom[0xa6c90:0xa6cd0] + rom[0xa69d0:0xa69f0] + rom[0xa6cf0:0xa6d10]
    addr = scene.palette or 0xa6b90
    return rom[addr:addr+128]


def scene_preview(cart, scene):
    from rom_assets import scene_memory
    vram, _ = scene_memory(cart, scene)
    words = b''.join(c.read(cart.rom)[:c.transfer] for c in cart.maps[scene.tilemap])
    # $17496 sets width 3 for both title planes (128 cells).
    columns = 128 if scene.tiles == 'title' else 64
    return render_map(words, vram, palette(preview_palette(cart, scene)), columns), words
