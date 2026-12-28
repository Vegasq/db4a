"""Byte partition, LCW, editable art, scene DMA and headless boot checks."""
from collections import Counter
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import random
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import assets
import background_art
import lcw
import link_assets
import mission_art
import rom_code
import tutorial_art
from campaign_art import HOUSES, TEMPLATE, territory_planes
from rom_assets import Cartridge, long, scene_memory, word
from tile_art import RAMP, coordinates, palette_bytes, scene_preview, sheet_bytes


def reject(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError(f'{fn.__name__} accepted invalid input')


def codec():
    # Include overlapping, absolute and long copies separately from the ROM.
    for raw, expected in (
            ('8141 7001 80', b'A'*11),
            ('83414243 c30000 80', b'ABC'*3),
            ('825859 ff06000000 80', b'XY'*4),
            ('fe0101ff80', b'\xff'*257)):
        src = bytes.fromhex(raw)
        assert lcw.decode(src, 0, len(expected)) == (expected, len(src))
        reject(lcw.decode, src, 0, len(expected)-1)
        reject(lcw.decode, src, 0, len(expected)+1)
        for n in range(len(src)):
            reject(lcw.decode, src[:n], 0)
    for raw in ('0000', 'c00000', 'fe000000', 'ff00000000', '81410002'):
        reject(lcw.decode, bytes.fromhex(raw), 0)
    for raw in (b'', bytes(range(256))*100, b'Z'*65535, bytes(range(63)), bytes(range(64))):
        encoded = lcw.encode(raw)
        assert lcw.decode(encoded, 0, len(raw)) == (raw, len(encoded))


def compare_guest(path, mode, data, size, *, inputs=None):
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    proc = subprocess.run(['build/test_unit', path, '--'+mode],
                          env=dict(env, DB4A_NATIVE='check'), capture_output=True, timeout=60, input=inputs)
    assert not proc.returncode and b'calls checked, 0 mismatched' in proc.stderr, proc.stderr[-600:]
    assert len(data) == len(proc.stdout) == size, (mode, size, len(data), len(proc.stdout))
    assert data == proc.stdout, (mode, next(i for i, b in enumerate(data) if b != proc.stdout[i]))
    return data


def scenes(path, cart):
    data = b''.join(b''.join(scene_memory(cart, s)) for s in cart.scenes)
    return compare_guest(path, 'scenes', data, 984960)


def startup(path, cart):
    data = cart.sheets['startup'].pixels(cart.rom) + cart.maps['startup'][0].read(cart.rom)
    initial, *sweep = cart.startup_colors()
    data += initial + b''.join(sweep)*3
    return compare_guest(path, 'startup', data, 13856)


def edit_startup(folder, cart, target, temp):
    art = temp/'intro'
    (art/'tiles').mkdir(parents=True)
    (art/'colors').mkdir()
    image = Image.open(folder/'tiles/startup.png')
    assert image.size == (96, 40)
    rng = random.Random(0x1864)
    image.paste(Image.frombytes('P', (96, 32), bytes(rng.randrange(16) for _ in range(96*32))))
    image.save(art/'tiles/startup.png')
    for name, size in [('0018d6', (31, 1)), ('001da4', (16, 4))]:
        colors = Image.new('RGB', size)
        colors.putdata([(34*(i%8), 34*(i//8), 34*((i+3)%8)) for i in range(size[0]*size[1])])
        colors.save(art/f'colors/{name}.png')
    output = temp/'intro.bin'
    assets.rebuild(folder, output, art)
    rebuilt = Cartridge(output.read_bytes())
    assert rebuilt.sheets['startup'].chunks[0].address == len(cart.rom)
    assert rebuilt.sheets['startup'].pixels(rebuilt.rom) == sheet_bytes(cart.sheets['startup'], image)
    assert startup(target, cart) != startup(output, rebuilt)


def zoom(path, cart):
    # $24B0C uses a word add after nibble five in each group of
    # eight. This advances the integer part but skips one fraction.
    field = bytes((i*7 + (i//112)*3 + (i>>4)) & 15 for i in range(112*112))
    data = bytearray()
    for zone in cart.zoom.values():
        for record in zone['frames']:
            step = record['step']
            whole, frac = divmod(step, 65536)
            xs = [i*whole + (i-(i+3)//8)*frac//65536 for i in range(8*record['columns'])]
            for y in range(0, record['rows']*8, 8):
                rows = [((y+i)*step//65536)*112 for i in range(8)]
                for x in range(0, len(xs), 8):
                    for row in rows:
                        for p in range(x, x+8, 2):
                            data.append(field[row+xs[p]]*16 + field[row+xs[p+1]])
        for axis in ('dx', 'dy'):
            delta = sum(frame[axis] for frame in zone['frames'][1:17])
            data.extend(struct.pack('>H', 256-delta))
    return compare_guest(path, 'zoom', data, 1777512)


def interface_memory(cart):
    def pixels(key):
        return cart.sheets[key].pixels(cart.rom)
    data = bytearray()
    for bank in cart.harvester['banks']:
        for phase in range(3):
            for angle in range(256):
                pose = cart.harvester['poses'][phase*8 + ((angle+16) % 256)//32]
                data.append(bank << 5 | pose['flip'] << 3)
                data.extend(bytes.fromhex(pose['body'] + pose['dust']))
    data.extend(pixels('frame-animation'))
    data.extend(pixels('catalog-cursor'))
    data.extend(pixels('catalog-footprints'))
    for mode in range(2):
        for button in cart.controls:
            data.extend(pixels(button['modes'][mode]))
    font = pixels('caption-font')
    for i in [9, 11, 10, 10, 10, 10, *cart.rom[0x42ac8+32:0x42b48]]:
        data.extend(font[32*i:32*(i+1)])
    for key, pieces in cart.pieces.items():
        x = 128 if key == '042b48' else 224
        for p in pieces:
            size = ((p['width']//8-1) << 2) | (p['height']//8-1)
            data.extend(struct.pack('>HBHH', p['y']+192, size, p['attributes'], p['x']+x))
    return data


def interface(path, cart):
    return compare_guest(path, 'interface-art', interface_memory(cart), 13043 + 2304*7,
                         inputs=' '.join(cart.pieces).encode())


def training_memory(cart):
    data = bytearray()
    for key, entry in cart.tutorial.items():
        if entry['sheet'] == key:
            data.extend(cart.sheets[key].pixels(cart.rom))
        for plane in entry['planes']:
            data.extend(b''.join(tutorial_art.plane_frames(cart, plane)))
    for name, frames in cart.tutorial_sprites.items():
        data.extend(cart.sheets[name].pixels(cart.rom))
        for frame in frames:
            p = frame['address']
            for n in range(word(cart.rom, p)+1):
                w, h, y, code, attr, x = struct.unpack_from('>6H', cart.rom, p+2+12*n)
                data.extend(struct.pack('>HBHH', y+128, code >> 8, attr, x+128))
    return data


def training(path, cart):
    return compare_guest(path, 'tutorial-art', training_memory(cart), 831283)


def edit_training(folder, cart, temp):
    art = temp / 'training'
    (art / 'tiles').mkdir(parents=True)
    rng = random.Random(107)
    overrides = {}
    for key, sheet in cart.sheets.items():
        if (key.startswith(('training-', 'catalog-button-')) or
                key in ('menu-overlay', 'caption-font', 'frame-animation', 'catalog-footprints', 'catalog-cursor')):
            with Image.open(folder / 'tiles' / (key+'.png')) as image:
                # Preserve empty slots while increasing compressed size.
                image.putdata([rng.randrange(16) if v else 0 for v in image.tobytes()])
                image.save(art / 'tiles' / (key+'.png'), bits=4)
                overrides[key] = sheet_bytes(sheet, image)
    assert len(overrides) == 17
    target = temp / 'training.bin'
    assets.rebuild(folder, target, art)
    rom = target.read_bytes()
    assert len(rom) > len(cart.rom)
    edited = Cartridge(rom)
    for name, pixels in overrides.items():
        assert edited.sheets[name].pixels(rom) == pixels
    assert training(target, edited) != training_memory(cart)
    assert interface(target, edited) != interface_memory(cart)


def campaign(path, cart):
    data = bytearray()
    for i, name in enumerate(HOUSES):
        portrait = cart.portraits[name]
        data.extend(cart.sheets[portrait['face']['sheet']].pixels(cart.rom))
        table = bytearray(cart.rom[TEMPLATE:TEMPLATE+41*8])
        for part, start, end in [('eyes', 9, 11), ('mouth', 11, 15)]:
            x = 128 + portrait[part]['x']
            y = 208 + portrait[part]['y']
            dx = x - word(table, start*8+6)
            dy = y - word(table, start*8)
            for p in range(start*8, end*8, 8):
                table[p:p+2] = (word(table, p) + dy).to_bytes(2, 'big')
                table[p+6:p+8] = (word(table, p+6) + dx).to_bytes(2, 'big')
        data.extend(table)
        for part in ('eyes', 'mouth'):
            data.extend(cart.sheets[portrait[part]['sheet']].pixels(cart.rom))
        for mission in range(9):
            data.extend(territory_planes(cart, i, mission))
    return compare_guest(path, 'campaign-art', data, 855864)


def mission_memory(cart):
    """Match both cursor transfers, the HUD pair and every loaded grid."""
    rom = cart.rom
    out = bytearray()
    for key in cart.banks:
        out.extend(cart.sheets[key].pixels(rom))
    for slot in cart.sprites[64:107]:
        out.extend(cart.sheets[slot['sheet']].pixels(rom)*2)
        out.append(slot['palette'])
    out.extend(cart.sheets['cursor-001'].pixels(rom))
    for slot in cart.sprites[:31]:
        if (slot['sheet'] or '').startswith('cursor-'):
            addr = slot['source']
            out.extend(rom[addr:addr+256]*2)
    table = bytearray(range(256))
    table[0xb0] = 0x7f
    table[0xc0] = 0xbf
    for record in cart.terrain.values():
        pos, side = record['address'], record['side']
        border = (64-side)//2
        grid = bytearray(4096)
        for j in range(side):
            start = (border+j)*64 + border
            grid[start:start+side] = rom[pos:pos+side]
            pos += side
        out.extend(grid.translate(table))
    return bytes(out)


def mission(path, cart):
    return compare_guest(path, 'mission-art', mission_memory(cart), 176235)


def card_memory(cart):
    rom = cart.rom
    out = bytearray()
    for kind in ('unit', 'building', 'unit'):
        records = {s['id']: c for c in cart.cards.values() for s in c.selectors if s['kind'] == kind}
        for index, card in sorted(records.items()):
            a = card.start
            out.extend(card.pixels(rom).ljust(2920, b'\0'))
            for p in range(a+32, a+200, 2):
                out.extend(((word(rom, p)+0x380) & 0x9fff).to_bytes(2, 'big'))
            out.extend(rom[a:a+32])
    return bytes(out)


def cards(path, cart):
    return compare_guest(path, 'cards', card_memory(cart), 196560)


def battlefield_memory(cart):
    out = bytearray()
    cells = cart.rom[0x4ade8:0x4dae8]
    classes = cart.battlefield['classes']
    for i in range(360):
        out.extend(struct.pack('bb', classes[i], 13 if classes[i%128] == 13 else classes[i]))
        for k in (i, i%128):
            out.extend(cells[32*k:32*k+32])
    for layout in cart.structures.values():
        for first, delay in cart.tiles[str(layout['group'])]['frames']:
            out.append(delay)
            n = layout['width'] * layout['height']
            out.extend(cells[first*32:(first+n)*32])
    for frame in reversed(cart.cycles):
        for key in frame:
            out.extend(cart.sheets[key].pixels(cart.rom))
    return bytes(out)


def battlefield(path, cart):
    return compare_guest(path, 'battlefield', battlefield_memory(cart), 45921 + 720)


def score_memory(cart):
    out = bytearray()
    for i in (1, 2, 0):
        scratch = bytearray(4096)
        for chunk in cart.sheets['score'].chunks:
            scratch[:chunk.decoded] = chunk.read(cart.rom)
            out.extend(scratch)
        out.extend(cart.maps[f'score-backdrop-{i}'][0].read(cart.rom))
    out.extend(cart.sheets['dialog-font'].pixels(cart.rom))
    for name in ('rank', 'next'):
        out.extend(cart.maps['score-'+name][0].read(cart.rom))
    return bytes(out)


def score(path, cart):
    return compare_guest(path, 'score', score_memory(cart), 108032)


def boot(path, temp, tag):
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    env.update(DB4A_NATIVE='1', DB4A_MOUSE='0', DB4A_WIDE='320', DB4A_SKIPINTRO='0',
               DB4A_SHOTS='2200', DB4A_PPM=str(temp / tag))
    result = subprocess.run(['build/db4a', path, '2250'], capture_output=True, env=env,
                            text=True, check=True, timeout=60)
    assert 'frames simulated  : 2250 ' in result.stdout
    assert 'unknown target' not in result.stdout and '[trap]' not in result.stderr, result.stderr[-500:]
    return (temp / f'{tag}.2200.ppm').read_bytes()


def backgrounds(folder, base, temp):
    art = temp / 'background-edit'
    path = art / background_art.SOURCE
    path.parent.mkdir(parents=True)
    shutil.copyfile(folder / background_art.SOURCE, path)
    assert assets.apply_art(base, art) == base
    with Image.open(path) as source:
        image = source.copy()
    image.paste(0, (0, 0, 512, 224))
    image.putpixel((0, 0), 1)
    image.putpixel((1, 0), 17)
    image.save(path)
    reject(assets.apply_art, base, art)
    image.putpixel((1, 0), 16)
    image.save(path)
    reject(assets.apply_art, base, art)
    image.putpixel((1, 0), 0)
    # Four orientations in four banks all reuse one pattern.
    for x, y, index in ((15, 0, 17), (16, 7, 33), (31, 7, 49)):
        image.putpixel((x, y), index)
    image.save(path)
    changed = Cartridge(assets.apply_art(base, art))
    shown, words = scene_preview(changed, changed.scenes[0])
    assert shown.tobytes() == image.tobytes()
    assert [word(words, n) & 0x7fff for n in range(0, 8, 2)] == [1, 0x2801, 0x5001, 0x7801]
    assert len(changed.sheets['house-select'].pixels(changed.rom)) == 64

    # Fill the entire area below the window, then overflow it by one.
    target = temp / 'background.bin'
    rng = random.Random(31)
    for n in range(768):
        x, y = 8*(n%64), 8*(n//64)
        for j in range(64):
            image.putpixel((x+j%8, y+j//8), rng.randrange(1, 16) + 16*(n%4))
        if n == 766:
            image.save(path)
            assets.rebuild(folder, target, art)
            cart = Cartridge(target.read_bytes())
            assert len(cart.sheets['house-select'].chunks) == 6
            assert scene_preview(cart, cart.scenes[0])[0].tobytes() == image.tobytes()
            scenes(target, cart)
    image.save(path)
    reject(assets.apply_art, base, art)

    # Use a distinctive test color to verify a real standalone boot.
    # The moving selection cursor is independent of the background.
    image.paste(1, (0, 0, 512, 224))
    pal = image.getpalette()
    pal[3:6] = [238, 0, 0]
    image.putpalette(pal)
    image.save(path)
    assets.rebuild(folder, target, art)
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    env.update(DB4A_SHOTS='2740', DB4A_PRESS='2400:start', DB4A_WIDE='320', DB4A_TALL='224',
               DB4A_SKIPINTRO='0', DB4A_MOUSE='0', DB4A_PPM=str(temp / 'house'))
    manifest = json.loads((folder/'manifest.json').read_text())
    linked, _ = link_assets.read_data(folder, manifest)
    custom = assets.apply_art(linked, art, link_assets.art_layout(linked, manifest))
    assert list(link_assets.checkpoints(folder, linked, custom)) == [
        prefix+last for prefix, last in link_assets.boot_sums(target.read_bytes())]
    (temp/'assets.c').write_bytes(link_assets.generate(folder, art))
    subprocess.run(['make', '-s', 'link-art-fixture', f'FIXTURE={temp}'],
                   env={k: v for k, v in env.items() if k not in ('MAKEFLAGS', 'MFLAGS')},
                   check=True, stdout=subprocess.PIPE)
    proc = subprocess.run([temp/'game', '2800'], capture_output=True, env=env,
                          check=True, timeout=60)
    assert b'frames simulated  : 2800 ' in proc.stdout and b'invariants        : all clean' in proc.stdout
    with Image.open(temp / 'house.2740.ppm') as screen:
        assert screen.size == (320, 224)
        assert (71312, (238, 0, 0)) in screen.getcolors()
    (art / 'tiles').mkdir()
    shutil.copyfile(folder / 'tiles/house-select.png', art / 'tiles/house-select.png')
    reject(assets.apply_art, base, art)


def art_checks(folder, base, temp):
    art = temp / 'custom'
    for key in ('tiles', 'colors', 'cards'):
        shutil.copytree(folder / key, art / key)
    assert assets.apply_art(base, art) == base
    cart = Cartridge(base)
    sprite = cart.sheets['sprite-027']
    reject(sheet_bytes, sprite, Image.new('RGB', (32, 16)))
    reject(sheet_bytes, sprite, Image.new('P', (32, 16), 16))
    reject(sheet_bytes, sprite, Image.new('P', (32, 8)))
    reject(sheet_bytes, cart.sheets['title'], Image.new('P', (128, 416), 1))
    reject(palette_bytes, Image.new('RGB', (16, 3)))
    stray = art / 'typo.png'
    stray.write_bytes(b'')
    reject(assets.apply_art, base, art)
    stray.unlink()

    # Synthetic title bank forces relocation. A solid second chunk fits
    # in place. Keep the final unused pattern slots blank.
    title = cart.sheets['title']
    im = Image.new('P', (128, 416))
    im.putpalette(RAMP)
    rng = random.Random(45)
    im.putdata([rng.randrange(16) for _ in range(8192)] + [4]*8192 + [0]*(128*416-16384))
    expected = sheet_bytes(title, im)
    im.save(art / 'tiles/title.png', bits=4)
    marker = Image.new('P', (32, 16))
    marker.putpalette(RAMP)
    marker.putdata([(y//8)*4 + x//8 for y in range(16) for x in range(32)])
    marker.save(art / 'tiles/sprite-027.png', bits=4)
    Image.new('RGB', (16, 4), (238, 0, 34)).save(art / 'colors/0a6a10.png')
    custom = temp / 'custom.bin'
    assets.rebuild(folder, custom, art)
    modified = custom.read_bytes()
    assert len(modified) > len(base) and not len(modified) % 2
    assert long(modified, 0x1a4) == len(modified)-1
    assert word(modified, 0x18e) == assets.checksum(modified)
    new = Cartridge(modified)
    assert new.sheets['title'].pixels(modified) == expected
    assert new.sheets['title'].chunks[0].address == len(base)
    assert new.sheets['title'].chunks[1].address == title.chunks[1].address
    assert modified[0xa6a10:0xa6a90] == bytes.fromhex('020e')*64
    assert new.sheets['sprite-027'].pixels(modified) == b''.join(
        bytes([v*17])*32 for v in (0, 4, 1, 5, 2, 6, 3, 7))
    return custom, new


def campaign_edits(folder, base, temp):
    art = temp / 'campaign'
    tiles = art / 'tiles'
    tiles.mkdir(parents=True)
    (art / 'colors').mkdir()
    rng = random.Random(26108)
    for name in HOUSES:
        for part in ('face', 'eyes', 'mouth'):
            key = f'{name}-{part}.png'
            with Image.open(folder / 'tiles' / key) as image:
                image.putdata([rng.randrange(16) for _ in range(image.width * image.height)])
                image.save(tiles / key, bits=4)
    for key in ('territory-09.png', 'shadow-00.png'):
        with Image.open(folder / 'tiles' / key) as im:
            im.putdata([15 - v if v else 0 for v in im.tobytes()])
            im.save(tiles / key, bits=4)
    with Image.open(folder / 'tiles/territory-09.png') as im:
        assert im.height == 88
        im.putpixel((0, 80), 4)
        im.putpixel((8, 80), 6)
        im.save(tiles / 'territory-09.png', bits=4)
    Image.new('RGB', (16, 1), (68, 34, 0)).save(art / 'colors/0a69d0.png')
    Image.new('RGB', (16, 2), (0, 34, 68)).save(art / 'colors/0a2cb6.png')
    output = temp / 'campaign.bin'
    reject(assets.rebuild, folder, output, art, art)
    reject(assets.rebuild, folder, output, art, folder)
    preview = temp / 'preview'
    assets.rebuild(folder, output, art, preview)
    assert sum(p['kind'] == 'm68k' for p in
               json.loads((preview / 'manifest.json').read_text())['parts']) == 209
    for key in ('atreides-0-0', 'harkonnen-4-4', 'ordos-0-3', 'ordos-map-3'):
        path = f'preview/{key}.png'
        assert (preview/path).read_bytes() != (folder/path).read_bytes()
    rom = output.read_bytes()
    for pointer in range(0x25930, 0x25954, 4):
        assert long(rom, pointer) >= len(base)
    assert rom[0xa69d0:0xa69f0] == b'\x00\x24' * 16
    assert rom[0xa2cb6:0xa2cf6] == b'\x04\x20' * 32
    assert rom[0xa2cf6:0xa2d36] == base[0xa2cf6:0xa2d36]
    edited = Cartridge(rom)
    for path in tiles.iterdir():
        sheet = edited.sheets[path.stem]
        with Image.open(path) as im:
            assert sheet_bytes(sheet, im) == sheet.pixels(rom)
    return output, edited


def harvester_edits(folder, cart, temp):
    art = temp / 'harvester'
    shutil.copytree(folder / 'units', art / 'units')
    assert assets.apply_art(cart.rom, art) == cart.rom
    for part, key in cart.harvester['sheets'].items():
        path = art / f'units/harvester-{part}.png'
        with Image.open(path) as image:
            assert image.info['transparency'] == 0
            assert image.size == ((96, 32) if part == 'body' else (48, 16))
            image.putpixel((0, 0), image.getpixel((0, 0)) ^ 15)
            image.save(path, bits=4)
        edited = Cartridge(assets.apply_art(cart.rom, art))
        with Image.open(path) as image:
            assert sheet_bytes(edited.sheets[key], image) == edited.sheets[key].pixels(edited.rom)
        for i, name in enumerate(HOUSES):
            with Image.open(folder / f'preview/harvester-{name}.png') as preview:
                assert preview.size == (384, 144)
                assert mission_art.harvester_image(cart, i).tobytes() == preview.tobytes()
                assert mission_art.harvester_image(edited, i).tobytes() != preview.tobytes()
        (art / 'tiles').mkdir(exist_ok=True)
        raw = art / f'tiles/{key}.png'
        shutil.copyfile(folder / f'tiles/{key}.png', raw)
        reject(assets.apply_art, cart.rom, art)
        raw.unlink()
        path.unlink()


def mission_edits(folder, cart, temp):
    art = temp / 'mission'
    tiles = art / 'tiles'
    tiles.mkdir(parents=True)
    rng = random.Random(0xa41e)
    names = set(cart.banks) | {k for frame in cart.cycles for k in frame}
    names.update(['hud-building-00-concrete', 'hud-unit-09-tank', 'cursor-001', 'mission',
                  'score', 'dialog-font'])
    for name in sorted(names):
        path = f'tiles/{name}.png'
        with Image.open(folder / path) as image:
            # The final rows of some layouts contain blank cells.
            offsets = coordinates(cart.sheets[name])
            next(offsets)
            pixels = bytearray(image.width*image.height)
            for offset in offsets:
                for row in range(8):
                    pos = offset + row*image.width
                    pixels[pos:pos+8] = bytes(rng.randrange(16) for _ in range(8))
            image.putdata(pixels)
            image.save(art / path, bits=4)
    output = temp / 'mission.bin'
    assets.rebuild(folder, output, art)
    rom = output.read_bytes()
    edited = Cartridge(rom)
    for path in tiles.iterdir():
        sheet = edited.sheets[path.stem]
        with Image.open(path) as image:
            assert sheet_bytes(sheet, image) == sheet.pixels(rom)
    for name in ('mission-b460', 'mission-b100', 'mission-a7a0', 'mission-ab00'):
        assert edited.sheets[name].chunks[0].address >= len(cart.rom)
    assert edited.sprites[65]['sheet'] == edited.sprites[83]['sheet'] == 'hud-building-00-concrete'
    return output, edited


def card_edits(folder, cart, temp):
    art = temp/'catalog-art'
    (art/'cards').mkdir(parents=True)
    rng = random.Random(0x8302)
    palette_only = 'unit-09-tank'
    for name, card in cart.cards.items():
        image = card.image(cart.rom)
        if name != palette_only:
            image.putdata([rng.randrange(16) for _ in range(96*56)])
        colors = image.getpalette()
        colors[0:3] = [238, 34, 0]
        image.putpalette(colors)
        image.save(art/f'cards/{name}.png', bits=4)
    output = temp/'cards.bin'
    assets.rebuild(folder, output, art)
    rom = output.read_bytes()
    modified = Cartridge(rom)
    assert len(modified.cards) == len(cart.cards) == 33
    assert len(modified.cards['building-11-starport'].selectors) == 6
    for name, card in modified.cards.items():
        if name == palette_only:
            assert card.start == cart.cards[name].start
        else:
            assert card.start >= len(cart.rom) and not card.start % 2
        assert rom[card.start:card.start+2] == b'\x00\x2e'
        for use in card.selectors:
            assert long(rom, use['pointer']) == card.start
        with Image.open(art / f'cards/{name}.png') as im:
            check = card.image(rom)
            assert check.tobytes() == im.tobytes()
            assert check.convert('RGB').tobytes() == im.convert('RGB').tobytes()
    bad = art/'cards/unit-09-tank.png'
    for im in [Image.new('RGB', (96, 56)), Image.new('P', (96, 56), 18), Image.new('P', (56, 96))]:
        im.save(bad)
        reject(assets.apply_art, cart.rom, art)
    return output, modified


def main(rom, temp):
    base = rom.read_bytes()
    cart = Cartridge(base)
    folder = temp / 'split'
    assets.extract(base, folder)
    index = rom_code.split(cart, json.loads(Path('build/codemap.json').read_text()))
    assert index == (folder / rom_code.INDEX).read_bytes()
    assert rom_code.native_index(index) == Path('build/native_index.c').read_bytes()
    reject(rom_code.native_index, index[:-4])
    manifest = json.loads((folder / 'manifest.json').read_text())
    assert manifest == cart.manifest()
    linked, ranges = link_assets.read_data(folder, manifest)
    assert len(ranges) == 1598 and sum(b-a for a,b,_ in ranges) == 884230
    assert all(a >= b for (_, b, _), (a, _, _) in zip(ranges, ranges[1:]))
    for a, b, _ in ranges:
        assert linked[a:b] == base[a:b]
    assert list(link_assets.checkpoints(folder, linked, linked)) == [
        prefix+last for prefix, last in link_assets.boot_sums(base)]
    parts = list(cart.layout())
    assert len(set(p.path for p in parts)) == len(parts)
    assert sum(p.size for p in parts) == len(base)
    counts = Counter(p.kind for p in parts)
    assert (counts['m68k'], counts['z80'], counts['dispatch'], counts['commands']) == (209, 2, 42, 6)
    assert sum(p.size for p in parts if p.kind == 'm68k') == 142530
    assert {name: len(v) for name, v in cart.callback_tables.items()} == {
        'UNIT': 64, 'TEAM': 15, 'BUILD': 25}
    assert (counts['scenario'], counts['script'], counts['text']) == (27, 4, 6)
    assert len(cart.sheets) == 203 and len(cart.maps) == 25 and len(cart.palettes) == 22
    assert len(cart.color_tables) == 29
    assert [len(rows) for rows in cart.game_names.values()] == [6, 6, 5, 14]
    assert cart.game_names['actions'][1]['name'] == 'Move'
    assert len(cart.zoom) == 10 and all(len(z['frames']) == 21 for z in cart.zoom.values())
    assert len(cart.pieces) == 512 and sum(map(len, cart.pieces.values())) == 1013
    for s in cart.sprites:
        if s['source']:
            p = int(s['record'], 16)
            assert p + s['piece']*12 == (s['descriptor'] & 0xffffff)
            assert cart.pieces[s['record']][s['piece']]['attributes'] == word(base, p+10+12*s['piece'])
    assert len(cart.messages) == 111
    assert counts['driver-range'] == 8 and counts['deltas'] == 17
    assert len(cart.tutorial) == 9
    assert sum(p['frames'] for v in cart.tutorial.values() for p in v['planes']) == 319
    assert [len(v) for v in cart.tutorial_sprites.values()] == [6, 45]
    for raw in (b'', b'\x00\x02\x80', b'\x00\x01\x80', b'\xff\xff\x00',
                b'\x00\x03\x01\x02\x03\xff\xff'):
        reject(lambda b: list(tutorial_art.frames(b)), raw)
    assert len(cart.strips) == 4
    assert all(bool(s['source']) == bool(s['sheet']) for s in cart.sprites)
    assert sum(s['sheet'] is not None for s in cart.sprites) == 283
    assert len(cart.banks) == 36 and sum(len(b['slots']) for b in cart.banks.values()) == 181
    assert len(cart.terrain) == 27
    assert Counter(len(m['scenarios']) for m in cart.terrain.values()) == {0: 3, 1: 21, 2: 3}
    assert cart.terrain['27']['scenarios'] == ['files/SCENA009.INI', 'files/SCENH008.INI']
    catalog = (folder / 'index.html').read_text().split('id="catalog">')[1].split('</script>')[0]
    gallery = json.loads(catalog)
    assert len(gallery['colors']) == len(cart.color_tables)
    for path, info in gallery['colors'].items():
        with Image.open(folder/path) as im:
            assert im.mode == 'RGB' and im.size == (info['width'], info['height'])
    assert all(set(item['swatches']) <= gallery['colors'].keys() for item in gallery['items'])
    sources = {item['name']: item['swatches'] for item in gallery['items']}
    assert sources['house-select'] == ['colors/0a6a10.png']
    assert sources['title-a'] == ['colors/0a6d90.png', 'colors/0a6e10.png']
    assert sources['startup'] == ['colors/001da4.png', 'colors/0018d6.png']
    assert {item['sheet'] for item in gallery['items']} == (
        set(cart.sheets) | {'card-'+k for k in cart.cards})
    assert Counter(len(item['views']) for item in gallery['items']
                   if 'views' in item and 'frameWords' not in item) == {
        5: 9, 27: 20, 4: 96, 3: 2, 1: 39, 6: 4, 44: 1}
    assert sum(len(cart.tiles[str(v['group'])]['frames']) for v in cart.structures.values()) == 129
    assert len(cart.effects) == 24 and len(cart.tiles) == 64
    for item in gallery['items']:
        if 'frameWords' in item:
            assert len(item['views']) == len(item['frameWords'])
            limit = gallery['sheets'][item['sheet']]['tiles']
            for values in item['frameWords']:
                if values is not None:
                    assert not len(values) % item['columns']
                    assert all(v == -1 or (v & 2047) < limit for v in values)
        if 'grids' in item:
            assert item['classes'] == cart.battlefield['classes']
            assert item['classes'].count(8) == item['classes'].count(9) == 20
            assert len(item['patterns']) == 360*16
            assert len(item['counts']) == 922 and min(item['counts']) > 0
            assert len(item['grids']) == len(item['views'])
            for grid in item['grids']:
                assert not len(grid['cells']) % grid['width']
                assert -1 <= min(grid['cells']) <= max(grid['cells']) < 360
        for path, title in item.get('views', []):
            assert title and (folder/path).is_file()
            with Image.open(folder/path) as image:
                assert image.width == 8*item['columns']
                if 'focus' in item:
                    x, y, w, h = item['focus']
                    assert 0 <= x < x+w <= image.width and 0 <= y < y+h <= image.height
        if 'words' in item:
            path = folder / 'preview' / (item['name'] + '.png')
            with Image.open(path) as preview:
                assert preview.width == item['columns']*8
                assert len(item['words'])*64 == preview.width*preview.height
                assert len(preview.convert('RGB').getcolors()) > 1
    assert sum(len(s.chunks) for s in cart.sheets.values()) > len(cart.sheets)
    for part in parts:
        if part.path.endswith('.lcw'):
            stream = (folder / part.path).read_bytes()
            data, end = lcw.decode(stream, 0)
            assert end == len(stream)
            encoded = lcw.encode(data)
            assert lcw.decode(encoded, 0, len(data)) == (data, len(encoded))

    target = temp / 'stock.bin'
    assets.rebuild(folder, target)
    assert target.read_bytes() == base
    assert assets.read_parts(folder) == base
    backgrounds(folder, base, temp)
    edit_startup(folder, cart, target, temp)
    zoom(target, cart)
    training(target, cart)
    interface(target, cart)
    edit_training(folder, cart, temp)
    reject(assets.rebuild, folder, folder / 'unsafe.bin')
    custom, modified = art_checks(folder, base, temp)
    assert scenes(target, cart) != scenes(custom, modified)
    campaign_path, edited = campaign_edits(folder, base, temp)
    assert campaign(target, cart) != campaign(campaign_path, edited)
    harvester_edits(folder, cart, temp)
    mission_path, edited = mission_edits(folder, cart, temp)
    assert mission(target, cart) != mission(mission_path, edited)
    assert battlefield(target, cart) != battlefield(mission_path, edited)
    assert score(target, cart) != score(mission_path, edited)
    assert scenes(target, cart) != scenes(mission_path, edited)
    card_path, edited = card_edits(folder, cart, temp)
    assert cards(target, cart) != cards(card_path, edited)
    frame = boot(rom, temp, 'base')
    assert boot(target, temp, 'rebuilt') == frame
    assert boot(custom, temp, 'edited') != frame
    # A damaged part must fail before a previous good build is replaced.
    (folder / 'files/UNIT.EMC').write_bytes(b'broken')
    reject(assets.rebuild, folder, target)
    reject(link_assets.generate, folder)
    assert target.read_bytes() == base


if __name__ == '__main__':
    codec()
    with TemporaryDirectory(dir='build') as temp, redirect_stdout(StringIO()):
        main(Path(sys.argv[1]), Path(temp))
    print('Exact stock rebuild, 203 sheets, 33 cards, 22 palettes and 7 shorter color tables round-tripped. '
          'Verified 15 scenes, three faces, 30 facial frames and 27 territory maps '
          'plus 36 mission banks, 43 HUD slots, cursors, 27 grids, 360 cells, 129 construction '
          'frames, 63 catalog/Starport loads, 319 tutorial plane updates, 51 overlays and five score planes '
          'in stock and edited builds, plus three title boots, all 512 sprite records '
          'and 2,304 harvester selections, plus a standalone boot with a rebuilt house background.')
