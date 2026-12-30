"""Launch the standalone game from the title and play independent skirmishes."""
from collections import Counter
from itertools import permutations
import os
from pathlib import Path
import struct
import subprocess
import tempfile

GAME = Path('build/db4a-port').resolve()
# Save/replay index to terrain directory entry. Keep the original six IDs.
GRIDS = (3, 21, 12, 5, 23, 14, 1, 2, 10, 11, 19, 20, 4, 6, 7, 8,
         13, 15, 16, 17, 22, 24, 25, 27, 9, 18, 26)


def run(root, frames, **opts):
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    env.update(DB4A_CONF='empty.conf', DB4A_SKIPINTRO='0', DB4A_RAMDUMP='1',
               DB4A_LOG_MENUS='1', DB4A_PPM='screen')
    env.update({'DB4A_' + k: str(v) for k, v in opts.items()})
    result = subprocess.run([GAME, str(frames)], cwd=root, env=env, check=True,
                            capture_output=True, text=True, timeout=90)
    assert 'invariants        : all clean' in result.stdout, result.stderr
    assert 'reason            : block budget exhausted' in result.stdout, result.stdout
    return result.stderr


def replay(root, state, events, frame, **opts):
    start = struct.unpack_from('<I', (root / state).read_bytes(), 12)[0]
    (root / 'input').write_text(events)
    shot = root / f'screen.{frame}.ram'
    shot.unlink(missing_ok=True)
    log = run(root, frame - start + 2, LOAD=state, REPLAY='input', SHOTS=frame, **opts)
    return shot.read_bytes(), log


def word(ram, offset):
    return struct.unpack_from('>H', ram, offset)[0]


def objects(ram, table):
    for i in range(word(ram, table)):
        yield word(ram, table + 6 + 4*i)


def units(ram, house):
    return Counter(ram[a+2] for a in objects(ram, 0xdcbc) if ram[a+8] == house)


def check_match(ram, player, enemy):
    assert word(ram, 0xe004) == 0x6d0c
    assert (word(ram, 0xc274), word(ram, 0xc27c)) == (player, enemy)
    assert word(ram, 0xc050) == 6
    assert word(ram, 0xc060) == word(ram, 0xc062) == 3
    # The credits counter can move by one while the HUD settles.
    assert abs(word(ram, 0x4d10 + 70*player + 20) - 3000) <= 1
    assert word(ram, 0x4d10 + 70*enemy + 4) & 8
    structures = {(ram[a+8], ram[a+2]) for a in objects(ram, 0xd318)}
    assert {h for h, _ in structures} == {player, enemy}
    assert (player, 8) in structures
    base = {kind for h, kind in structures if h == enemy}
    production = {7, 10} if word(ram, 0xc066) == 1 else {3, 4}
    assert {8, 9, 12} <= base and base.intersection(production), base
    assert {ram[a+8] for a in objects(ram, 0xdcbc)} <= {player, enemy, 3}
    assert units(ram, player) and units(ram, enemy)[16]  # harvester


def check_grid(ram, m):
    grid = GRIDS[m]
    small = grid in (1, 2, 10, 11, 19, 20)
    assert word(ram, 0xc066) == grid and word(ram, 0xc068) == int(small)
    if m < 6:
        return  # Original missions include extra buildings and paved tiles.
    enemy = word(ram, 0xc27c)
    assert word(ram, 0x4d10 + 70*enemy + 24) >= 2000  # refinery and silo
    # The new layouts put every building on solid rock, clear of other
    # buildings and inside the centered 32x32 or full 64x64 play area.
    lo, hi = (16, 48) if small else (1, 63)
    occupied = set()
    for addr in objects(ram, 0xd318):
        x = word(ram, addr+12) // 256
        y = word(ram, addr+10) // 256
        width = 3 if ram[addr+2] in (3, 12) else 2
        for j in range(y, y+2):
            for i in range(x, x+width):
                assert lo <= i < hi and lo <= j < hi
                tile = 64*j + i
                assert tile not in occupied
                occupied.add(tile)
                assert ram[0x6c98+tile] in (0x83, 0x85, 0x86, 0x87, *range(0x89, 0x90)), (m, i, j)


def finish(root, winner, result):
    # Force a base elimination in a disposable copy. Leave the actual
    # victory poll, stats, dismissal and return to the title to the game.
    data = bytearray((root / 'match').read_bytes())
    ram = memoryview(data)[28 + struct.unpack_from('<I', data, 20)[0]:]
    for addr in objects(ram, 0xd318):
        ram[addr+8] = winner
    (root / 'end').write_bytes(data)
    events = '5100 a 1\n5110 a 0\n5400 mouse 20 30\n'
    title, log = replay(root, 'end', events, 5700, SAVE_AT='4700:result')
    assert (root / 'result').read_bytes()[-1] == result
    assert '[menus] title' in log and word(title, 0xc274) == 65535


def linked_vehicle_order(root, state):
    # Basalt Ridge, Atreides vs Harkonnen. Reproduce the interval where
    # unit 36 has a link to unit 37 but 37 has no building target. The
    # standalone port used to request a resource at $000002 from $E31A.
    data = bytearray(state)
    ram = memoryview(data)[28 + struct.unpack_from('<I', data, 20)[0]:]
    units_by_id = {word(ram, a): a for a in objects(ram, 0xdcbc)}
    vehicle, linked = units_by_id[36], units_by_id[37]
    assert ram[vehicle+2] == 13 and not word(ram, linked+0x5a)
    struct.pack_into('>H', ram, vehicle+0x2a, 0x4000 | 37)
    (root / 'linked').write_bytes(data)
    events = '3195 pick 624 1232 624 1232\n3206 order 752 1168 752 1168\n'
    ordered, _ = replay(root, 'linked', events, 3220)
    assert ordered[vehicle+0x54] == 1 and word(ordered, vehicle+0x5c) == 0xe4af


def repeat_production(root, state):
    # Give the same owned footprint a known last product in a disposable
    # save. Exercise both the map click and the sidebar's building ID.
    data = bytearray(state)
    ram = memoryview(data)[28 + struct.unpack_from('<I', data, 20)[0]:]
    b = next(a for a in objects(ram, 0xd318) if ram[a+8] == 1 and ram[a+2] == 8)
    assert word(ram, b) == 8 and ram[b+3] == 255
    click = '3200 order 560 1264 560 1264\n'
    for kind, product in ((8, 9), (3, 15), (7, 3)):
        ram[b+2] = kind
        struct.pack_into('>H', ram, b+0x52, product)
        (root / 'idle').write_bytes(data)
        for events in (click, '3196 pick 560 1264 560 1264\n3210 repeatbuild 8 0 0 0\n'):
            built, _ = replay(root, 'idle', events, 3260)
            assert word(built, b+6) & 0x4000 and word(built, b+0x52) == product
            linked = built[b+3]
            assert linked != 255
            if kind != 8:
                assert built[0x1000 + linked*140 + 2] == product
        busy, _ = replay(root, 'idle', click + '3220 order 560 1264 560 1264\n', 3260)
        assert busy[b+3] == linked and word(busy, b+6) & 0x4000
    # A unit order must take priority, even on a friendly producer.
    sent, _ = replay(root, 'idle', '3194 army 0 0 0 0\n' + click, 3260)
    assert word(sent, 0xc25e) and sent[b+3] == 255


def test(root):
    run(root, 2242, SAVE_AT='2240:title')
    assert sorted(GRIDS) == list(range(1, 28))
    for m in range(len(GRIDS)):
        for player, enemy in permutations(range(3), 2):
            events = f'2260 skirmish {m} {player} {enemy}\n'
            ram, _ = replay(root, 'title', events, 3190, SAVE_AT='3190:current')
            check_match(ram, player, enemy)
            check_grid(ram, m)
            state = (root / 'current').read_bytes()
            assert state[-5:] == bytes([1, m, player, enemy, 0])
            if (m, player, enemy) == (0, 1, 0):
                linked_vehicle_order(root, state)
                repeat_production(root, state)
            if (m, player, enemy) == (0, 2, 1):
                (root / 'match').write_bytes(state)
                later, _ = replay(root, 'match', '', 6400)
                assert sum(units(later, enemy).values()) > sum(units(ram, enemy).values())

    # Double-click the Basalt Ridge yard and order a Windtrap.
    build = '3197 pick 560 1264 560 1264\n3220 pick 560 1264 560 1264\n3345 menu 1 80 84\n'
    built, log = replay(root, 'match', build, 3520)
    yard = next(a for a in objects(built, 0xd318) if built[a+8] == 2 and built[a+2] == 8)
    assert '[menus] build console' in log and word(built, yard+0x52) == 9 and built[yard+3] != 255

    options = '3197 options 0 0 0 0\n3370 menu 1 66 {}\n3450 menu 1 118 138\n'
    restart, _ = replay(root, 'match', options.format(156), 4100)
    check_match(restart, 2, 1)
    title, log = replay(root, 'match', options.format(170), 4100)
    assert '[menus] title' in log and word(title, 0xc274) == 65535
    second, _ = replay(root, 'match', options.format(170) + '4110 skirmish 2 1 0\n', 5040)
    check_match(second, 1, 0)
    finish(root, 2, 1)
    finish(root, 1, 2)


with tempfile.TemporaryDirectory() as work:
    test(Path(work))
print('Skirmish passed all 162 starts, construction, AI production, resume, restart, replay, victory and defeat.')
