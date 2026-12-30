"""Check the visible map, native mouse targets and title with the largest view."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile

from PIL import Image, ImageChops

game = Path('build/db4a-port').resolve()
recording = Path('data/recordings/level1atredis.txt').resolve()


def run(root, frames, **options):
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    env.update(DB4A_CONF='test.conf', DB4A_SKIPINTRO='0', DB4A_RAMDUMP='1')
    env.update({'DB4A_' + key: str(value) for key, value in options.items()})
    result = subprocess.run([game, str(frames)], cwd=root, env=env,
                            capture_output=True, text=True, check=True, timeout=60)
    assert 'invariants        : all clean' in result.stdout


def pair(root, prefix, frame):
    path = root / f'{prefix}.{frame}'
    return Image.open(str(path) + '.ppm').convert('RGB'), Path(str(path) + '.ram').read_bytes()


def words(ram, addr):
    return struct.unpack_from('>hh', ram, addr)


def check(root):
    wide = dict(WIDE=1024, TALL=1024)
    run(root, 2242, SHOTS=2240, PPM='title', SAVE_AT='2240:title.state')
    run(root, 2242, SHOTS=2240, PPM='large', **wide)
    title, _ = pair(root, 'title', 2240)
    large, _ = pair(root, 'large', 2240)
    assert not ImageChops.difference(title, large.crop((352, 0, 672, 224))).getbbox()
    assert large.crop((0, 224, 1024, 1024)).getbbox() is None
    for y in (160, 168, 176):
        run(root, 15, LOAD='title.state', MOUSE_TARGET=f'512,{y+3}', SHOTS=2254,
            PPM='hover', **wide)
        _, ram = pair(root, 'hover', 2254)
        assert words(ram, 0xd70c) == (120, y)
    # A fresh process that loads a save must also restore the port's TH
    # output. Otherwise pressing A fails even with the right row highlighted.
    click = dict(PRESS='2248:a', HOLD=2, SHOTS=2370)
    run(root, 2372, MOUSE_TARGET='160,171', PPM='options', **click)
    run(root, 132, LOAD='title.state', MOUSE_TARGET='512,171', PPM='loaded', **click, **wide)
    options, _ = pair(root, 'options', 2370)
    loaded, _ = pair(root, 'loaded', 2370)
    assert ImageChops.difference(title, options).getbbox()
    assert not ImageChops.difference(options, loaded.crop((352, 0, 672, 224))).getbbox()
    print('Title and Options match 320x224, including a click after loading in a new process.')

    run(root, 6010, REPLAY=recording, SAVE_AT='6000:mission.state')
    for x, y in [(350, 700), (940, 83), (11, 1014), (512, 512)]:
        run(root, 85, LOAD='mission.state', MOUSE_TARGET=f'{x},{y}', SHOTS='6079,6080',
            SAVE_AT='6081:full.state', PPM='map', **wide)
        for f in (6079, 6080):
            screen, ram = pair(root, 'map', f)
            assert words(ram, 0xe3be) == (1216, 512)
            assert words(ram, 0xbf12) == (x - 704, y)
            cell = struct.unpack_from('>H', ram, 0xc240)[0]
            assert cell == (16 + y // 32) * 64 + 16 + x // 32, (x, y, cell)
            # This mission's base is southwest. The old scrolling tile rings
            # left a duplicate in the unexplored northeast after the jump.
            assert screen.crop((220, 600, 440, 742)).getbbox()
            if x == 350:
                assert screen.crop((704, 0, 940, 224)).getbbox() is None
    run(root, 25, LOAD='full.state', MOUSE_TARGET='230,110', WIDE=400, TALL=224,
        SHOTS=6100, PPM='restored')
    _, ram = pair(root, 'restored', 6100)
    assert words(ram, 0xe3ce) == (512, 1312)
    assert words(ram, 0xe3d2) == (592, 1216)
    print('Full map has one base. Cursor, selected cells and camera limits match across view changes.')

    # A large skirmish at maximum 16:9 zoom extends 1,500 game pixels
    # west of the original camera. Check both formerly letterboxed sides.
    (root / 'skirmish').write_text('2260 skirmish 26 2 1\n')
    run(root, 970, LOAD='title.state', REPLAY='skirmish', SAVE_AT='3190:big.state')
    for x in (103, 1733):
        run(root, 76, LOAD='big.state', WIDE=1820, TALL=1024, MOUSE_TARGET=f'{x},637',
            SHOTS=3260, PPM='wide')
        screen, ram = pair(root, 'wide', 3260)
        assert screen.size == (1820, 1024)
        assert words(ram, 0xe3d2) == (1532, 1696)
        assert words(ram, 0xbf12) == (x-1500, 637)
        cx, cy = words(ram, 0xe3be)
        assert words(ram, 0xc240)[0] == ((cy+637)//32)*64 + (cx-1500+x)//32
        assert screen.crop((275, 0, 390, 230)).getbbox()
    print('Wide skirmish camera and mouse cells match on both sides of the 4K view.')


with tempfile.TemporaryDirectory() as work:
    check(Path(work))
