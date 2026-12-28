"""Generate the standalone port's read-only C resources from extracted data."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
from types import SimpleNamespace

from assets import apply_art, checksum, write_file
from catalog_art import Card
from rom_assets import (BASE_SHA256, BOOT_SUMS, FIRST_END, FRAME_BYTES, RUNTIME_COPIES,
                        Chunk, Scene, Sheet, boot_sums)
from rom_code import INDEX, native_index

# Digest of the European data with the excluded ranges zeroed. Independent
# of how a resource is split as more data boundaries become known.
DATA_SHA256 = '5f1e9a02ffd7e66ec786d0bf25d9ff60ba935a3bc984270b51b81b77636e92b0'
SUMS_SHA256 = '7ebf29cebbe6500500df5eb447b04f05774d91055f26ee93c4fd9d60de0db825'
EXCLUDED = {'vectors-header', 'duplicate', 'm68k', 'padding'}
SIZE = 1 << 20


def read_data(folder, manifest):
    """Leave holes for omitted files. Only the build-time art tools need
    random writes by pointer. No full image is created or linked."""
    if manifest['version'] != 1 or manifest['sha256'] != BASE_SHA256:
        raise ValueError('wrong asset manifest')
    data = bytearray(SIZE)
    ranges = []
    end = 0
    root = folder.resolve()
    for p in manifest['parts']:
        start, size = p['start'], p['size']
        if start != end or size <= 0 or start+size > SIZE:
            raise ValueError('invalid resource boundaries')
        end = start + size
        if p['kind'] in EXCLUDED:
            continue
        path = folder / p['path']
        if not path.resolve().is_relative_to(root):
            raise ValueError(f'part outside asset directory: {path}')
        payload = path.read_bytes()
        if len(payload) != size or sha256(payload).hexdigest() != p['sha256']:
            raise ValueError(f'modified part {path}. Use ART for overrides')
        data[start:end] = payload
        ranges.append((start, end, p['path']))
    for name, (start, size) in RUNTIME_COPIES.items():
        if not (folder / name).is_file():
            raise ValueError(f'missing {name}, refresh the extraction with make assets')
        payload = (folder / name).read_bytes()
        if len(payload) != size:
            raise ValueError(f'wrong size for {name}')
        data[start:start+size] = payload
        ranges.append((start, start+size, name))
    if end != SIZE or sha256(data).hexdigest() != DATA_SHA256:
        raise ValueError('wrong standalone data, refresh with make assets')
    return bytes(data), sorted(ranges)


def art_layout(base, m):
    # Use the extracted layout. Re-discovering the banks from instructions
    # would require bringing back the discarded code parts.
    def chunks(items):
        return [Chunk(**c) for c in items]
    return SimpleNamespace(
        rom=base, scenes=[Scene(**s) for s in m['scenes']], palettes=m['palettes'],
        sheets={k: Sheet(v['columns'], v['column_major'], chunks(v['chunks']), v['cells'])
                for k, v in m['sheets'].items()},
        maps={k: chunks(v) for k, v in m['maps'].items()},
        cards={k: Card(v['start'], Chunk(**v['chunk']), v['selectors'])
               for k, v in m['cards'].items()},
        color_tables={int(k, 16): v for k, v in m['color_tables'].items()},
        harvester=m['harvester'])


def checkpoints(folder, base, data):
    """Adjust the extracted partial sums for any art edits. Past the
    stock end, the extra bytes are entirely replacement data."""
    if not (folder / BOOT_SUMS).is_file():
        raise ValueError(f'missing {BOOT_SUMS}, refresh the extraction with make assets')
    raw = (folder / BOOT_SUMS).read_bytes()
    if sha256(raw).hexdigest() != SUMS_SHA256:
        raise ValueError('wrong startup metadata')
    stock = list(struct.iter_unpack('>HH', raw))
    before = list(boot_sums(base))
    delta = 0x5e34 - checksum(base)
    for i, (prefix, last) in enumerate(boot_sums(data)):
        if i < len(stock):
            prefix += stock[i][0] - before[i][0]
            last += stock[i][1] - before[i][1]
        else:
            prefix += delta
        yield (prefix & 65535) + last


def generate(folder, art=None):
    m = json.loads((folder / 'manifest.json').read_text())
    index = native_index((folder / INDEX).read_bytes()).decode('ascii')
    base, ranges = read_data(folder, m)
    data = apply_art(base, art, art_layout(base, m)) if art else base
    if len(data) > SIZE:
        ranges.append((SIZE, len(data), 'art_overrides'))
    # Original D1 value after startup. Only overrides can change it.
    total = (0x5e34 + checksum(data) - checksum(base)) & 65535
    lines = ['#include "game_data.h"', index,
             f'const uint32_t game_data_end = {len(data)};',
             f'const uint16_t startup_sum = {total};',
             f'const unsigned startup_first = {FIRST_END}, startup_stride = {FRAME_BYTES};',
             'const uint32_t startup_sums[] = {',
             '    ' + ','.join(map(str, checkpoints(folder, base, data))),
             '};',
             'const unsigned startup_count = sizeof startup_sums / sizeof *startup_sums;']
    entries = []
    for start, end, path in ranges:
        name = f'asset_{start:06x}_' + re.sub('[^a-zA-Z0-9_]', '_', path)
        lines.append(f'static const uint8_t {name}[] = {{')
        for i in range(start, end, 32):
            lines.append('  ' + ','.join(map(str, data[i:min(i+32, end)])) + ',')
        lines.append('};')
        entries.append(f'    {{0x{start:x}, 0x{end:x}, {name}}},')
    lines.extend(['const struct game_resource game_resources[] = {', *entries, '};',
                  'const unsigned game_resource_count = sizeof game_resources / sizeof *game_resources;'])
    print(f'{len(entries)} linked resources, {sum(b-a for a,b,_ in ranges)} bytes')
    return ('\n'.join(lines)+'\n').encode('ascii')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--art', type=Path)
    args = parser.parse_args()
    try:
        source = generate(args.folder, args.art)
        out = Path('build/linked_assets.c')
        if not out.exists() or source != out.read_bytes():
            write_file(out, source)
    except (ValueError, OSError, KeyError, struct.error) as exc:
        parser.error(str(exc))
