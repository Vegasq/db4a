#!/usr/bin/env python3
"""Split or rebuild the local European db4a cartridge and import optional art."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
from tempfile import NamedTemporaryFile

from PIL import Image

import campaign_art
import background_art
import battlefield
import catalog_art
import lcw
import mission_art
import rom_code
import tutorial_art
from rom_assets import BASE_SHA256, BOOT_SUMS, RUNTIME_COPIES, Cartridge, boot_sums
from tile_art import (palette, palette_bytes, preview_palette, render_map, scene_preview,
                      sheet_bytes, sheet_image)


def write_file(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=path.parent, delete=False) as temp:
        temp.write(data)
    Path(temp.name).replace(path)


def save_png(path, image, **kwargs):
    path.parent.mkdir(parents=True, exist_ok=True)
    image.save(path, **kwargs)


def campaign_views(cart, folder):
    result = {}
    for i, name in enumerate(campaign_art.HOUSES):
        info = cart.portraits[name]
        for part in ('face', 'eyes', 'mouth'):
            current = info[part]
            key = current['sheet']
            addr = info['colors']
            views = []
            for frame in range(5):
                eyes = 0 if part == 'mouth' else frame
                mouth = 0 if part == 'eyes' else frame
                path = f'preview/{name}-{eyes}-{mouth}.png'
                save_png(folder/path, campaign_art.portrait_image(cart, name, eyes, mouth))
                views.append([path, f'Eyes {eyes+1} · Mouth {mouth+1}'])
            result[key] = dict(type='Briefing portrait', views=views, columns=18,
                               palette=f'colors/{addr:06x}.png', paletteNote=f'Banks 2 and 3 · ${addr:06X}',
                               focus=[current[k] for k in ('x', 'y', 'width', 'height')],
                               note='Static preview with original sprite offsets')
    maps = []
    for i, name in enumerate(campaign_art.HOUSES):
        for mission in range(9):
            path = f'preview/{name}-map-{mission+1}.png'
            save_png(folder/path, campaign_art.map_image(cart, i, mission))
            maps.append([path, f'{name.title()} · Mission {mission+1}'])
    for part in cart.territories:
        cells = part['destinations']
        left = min(k % 33 for k in cells)
        top = min(k // 33 for k in cells)
        name = part['sheet']
        note = 'Static map with all ten regions visible'
        if name == 'territory-09':
            note += ' · Last sheet row holds two covered tiles'
        result[name] = dict(type='Campaign shadow' if part['shadow'] else 'Campaign territory',
                            views=maps, columns=33, note=note,
                            focus=[left*8, top*8, cart.sheets[name].columns*8, part['height']*8])
    return result


def mission_views(cart, folder):
    """Show all four mission banks when the caller can vary the palette."""
    result = {}
    colors = 'colors/0a6c90.png'
    views = []
    for house, name in enumerate(campaign_art.HOUSES):
        path = f'preview/harvester-{name}.png'
        save_png(folder/path, mission_art.harvester_image(cart, house))
        views.append([path, name.title()])
    for part, key in cart.harvester['sheets'].items():
        result[key] = dict(type='Harvester ' + part, columns=48, views=views, group='harvester',
                           palette=colors, paletteNote='Mission colors',
                           note='Three harvesting phases · Clockwise from north')
    for i, key in [(9, 'tank'), (10, 'siege-tank')]:
        views = []
        for state in ('', '-firing'):
            for house, name in enumerate(campaign_art.HOUSES):
                bank = int.from_bytes(cart.rom[0x2ec56+2*house:0x2ec58+2*house], 'big') >> 13
                path = f'preview/{key}{state}-{name}.png'
                save_png(folder/path, mission_art.tank_image(cart, key+state, bank))
                views.append([path, name.title() + (' · Firing' if state else ' · Normal')])
        for part in ('hull', 'turret'):
            sheet = cart.sprites[cart.objects[i][part]]['sheet']
            result[sheet] = dict(type=key.replace('-', ' ').title() + ' ' + part, columns=32,
                                 views=views, group='tank', palette=colors, paletteNote='Mission colors',
                                 note='Rows show hull direction · Columns show turret direction')
    for key, sheet in cart.sheets.items():
        if key in result or not key.startswith(('mission-', 'hud-', 'sprite-', 'cursor-')):
            continue
        kind = {'mission': 'Mission sprite', 'hud': 'HUD icon', 'sprite': 'Sprite',
                'cursor': 'Cursor'}[key.split('-')[0]]
        banks = sorted({slot['palette'] for slot in cart.sprites
                        if slot['sheet'] == key and 'palette' in slot})
        image = sheet_image(cart.rom, sheet)
        views = []
        for bank in banks or range(4):
            a = 0xa6c90 + bank*32
            image.putpalette(palette(cart.rom[a:a+32]))
            path = f'preview/{key}-bank{bank}.png'
            save_png(folder/path, image)
            views.append([path, f'Mission bank {bank}'])
        result[key] = dict(type=kind, views=views, group='hud' if banks else 'sprite',
                           columns=sheet.columns, palette=colors, paletteNote='Mission colors',
                           note='HUD sprite palette' if banks else 'Preview palette · In-game colors vary by use')
    return result


def startup_view(cart, folder):
    # Each of the 48 visible patterns occurs exactly once. Crop to
    # this rectangle but keep the original tile IDs for the locator.
    plane = cart.maps['startup'][0].read(cart.rom)
    data = b''.join(plane[y*128+28:y*128+52] for y in range(12, 16))
    patterns = cart.sheets['startup'].pixels(cart.rom)
    views = []
    for i, colors in enumerate(cart.startup_colors()):
        path = f'preview/startup-{i:02d}.png'
        save_png(folder/path, render_map(data, patterns, palette(colors), 12))
        views.append([path, f'Color step {i} of 21' if i else 'Initial palette'])
    return dict(name='startup', sheet='startup', type='Startup · Color cycle',
                group='startup', views=views, columns=12, palette='colors/0018d6.png',
                paletteNote='31 rotating swatches · Initial colors in colors/001da4.png',
                frameWords=[[v for v, in struct.iter_unpack('>H', data)]]*len(views))


def color_catalog(cart, items):
    """Resolve editable sources separately from composite preview palettes."""
    names = {
        0x18d6: 'Startup cycle', 0x1da4: 'Startup', 0x41f4e: 'Tutorial animation',
        0x6c6f8: 'Campaign ending fades', 0x8820c: 'Options', 0x8828c: 'Confirmation',
        0xa2d76: 'Territory map', 0xa2df6: 'Final territory map', 0xa5d06: 'Score',
        0xa69d0: 'Catalog and Starport', 0xa6a10: 'House selection', 0xa6a90: 'Defeat',
        0xa6b10: 'Victory', 0xa6b90: 'Resume and shared screens', 0xa6c90: 'Mission',
        0xa6d10: 'Campaign ending', 0xa6d90: 'Title base', 0xa6e10: 'Title fade',
        0xa6e90: 'Title sequence'
    }
    for house, info in cart.portraits.items():
        names[info['colors']] = house.title() + ' portrait'
    for entry in cart.tutorial.values():
        names[entry['palette']] = entry['sheet'].replace('-', ' ').title()
    colors = {}
    for addr, (width, height) in sorted(cart.color_tables.items()):
        colors[f'colors/{addr:06x}.png'] = dict(label=names[addr], width=width, height=height)
    # Resolve via preview paths. The same view can appear under many
    # different sheets, including portrait frames and mission sprites.
    sources = {f'preview/{s.name}-palette.png': [s.palette or 0xa6b90] for s in cart.scenes}
    for name in ('title-a', 'title-b'):
        sources[f'preview/{name}-palette.png'] = [0xa6d90, 0xa6e10]
    for name in ('catalog', 'starport'):
        sources[f'preview/{name}-palette.png'] = [0xa6c90, 0xa69d0]
    for item in items:
        path = item.get('palette')
        if item['sheet'] == 'startup':
            refs = [0x1da4, 0x18d6]
        elif item['type'] in ('Campaign shadow', 'Campaign territory'):
            refs = [0xa2d76, 0xa2df6]
        elif item['sheet'] == 'ending-font':
            refs = [0x6c6f8]
        elif path in colors:
            item['swatches'] = [path]
            continue
        else:
            refs = sources.get(path, [])
        item['swatches'] = [f'colors/{a:06x}.png' for a in refs]
    return colors


def gallery(cart, folder):
    """Make a browsable file:// catalog without a server or remote assets."""
    sheets, items = {}, []
    usage = mission_art.usages(cart)
    for name, sheet in cart.sheets.items():
        uses = [s.name for s in cart.scenes if name in (s.tiles, s.extra)]
        sheets[name] = dict(tiles=sum(c.decoded//32 for c in sheet.chunks),
                            columns=sheet.columns, uses=uses + usage[name],
                            scale=3 if sheet.columns > 4 else 8,
                            layout='assembled' if sheet.cells is not None else
                                   'column order' if sheet.column_major else 'row order',
                            location=f'${sheet.chunks[0].address:06X}')
        if sheet.cells is not None:
            sheets[name]['cells'] = sheet.cells
    for i, scene in enumerate(cart.scenes):
        item = dict(name=scene.name, sheet=scene.tiles, type=f'Scene {i:02d}')
        if scene.tilemap:
            image, words = scene_preview(cart, scene)
            save_png(folder / f'preview/{scene.name}.png', image)
            if scene.name == 'house-select':
                save_png(folder / background_art.SOURCE, image)
                item['background'] = background_art.SOURCE
            item.update(words=[v for v, in struct.iter_unpack('>H', words)],
                        columns=image.width//8, plane=scene.plane.upper())
        if scene.name == 'mission':
            item.update(battlefield.battlefield_view(cart, folder))
            item['type'] = 'Battlefield · Terrain and buildings'
        note = f'Colors ${scene.palette or 0xa6b90:06X}'
        if scene.tiles == 'title':
            note = 'Base $0A6D90 with $0A6E10 after the fade'
        elif scene.tiles in ('catalog', 'starport'):
            note = 'Mission $0A6C90 with strip $0A69D0'
        elif not scene.palette:
            note = 'Preview uses the shared $0A6B90 palette'
        swatches = f'preview/{scene.name}-palette.png'
        image = Image.frombytes('RGB', (16, 4), palette(preview_palette(cart, scene)))
        save_png(folder / swatches, image)
        item.update(palette=swatches, paletteNote=note)
        items.append(item)
    items.append(startup_view(cart, folder))
    sheets['startup']['uses'].append('startup')
    views = campaign_views(cart, folder)
    views.update(mission_views(cart, folder))
    for part, key in cart.harvester['sheets'].items():
        sheets[key]['path'] = f'units/harvester-{part}.png'
    for name in ('catalog-cursor', 'catalog-footprints', 'caption-font', 'frame-animation',
                 *(f'catalog-button-{i}' for i in range(4))):
        sheet = cart.sheets[name]
        image = sheet_image(cart.rom, sheet)
        if name.startswith('catalog-'):
            pal = preview_palette(cart, next(s for s in cart.scenes if s.tiles == 'catalog'))
            path = 'preview/catalog-palette.png'
            use = 'Construction controls'
        elif name == 'caption-font':
            pal = cart.rom[0x36dea:0x36e6a]
            path = 'colors/036dea.png'
            use = 'Tutorial captions and dialogs'
        else:
            pal = cart.rom[0xa6c90:0xa6d10]
            path = 'colors/0a6c90.png'
            use = 'Eight gameplay frames'
        options = []
        for bank in range(4):
            image.putpalette(palette(pal[32*bank:32*bank+32]))
            picture = f'preview/{name}-bank{bank}.png'
            save_png(folder/picture, image)
            options.append([picture, f'Palette bank {bank}'])
        note = ('Pulsing replaces nonzero byte pairs with the flashing color.'
                if name == 'catalog-cursor' else 'Select a palette bank to preview the indices.')
        views[name] = dict(type=use, columns=sheet.columns, views=options, group='controls',
                           palette=path, paletteNote=use, note=note)
    for key in (k for k in cart.maps if k.startswith('score-')):
        data = cart.maps[key][0].read(cart.rom)
        patterns = cart.sheets['score'].pixels(cart.rom)
        image = render_map(data, patterns, palette(cart.rom[0xa5d06:0xa5d86]), 64)
        save_png(folder / f'preview/{key}.png', image)
        sheets['score']['uses'].append(key)
        items.append(dict(name=key, sheet='score', type='Mission results', columns=64,
                          words=[v for v, in struct.iter_unpack('>H', data)],
                          plane='B' if 'backdrop' in key else 'A',
                          palette='colors/0a5d06.png', paletteNote='Score colors $0A5D06'))
    for item in tutorial_art.views(cart, folder):
        sheets[item['sheet']]['uses'].append(item['name'])
        items.append(item)
    for key in sorted(sheets):
        if not any(item['sheet'] == key for item in items):
            kind = 'Sprite DMA' if key.startswith('sprite-') else 'Pattern bank'
            items.append(dict(name=key, sheet=key, **views.get(key, dict(type=kind))))
    for name, card in cart.cards.items():
        key = 'card-' + name
        path = f'cards/{name}.png'
        image = card.image(cart.rom)
        save_png(folder/path, image, bits=4)
        swatches = f'preview/{key}-palette.png'
        save_png(folder/swatches, Image.frombytes('RGB', (16, 1), bytes(image.getpalette())))
        sheets[key] = dict(tiles=card.chunk.decoded//32, uses=[s['label'] for s in card.selectors],
                           columns=12, scale=5, layout='12 × 7 cells', location=f'${card.start:06X}',
                           path=path)
        items.append(dict(name=key, sheet=key, type='Catalog picture', palette=swatches,
                          paletteNote='16 colors embedded in the indexed PNG'))
    template = Path(__file__).with_name('asset_gallery.html').read_text()
    colors = color_catalog(cart, items)
    data = json.dumps(dict(sheets=sheets, items=items, colors=colors), separators=(',', ':'))
    write_file(folder / 'index.html', template.replace('__CATALOG__', data).encode())


def artwork(cart, folder):
    rom = cart.rom
    for key, sheet in cart.sheets.items():
        save_png(folder / f'tiles/{key}.png', sheet_image(rom, sheet), bits=4)
    for part, key in cart.harvester['sheets'].items():
        image = sheet_image(rom, cart.sheets[key])
        a = 0xa6c90 + (32*cart.harvester['banks'][1] if part == 'body' else 0)
        image.putpalette(palette(rom[a:a+32]))
        save_png(folder / f'units/harvester-{part}.png', image, bits=4, transparency=0)
    for a, (width, rows) in sorted(cart.color_tables.items()):
        image = Image.frombytes('RGB', (width, rows), palette(rom[a:a+width*rows*2]))
        save_png(folder / f'colors/{a:06x}.png', image)
    gallery(cart, folder)


def extract(rom, folder, codemap=Path('build/codemap.json')):
    if sha256(rom).hexdigest() != BASE_SHA256:
        raise ValueError('expected the unmodified European ROM')
    cart = Cartridge(rom)
    index = rom_code.split(cart, json.loads(codemap.read_text()))
    manifest = cart.manifest()
    write_file(folder / rom_code.INDEX, index)
    write_file(folder / BOOT_SUMS, b''.join(struct.pack('>HH', *pair) for pair in boot_sums(rom)))
    for path, (start, size) in RUNTIME_COPIES.items():
        write_file(folder / path, rom[start:start+size])
    for part in cart.layout():
        write_file(folder / part.path, rom[part.start:part.start+part.size])
    artwork(cart, folder)
    for key, chunks in cart.maps.items():
        write_file(folder / f'decoded/{key}.map', b''.join(c.read(rom) for c in chunks))
    write_file(folder / 'manifest.json', (json.dumps(manifest, indent=2)+'\n').encode())
    sizes = Counter()
    for part in cart.layout():
        sizes[part.kind] += part.size
    print(f'{len(cart.scenes)} scenes, {len(cart.sheets)} editable sheets, {len(cart.cards)} cards, '
          f'{len(cart.maps)} map lists, {len(cart.palettes)} full palettes, '
          f'{len(cart.color_tables)-len(cart.palettes)} shorter color tables')
    print(f'{len(rom)} bytes partitioned, {sizes["m68k"]} mapped 68000 bytes, '
          f'{sizes["retained"]} bytes retained as opaque ranges')
    print(f'Art catalog: {folder / "index.html"}')


def read_parts(folder):
    """Reconstruct the complete stock byte stream without reading the input ROM."""
    manifest = json.loads((folder / 'manifest.json').read_text())
    if manifest['version'] != 1 or manifest['sha256'] != BASE_SHA256:
        raise ValueError('wrong cartridge manifest')
    buf = bytearray()
    for part in manifest['parts']:
        path = folder / part['path']
        if not path.resolve().is_relative_to(folder.resolve()):
            raise ValueError(f'part outside asset directory: {path}')
        if part['start'] != len(buf):
            raise ValueError(f'gap or overlap before {path}')
        payload = path.read_bytes()
        if len(payload) != part['size'] or sha256(payload).hexdigest() != part['sha256']:
            raise ValueError(f'modified part {path}. Use the art directory for overrides')
        buf.extend(payload)
    if sha256(buf).hexdigest() != BASE_SHA256:
        raise ValueError('rebuilt image differs from stock')
    return bytes(buf)


def replace_chunk(rom, chunk, data):
    """Only a compressed bank with a known descriptor can grow.

    For a longer replacement, keep the original bytes where they are and
    point the descriptor at a new even-aligned stream. Nothing else moves.
    """
    if len(data) != chunk.decoded:
        raise ValueError('replacement pattern count changed')
    addr = chunk.address
    if chunk.packed:
        encoded = lcw.encode(data)
        if lcw.decode(encoded, 0, len(data)) != (data, len(encoded)):
            raise ValueError('LCW encoder failed to round trip')
        if len(encoded) > chunk.stored:
            if chunk.pointer is None:
                raise ValueError(f'fixed LCW span at {addr:#x} exceeds {chunk.stored} bytes')
            addr = len(rom)
            struct.pack_into('>I', rom, chunk.pointer, addr)
            rom.extend(encoded)
            if len(rom) & 1:
                rom.append(0)
            return
        data = encoded
    rom[addr:addr+len(data)] = data


def checksum(rom):
    return sum(w for w, in struct.iter_unpack('>H', memoryview(rom)[0x200:])) & 0xffff


def apply_art(base, art, cart=None):
    """Accept only known overrides. Ignore unrelated file types."""
    if not art.is_dir():
        raise ValueError(f'no such art directory: {art}')
    if cart is None:
        cart = Cartridge(base)
    rom = bytearray(base)
    sheets = {f'tiles/{k}.png': v for k, v in cart.sheets.items()}
    for part, key in cart.harvester['sheets'].items():
        alias, raw = f'units/harvester-{part}.png', f'tiles/{key}.png'
        if (art / alias).is_file() and (art / raw).is_file():
            raise ValueError(f'choose either {alias} or {raw}')
        sheets[alias] = cart.sheets[key]
    cards = {f'cards/{k}.png': v for k, v in cart.cards.items()}
    colors = {f'colors/{a:06x}.png': a for a in cart.color_tables}
    if (art / background_art.SOURCE).is_file():
        for other in background_art.CONFLICTS:
            if (art / other).is_file():
                raise ValueError(f'choose either {background_art.SOURCE} or {other}')
    for path in sorted(art.rglob('*')):
        if path.suffix.lower() != '.png' or not path.is_file():
            continue
        key = path.relative_to(art).as_posix()
        if key not in sheets and key not in colors and key not in cards and key != background_art.SOURCE:
            raise ValueError(f'unknown artwork {key}')
        try:
            with Image.open(path, formats=['PNG']) as image:
                if key == background_art.SOURCE:
                    background_art.replace(rom, cart, image)
                    continue
                if key in cards:
                    catalog_art.replace(rom, base, cards[key], image)
                    continue
                if key in colors:
                    a = colors[key]
                    width, rows = cart.color_tables[a]
                    rom[a:a+width*rows*2] = palette_bytes(image, rows, width)
                    continue
                sheet = sheets[key]
                data = sheet_bytes(sheet, image)
        except (ValueError, OSError) as exc:
            raise ValueError(f'{key}: {exc}') from exc
        pos = 0
        for chunk in sheet.chunks:
            replacement = data[pos:pos+chunk.decoded]
            pos += chunk.decoded
            if replacement != chunk.read(base):
                replace_chunk(rom, chunk, replacement)
    if len(rom) > 2*1024*1024:
        raise ValueError('art exceeds the supported 2 MiB image size')
    struct.pack_into('>I', rom, 0x1a4, len(rom)-1)
    struct.pack_into('>H', rom, 0x18e, checksum(rom))
    return bytes(rom)


def rebuild(folder, out, art=None, preview=None):
    if out.resolve().is_relative_to(folder.resolve()) or out.resolve().is_relative_to(
            Path(__file__).resolve().parents[1] / 'roms'):
        raise ValueError('choose an output outside the source assets and roms directories')
    rom = read_parts(folder)
    if art is not None:
        rom = apply_art(rom, art)
    if preview is not None:
        for root in (folder, art, Path(__file__).resolve().parents[1] / 'roms'):
            if root and (preview.resolve().is_relative_to(root.resolve()) or
                         root.resolve().is_relative_to(preview.resolve())):
                raise ValueError('keep the preview separate from the source and art directories')
        cart = Cartridge(rom)
        rom_code.copy_spans(cart, json.loads((folder / 'manifest.json').read_text()))
        artwork(cart, preview)
        write_file(preview/'manifest.json', (json.dumps(cart.manifest(), indent=2)+'\n').encode())
        print(f'Artwork preview: {preview / "index.html"}')
    write_file(out, rom)
    digest = sha256(rom).hexdigest()
    print(f'{out}  {len(rom)} bytes  {"stock" if digest == BASE_SHA256 else "custom art"}  {digest}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True, dest='command')
    split = commands.add_parser('extract', help='export the unmodified ROM to a generated directory')
    split.add_argument('rom', type=Path)
    split.add_argument('folder', type=Path)
    split.add_argument('--codemap', type=Path, default=Path('build/codemap.json'))
    index = commands.add_parser('index', help='emit the verified PC list for standalone C builds')
    index.add_argument('folder', type=Path)
    build = commands.add_parser('build', help='assemble a separate game data image')
    build.add_argument('folder', type=Path)
    build.add_argument('out', type=Path)
    build.add_argument('--art', type=Path, help='optional tiles/, backgrounds/, cards/ or colors/ overrides')
    build.add_argument('--preview', type=Path, help='separate catalog with overrides applied')
    args = parser.parse_args()
    try:
        if args.command == 'extract':
            extract(args.rom.read_bytes(), args.folder, args.codemap)
        elif args.command == 'index':
            data = rom_code.native_index((args.folder / rom_code.INDEX).read_bytes())
            output = Path('build/asset_index.c')
            if not output.exists() or output.read_bytes() != data:
                write_file(output, data)
        else:
            rebuild(args.folder, args.out, args.art, args.preview)
    except (ValueError, OSError, KeyError, struct.error) as exc:
        parser.error(str(exc))


if __name__ == '__main__':
    main()
