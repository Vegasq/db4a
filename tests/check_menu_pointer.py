"""Exercise direct menu choices in the standalone game, including fast clicks."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from PIL import Image

GAME = Path('build/db4a-port').resolve()
RECORDINGS = Path('data/recordings').resolve()


def run(root, frames, **opts):
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    env.update(DB4A_CONF='empty.conf', DB4A_SKIPINTRO='0', DB4A_RAMDUMP='1')
    env.update({'DB4A_' + k: str(v) for k, v in opts.items()})
    result = subprocess.run([GAME, str(frames)], cwd=root, env=env, check=True,
                            capture_output=True, text=True, timeout=90)
    assert 'invariants        : all clean' in result.stdout


def replay(root, state, events, *shots, **opts):
    start = struct.unpack_from('<I', (root / state).read_bytes(), 12)[0]
    (root / 'buttons').write_text(events)
    run(root, max(shots) - start + 2, LOAD=state, REPLAY='buttons', PPM='screen',
        SHOTS=','.join(map(str, shots)), **opts)
    return [(root / f'screen.{f}.ram').read_bytes() for f in shots]


def word(ram, addr):
    return struct.unpack_from('>H', ram, addr)[0]


def catalog(root):
    run(root, 2650, REPLAY=RECORDINGS / 'power.txt', SAVE_AT='2645:yard')
    # Highlight Windtrap, then hit a gap. Right-click should exit and leave
    # the yard idle. A click on a different item must buy that item directly.
    hover = '2648 mouse 80 84\n2658 menu 1 112 84\n2660 menu 1 196 144\n'
    selected, idle = replay(root, 'yard', hover + '2673 menu 2 200 134\n', 2670, 2780)
    assert word(selected, 0xe004) == 0x4500
    assert (word(selected, 0xbf80), word(selected, 0xbf82)) == (64, 72)
    assert selected[0xbfa1] == 9  # preview and choice agree
    assert word(idle, 0xe004) == 0x6d0c and idle[0x4ebb] == 255
    bought, = replay(root, 'yard', '2650 mouse 48 84\n2651 menu 1 80 84\n', 2780)
    assert word(bought, 0xe004) == 0x6d0c and word(bought, 0x4eb8 + 0x52) == 9
    assert bought[0x4ebb] != 255
    # A stationary pointer must let a keyboard user move the highlight.
    keys, = replay(root, 'yard', '2650 mouse 80 84\n2670 left 1\n2676 left 0\n', 2720)
    assert word(keys, 0xbf8a) == 0 and word(keys, 0xbf8c) == 1


def starport(root):
    # No Starport on mission one. Give the player's yard the Starport type
    # and inventory in this temporary copy, then use the real order loop.
    state = bytearray((root / 'mission').read_bytes())
    size = 24 + struct.unpack_from('<I', state, 20)[0]
    assert struct.unpack_from('<I', state, size)[0] == 65536
    ram = memoryview(state)[size + 4:size + 4 + 65536]
    assert ram[0x4eba] == 8
    ram[0x4eba] = 11
    ram[0xc2a0:0xc2d8] = b'\xff' * 56
    for unit in (1, 7, 9, 10, 13, 15, 16, 17):
        struct.pack_into('>H', ram, 0xc2a0 + 2*unit, 3)
    (root / 'port').write_bytes(state)
    trike, tank = replay(root, 'port', '14504 mouse 130 112\n14512 pick 800 1135 800 1135\n'
                         '14538 pick 800 1135 800 1135\n14680 mouse 80 108\n'
                         '14694 menu 1 112 132\n14720 menu 1 112 84\n',
                         14710, 14845, WIDE=640, TALL=360)
    assert word(trike, 0xe004) == 0x4500 and trike[0xbfd7] == 0xff
    assert word(trike, 0xbfc8) == 1 and word(trike, 0xbfca) == 2
    assert word(tank, 0xe004) == 0x6d0c and word(tank, 0xc348) == 1
    assert word(tank, 0xc2a0 + 2*9) == 2 and word(tank, 0xc2a0 + 2*13) == 3


def options(root):
    # Start from an actual mission, open the HUD menu, toggle all settings,
    # cycle an audio preview, decline Restart and click Back at maximum zoom-out.
    run(root, 14502, REPLAY=RECORDINGS / 'level1atredis.txt', SAVE_AT='14500:mission')
    before, after, _, _, dialog, returned, field = replay(
        root, 'mission', '14506 options 0 0 0 0\n14652 mouse 50 45\n'
        '14654 menu 1 47 76\n14660 menu 1 47 60\n14666 menu 1 47 44\n'
        '14672 menu 4 220 92\n14682 menu 3 220 92\n14690 menu 1 65 158\n'
        '14733 menu 2 111 136\n14772 menu 1 120 196\n',
        14650, 14670, 14678, 14688, 14718, 14760, 14870, WIDE=1024, TALL=1024)
    assert word(before, 0xdc50) == 0x0101 and before[0xbf7c] == 1
    assert word(after, 0xdc50) == 0 and after[0xbf7c] == 0
    labels = []
    for f in (14670, 14678, 14688):
        with Image.open(root / f'screen.{f}.ppm') as image:
            labels.append(image.crop((528, 88, 648, 96)).tobytes())
    assert labels[0] != labels[1] and labels[0] == labels[2]
    assert word(dialog, 0xdbf0) == 112 and word(dialog, 0xdbf2) == 131
    assert word(returned, 0xdbf0) == 12 and word(returned, 0xc14c) == 0
    assert word(field, 0xe004) == 0x6d0c and field[0xbf7c] == 0


def startup(root):
    run(root, 2242, SAVE_AT='2240:title')
    # Clicking Options overrules a pointer parked at Start. The mission-only
    # rows must be inert. Two clicks in one frame type two separate letters.
    typed, back = replay(root, 'title', '2242 mouse 160 162\n2248 menu 1 160 171\n'
                         '2350 menu 1 65 158\n2366 menu 1 105 139\n'
                         '2430 menu 1 110 62\n2430 menu 1 86 80\n2485 menu 1 109 197\n',
                         2480, 2560)
    assert b'BK\0' in typed[0xff00:]
    assert word(back, 0xdbf0) == 12
    run(root, 1080, REPLAY=RECORDINGS / 'level1atredis.txt', SAVE_AT='1075:house')
    hover, chosen = replay(root, 'house', '1078 mouse 233 94\n1086 menu 1 158 87\n', 1083, 1220)
    assert word(hover, 0xbef8) == 208 and not word(hover, 0xbf02)
    assert word(chosen, 0xbef8) == 120 and word(chosen, 0xe004) == 0x4724
    run(root, 1210, REPLAY=RECORDINGS / 'level1atredis.txt', SAVE_AT='1205:question')
    no, picker = replay(root, 'question', '1304 mouse 234 176\n1310 menu 1 200 143\n'
                        '1321 menu 1 213 198\n', 1315, 1410)
    assert word(no, 0xa62c) == 296 and word(picker, 0xe004) == 0x4500


with tempfile.TemporaryDirectory() as work:
    for check in (catalog, options, starport, startup):
        check(Path(work))
        print(f'Direct mouse input passed for {check.__name__}.')
