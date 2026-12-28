"""Partition the 68000 code map and save its PC index for native builds.

Only the verified European build is supported. The binary PC list is a
derived build input, separate from the original bytes in the manifest.
The native build never includes generated source from the asset directory.
"""
from hashlib import sha256
import struct

from recomp import block_map, index_source

INDEX = 'index/native-pcs.bin'
PC_SHA256 = '7f16343c18e6163b9e690a3c771d0fb44095e798461aefc52cbe2116a73a7633'


def native_index(data):
    if sha256(data).hexdigest() != PC_SHA256:
        raise ValueError('wrong native PC list, refresh the extraction with make assets')
    return index_source([pc for pc, in struct.iter_unpack('>I', data)]).encode('ascii')


def split(cart, mapping):
    """Classify contiguous instruction bytes. A gap always ends a span.
    Executable branch slots belong to code. Signed offsets are data.
    """
    insns, order, blocks = block_map(mapping)
    data = struct.pack(f'>{len(blocks)}I', *sorted(blocks))
    native_index(data)
    start = end = order[0]
    for pc in order:
        size = insns[pc][0]
        if pc < end or pc & 1 or size & 1 or not 2 <= size <= 10:
            raise ValueError(f'invalid instruction at {pc:06X}')
        if pc != end:
            cart.part(start, end-start, f'code/{start:06x}.bin', 'm68k')
            start = pc
        end = pc + size
    cart.part(start, end-start, f'code/{start:06x}.bin', 'm68k')
    for record in mapping['tables'].values():
        if record['kind'] == 'OFFSET':
            a = int(record['table'], 16)
            for i, key in enumerate(record['targets']):
                (delta,) = struct.unpack_from('>h', cart.rom, a + i*2)
                if a + delta != int(key, 16) or a + delta not in blocks:
                    raise ValueError(f'invalid offset in table at {a:06X}')
            cart.part(a, 2*len(record['targets']), f'index/jump-{a:06x}.bin', 'dispatch')
    return data


def copy_spans(cart, manifest):
    """A preview can re-use code boundaries without re-analysing custom art."""
    for part in manifest['parts']:
        if part['kind'] == 'm68k' or part['path'].startswith('index/jump-'):
            a, n = part['start'], part['size']
            if sha256(cart.rom[a:a+n]).hexdigest() != part['sha256']:
                raise ValueError(f'changed code or offset table at {a:06X}')
            cart.part(a, n, part['path'], part['kind'])
