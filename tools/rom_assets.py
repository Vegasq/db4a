"""Asset layout for the European cartridge, derived from the 68000 loaders.

Addresses are byte offsets, ends are exclusive. Every byte is stored once,
including padding and sections still awaiting interpretation. Scene references
share sheets, maps and palettes instead of copying them into each screen.
"""
from dataclasses import asdict, dataclass
from hashlib import sha256
import struct

import emc
import lcw
from commands import streams
from driver_map import CLEAR, CLEAR_SIZE, SIZE, UPLOAD

BASE_SHA256 = '31979d1d9a5d6fe5c9ae95f3cfc1dd6f9f51e9e075268bb8a9f9ca57da847547'
# Two fixed-size copies consume data overlapping instruction ranges.
# Keep only the bytes that reach work RAM in a native build.
RUNTIME_COPIES = {
    'runtime/panel-mirror.bin': (0xa438, 32),  # $9D74 writes $FFE314
    'runtime/message-tail.bin': (0x16ba4, 5),  # $126C8 passes a 14-byte name
}
# Frame 2 ends at $1630 during the masked startup delay. Each
# subsequent PAL frame completes ceil(152923 / 24) word additions.
BOOT_SUMS = 'runtime/boot-sums.bin'
FIRST_END = 0x1630
FRAME_BYTES = 2*((152923+23)//24)


def boot_sums(data):
    """Prefix before the last word and that word, for D0 and X on saves."""
    total, pos = 0, 0x200
    for end in range(FIRST_END, len(data), FRAME_BYTES):
        total += sum(v for v, in struct.iter_unpack('>H', data[pos:end-2]))
        last = word(data, end-2)
        yield total & 65535, last
        total += last
        pos = end


DIRECTORY = 0x52c2c
SPRITES = 0x60e84
SCENES = 0xc7c18
# Names from the callers of $C7D0E. Use neutral names for shared data.
SCENE_NAMES = ('house-select', 'scene-01', 'scene-02', 'scene-03', 'mission',
               'catalog', 'starport', 'scene-07', 'campaign-end', 'defeat',
               'resume', 'victory', 'title-b', 'title-a', 'options')
TILESETS = {0xa8b92: 'house-select', 0xb649a: 'options', 0xbc4d8: 'mission',
            0xa6f10: 'catalog', 0xbab3e: 'starport', 0xc11e8: 'campaign-end',
            0xa9b96: 'defeat', 0xb953e: 'resume', 0xafe84: 'victory', 0xb2936: 'title'}
PLANES = {0: 'window', 2: 'a', 4: 'b'}
# The final DMA in these banks also copies a tail left by the previous chunk.
LAST_TILE_BYTES = {'defeat': 1920, 'victory': 3552, 'title': 1728, 'campaign-end': 3808}


def word(data, address):
    return struct.unpack_from('>H', data, address)[0]


def long(data, address):
    return struct.unpack_from('>I', data, address)[0]


@dataclass(frozen=True, order=True)
class Part:
    start: int
    size: int
    path: str
    kind: str


@dataclass(frozen=True)
class Chunk:
    address: int
    stored: int
    decoded: int
    transfer: int
    packed: bool
    pointer: int | None = None

    def read(self, rom):
        if not self.packed:
            return rom[self.address:self.address+self.stored]
        return lcw.decode(rom, self.address, self.decoded)[0]


@dataclass(frozen=True)
class Sheet:
    columns: int
    column_major: bool
    chunks: list[Chunk]
    # Pattern index to cell on an assembled sheet. Layouts with padded
    # cells still round trip one-to-one, even for overlapping sprites.
    cells: list[int] | None = None

    def pixels(self, rom):
        return b''.join(part.read(rom) for part in self.chunks)


@dataclass(frozen=True)
class Scene:
    name: str
    tiles: str
    plane: str | None
    tilemap: str | None
    palette: int | None
    extra: str | None


class Cartridge:
    def __init__(self, rom):
        self.rom = rom
        self.parts = {}
        self.sheets = {}
        self.scenes = []
        self.maps = {}
        self.palettes = set()
        self.strips = {0xa69d0: 1}
        self.color_tables = {}
        self.sprites = []
        self.part(0, 0x200, 'system/header.bin', 'vectors-header')
        self.part(0x29ab0, 0x200, 'system/second-header.bin', 'vectors-header')
        self.part(0x29cb0, 0x41dc-0x200, 'system/duplicate.bin', 'duplicate')
        self.part(CLEAR, CLEAR_SIZE, 'system/clear.bin', 'z80')
        self.part(UPLOAD, SIZE, 'system/driver.bin', 'z80')
        self.driver_data()
        self.campaign_text()
        if rom[0xfee80:0x100000] != b'\xff' * (0x100000 - 0xfee80):
            raise ValueError('changed cartridge tail')
        self.part(0xfee80, 0x100000-0xfee80, 'system/fill.bin', 'padding')
        self.part(0x8ac, 5*4, 'index/dma.bin', 'dispatch')
        self.part(0x714e6, 3*4, 'index/footprint.bin', 'dispatch')
        self.part(0x4190e, 8*4, 'index/title.bin', 'descriptors')
        self.part(0x4192e, 27*2, 'index/title-commands.bin', 'dispatch')
        for i, sequence in streams(rom):
            start = sequence[0].pc
            self.part(start, sequence[-1].end+2-start, f'commands/title-{i}.bin', 'commands')
        self.directory()
        self.callback_tables = {}
        for name, start, targets in emc.callback_tables(rom):
            self.part(start, len(targets)*4, f'index/{name}-callbacks.bin', 'callbacks')
            self.callback_tables[name] = list(targets)
        self.scene_table()
        self.startup()
        from game_data import extract as game_data
        game_data(self)
        self.score_screen()
        self.sprite_table()
        from campaign_art import campaign
        campaign(self)
        from mission_art import mission
        mission(self)
        from catalog_art import cards
        cards(self)
        from battlefield import battlefield
        battlefield(self)
        from tutorial_art import extract
        extract(self)
        from interface_art import interface
        interface(self)
        from mission_art import harvester
        self.harvester = harvester(self)
        self.part(0x16b86, 30, 'names/mission-files.bin', 'names')
        self.raw('diagnostic-font', 0x1ed6, 0x2636-0x1ed6)
        self.part(0x4f6be, 2, 'index/shared-font.bin', 'length')
        self.raw('shared-font', 0x4f6c0, word(rom, 0x4f6be))
        self.raw('credit-digits', 0x50acc, 11*32, 11)
        self.raw('dialog-font', 0x50c2c, 4096)
        self.raw('alternate-font', 0x51c2c, 4096)
        self.raw('result-tiles', 0x9dd8, long(rom, 0x9d8c)-0x9dd8, 7)
        self.part(0x506c0, 2, 'index/ending-font.bin', 'length')
        end_font = self.compressed(0x506c2, word(rom, 0x506c0), None, 'patterns')
        self.sheets['ending-font'] = Sheet(16, False, [end_font])
        self.color_tables.update({a: (16, rows) for a, rows in self.strips.items()})
        self.color_tables.update({a: (16, 4) for a in self.palettes})
        for a, (width, rows) in self.color_tables.items():
            self.part(a, 2*width*rows, f'palettes/{a:06x}.bin', 'palette')

    def part(self, start, size, path, kind):
        if start < 0 or size <= 0 or start+size > len(self.rom):
            raise ValueError(f'out-of-bounds part {path}')
        entry = Part(start, size, path, kind)
        if self.parts.setdefault(start, entry) != entry:
            raise ValueError(f'different uses for {start:#x} in {path}')

    def layout(self):
        """The complement includes any code and data still unidentified."""
        end = 0
        for p in sorted(self.parts.values()):
            if p.start < end:
                raise ValueError(f'{p.path} overlaps preceding part ending at {end:#x}')
            if p.start > end:
                yield Part(end, p.start-end, f'retained/{end:06x}.bin', 'retained')
            yield p
            end = p.start + p.size
        if end < len(self.rom):
            yield Part(end, len(self.rom)-end, f'retained/{end:06x}.bin', 'retained')

    def driver_data(self):
        # $2DCF8 and $2DCAC push four pointers each before calling
        # $1624. Preserve the regions between those anchors verbatim.
        # The last end is the TEAM callback table, not a length field.
        refs = []
        for role, start in [('title', 0x2dcf8), ('game', 0x2dcac)]:
            if long(self.rom, start+28) != 0x4eb81624:
                raise ValueError('missing sound bank install')
            for i in range(4):
                pc = start + 4 + 6*i
                if word(self.rom, pc) != 0x4879:
                    raise ValueError(f'expected PEA at {pc:06X}')
                refs.append((long(self.rom, pc+2), f'{role}-{i}'))
        ends = [a for a, _ in refs[1:]] + [emc.CALLBACKS['TEAM']]
        for (a, name), end in zip(refs, ends):
            self.part(a, end-a, f'driver-data/{name}.bin', 'driver-range')

    def campaign_text(self):
        # $087D74 holds 111 consecutive C strings. The three following
        # longwords select subarrays of the same pointer table.
        base, limit = 0x87d74, 0x87f30
        self.part(base, limit+12-base, 'index/campaign-text.bin', 'pointers')
        self.messages = []
        end = 0x1b2e4
        for pointer in range(base, limit, 4):
            start = long(self.rom, pointer)
            if start != end:
                raise ValueError(f'unexpected message start at {pointer:06X}')
            end = self.rom.index(0, start, 0x1f340) + 1
            self.messages.append(start)
            self.part(start, end-start, f'messages/{start:06x}.bin', 'message')
        if end != 0x1f340 or any(long(self.rom, p) not in range(base, limit, 4)
                                 for p in range(limit, limit+12, 4)):
            raise ValueError('invalid message directory')

    def directory(self):
        # $46A4 reads pairs ending in a null name pointer. A scenario
        # consumes binary records up to FFFF. Its .INI extension is original.
        rom = self.rom
        scripts = {s.address: s.encode() for s in emc.scripts(rom)}
        names = []
        p = DIRECTORY
        while long(rom, p):
            key, start = struct.unpack_from('>II', rom, p)
            name = rom[key:rom.index(0, key)].decode('ascii')
            if not name.replace('.', '').isalnum():
                raise ValueError(f'invalid directory name {name!r}')
            names.append((start, name))
            p += 8
        self.part(DIRECTORY, p+4-DIRECTORY, 'index/directory.bin', 'directory')
        # Directory order is H, A, O. The data itself is stored A, H, O.
        names.sort()
        self.part(p+4, names[4][0]-p-4, 'index/names.bin', 'names')
        for i, (start, name) in enumerate(names):
            if start in scripts:
                payload = scripts[start]
                if rom[start:start+len(payload)] != payload:
                    raise ValueError(f'EMC round trip failed for {name}')
                n, kind = len(payload), 'script'
            elif name.startswith('SCEN'):
                end = names[i+1][0] if i+1 < len(names) else SPRITES
                if rom[end-2:end] != b'\xff\xff':
                    raise ValueError(f'missing scenario end marker for {name}')
                n, kind = end-start, 'scenario'
            else:
                n, kind = rom.index(0, start)-start, 'text'
            self.part(start, n, f'files/{name}', kind)

    def raw(self, name, start, size, columns=16, column_major=False):
        self.part(start, size, f'patterns/{name}.bin', 'patterns')
        self.sheets[name] = Sheet(columns, column_major, [Chunk(start, size, size, size, False)])

    def compressed(self, start, transfer, pointer, kind):
        payload, end = lcw.decode(self.rom, start)
        self.part(start, end-start, f'{kind}/{start:06x}.lcw', kind)
        return Chunk(start, end-start, len(payload), transfer, True, pointer)

    def descriptors(self, base, kind):
        # $CD8 counts tiles. $C7D4E counts bytes. All 15 screens here use
        # the compressed arm, with a zero word terminating each list.
        result = []
        p = base
        while word(self.rom, p):
            count = word(self.rom, p)
            if not count & 0x8000:
                raise ValueError(f'unexpected raw span at {p:#x}')
            n = (count & 0x7fff) * (32 if kind == 'patterns' else 1)
            result.append(self.compressed(long(self.rom, p+2), n, p+2, kind))
            p += 6
        self.part(base, p+2-base, f'index/{base:06x}.bin', 'descriptors')
        return result

    def startup(self):
        # $1864 has its own descriptors and an immediate map address.
        # Only the pattern stream can grow. The 12×4 rectangle uses
        # tiles 1..48 exactly once. Put the background tile on row five.
        chunks = self.descriptors(0x18ce, 'patterns')
        if len(chunks) != 1 or chunks[0].transfer != 49*32 or chunks[0].decoded != 49*32:
            raise ValueError('invalid startup patterns')
        self.sheets['startup'] = Sheet(12, False, chunks, [48, *range(48)])
        chunk = self.compressed(0x1d2a, 4096, None, 'maps')
        self.maps['startup'] = [chunk]
        expected = bytearray(4096)
        for y in range(4):
            struct.pack_into('>12H', expected, (12+y)*128+28, *range(12*y+1, 12*y+13))
        if chunk.read(self.rom) != expected:
            raise ValueError('unexpected startup plane')
        self.part(chunk.address+chunk.stored, 1, 'system/startup-pad.bin', 'padding')
        self.palettes.add(0x1da4)
        self.color_tables[0x18d6] = (31, 1)

    def startup_colors(self):
        # $18AC copies 11 words at offsets 40,38,...,0 to CRAM
        # entries 2..12. $1894 repeats the entire sweep three times.
        initial = self.rom[0x1da4:0x1e24]
        yield initial
        for p in range(0x18d6+40, 0x18d5, -2):
            yield initial[:4] + self.rom[p:p+22] + initial[26:]

    def scene_table(self):
        self.part(SCENES, len(SCENE_NAMES)*16, 'index/scenes.bin', 'scenes')
        for i, name in enumerate(SCENE_NAMES):
            tiles, plane, palette, extra = struct.unpack_from('>4I', self.rom, SCENES + i*16)
            # A rebuilt house background owns a private descriptor list.
            key = 'house-select' if i == 0 and tiles >= 0x100000 else TILESETS[tiles]
            if key not in self.sheets:
                chunks = self.descriptors(tiles, 'patterns')
                sizes = [c.transfer for c in chunks]
                sizes[-1] = LAST_TILE_BYTES.get(key, sizes[-1])
                if sizes != [c.decoded for c in chunks]:
                    raise ValueError(f'unexpected decoded lengths for {key}')
                self.sheets[key] = Sheet(16, False, chunks)
            map_key = channel = None
            if plane:
                channel = PLANES[plane >> 24]
                base = plane & 0xffffff
                map_key = f'{base:06x}'
                if map_key not in self.maps:
                    self.maps[map_key] = self.descriptors(base, 'maps')
            if palette not in (0, 0xffffffff):
                self.palettes.add(palette)
            if extra and extra != 0x4f6be:
                raise ValueError(f'unrecognized extra tiles at {extra:#x}')
            self.scenes.append(Scene(name, key, channel, map_key, palette or None,
                                     'shared-font' if extra else None))

        # Animated result frames share their first stream with the scene.
        for win, base in [('defeat', 0xc4ff2), ('victory', 0xc5daa)]:
            self.part(base, 16, f'index/{win}.bin', 'frame-table')
            for frame in range(4):
                p = base + frame*4
                payload = self.compressed(long(self.rom, p), 0xe00, p, 'maps')
                self.maps[f'{win}-{frame}'] = [payload]
        self.palettes.update((0xa6e10, 0xa6e90))

    def score_screen(self):
        # $26C64 uploads the same seven banks for each score screen. The
        # last one decodes only 16 patterns before the full 4 KiB DMA.
        self.part(0xa2e78, 28, 'index/score-patterns.bin', 'pointers')
        self.part(0x26c58, 12, 'index/score-maps.bin', 'pointers')
        chunks = [self.compressed(long(self.rom, p), 4096, p, 'patterns')
                  for p in range(0xa2e78, 0xa2e94, 4)]
        if [c.decoded for c in chunks] != [4096]*6 + [512]:
            raise ValueError('unexpected score screen pattern sizes')
        self.sheets['score'] = Sheet(16, False, chunks)
        self.palettes.add(0xa5d06)
        for i in range(3):
            p = 0x26c58 + 4*i
            self.maps[f'score-backdrop-{i}'] = [self.compressed(long(self.rom, p), 3584, p, 'maps')]
        for name, start in [('score-rank', 0xa5d86), ('score-next', 0xa5e5c)]:
            self.maps[name] = [self.compressed(start, 3584, None, 'maps')]

    def sprite_table(self):
        # The lowest tile source $619AC immediately follows the 357 pairs.
        # Only the negative source arm at $9524/$95BE uses these DMA sizes.
        self.part(SPRITES, 357*8, 'index/sprites.bin', 'sprites')
        for i in range(357):
            source, desc = struct.unpack_from('>II', self.rom, SPRITES + i*8)
            name = None
            if source & 0x80000000:
                code = self.rom[(desc & 0xffffff)+8]
                width, height = (code >> 2)+1, (code & 3)+1
                size = 2 * word(self.rom, 0x94ec+2*code)
                if size != width * height * 32 or size != 2 * word(self.rom, 0x960c+2*code):
                    raise ValueError(f'unexpected sprite DMA length for slot {i}')
                name = f'sprite-{i:03d}'
                self.raw(name, source & 0xffffff, size, width, True)
            self.sprites.append(dict(index=i, source=source, descriptor=desc, sheet=name))

    def manifest(self):
        return dict(version=1, sha256=sha256(self.rom).hexdigest(),
                    parts=[dict(asdict(p), sha256=sha256(self.rom[p.start:p.start+p.size]).hexdigest())
                           for p in self.layout()],
                    sheets={name: asdict(sheet) for name, sheet in self.sheets.items()},
                    scenes=[asdict(s) for s in self.scenes],
                    maps={key: [asdict(c) for c in v] for key, v in self.maps.items()},
                    palettes=sorted(self.palettes), sprites=self.sprites,
                    strips={f'{a:06x}': n for a, n in self.strips.items()},
                    color_tables={f'{a:06x}': list(size) for a, size in self.color_tables.items()},
                    game_names=self.game_names, territory_zoom=self.zoom,
                    portraits=self.portraits, territories=self.territories,
                    cards={key: asdict(card) for key, card in self.cards.items()},
                    battlefield=self.battlefield, structures=self.structures,
                    callback_tables=self.callback_tables,
                    messages=self.messages,
                    tutorial=self.tutorial, tutorial_sprites=self.tutorial_sprites,
                    sprite_records=self.pieces, placement_outlines=self.outlines, controls=self.controls,
                    harvester=self.harvester,
                    tile_sequences=self.tiles, effect_sequences=self.effects, cycles=self.cycles,
                    banks=self.banks, objects=self.objects, buttons=self.buttons,
                    frigate=self.frigate, tanks=self.tanks, terrain=self.terrain)

def scene_memory(cart, scene):
    """Replicate the isolated screen load in tests/test_screen_assets.c.

    The initial VRAM bases for this fixture are window $6000, A $E000
    and B $C000. Multiple compressed spans share the RAM at $FF0000.
    """
    vram = bytearray(65536)
    scratch = bytearray(65536)
    cram = bytes(128)
    plane = {'window': 0x6000, 'a': 0xe000, 'b': 0xc000}

    def upload(address, chunks):
        for chunk in chunks:
            payload = chunk.read(cart.rom)
            if chunk.packed:
                scratch[:len(payload)] = payload
                payload = scratch
            end = address + chunk.transfer
            if end > 65536:
                raise ValueError(f'VRAM overflow in {scene.name}')
            vram[address:end] = payload[:chunk.transfer]
            address = end

    upload(0, cart.sheets[scene.tiles].chunks)
    if scene.tilemap:
        upload(plane[scene.plane], cart.maps[scene.tilemap])
    if scene.palette in cart.palettes:
        cram = b''.join(struct.pack('>H', word(cart.rom, p) & 0xeee)
                        for p in range(scene.palette, scene.palette+128, 2))
    if scene.extra:
        upload(0x8000, cart.sheets[scene.extra].chunks)
    return bytes(vram), cram
