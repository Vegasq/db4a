"""Compare the optional gameplay overlay with stock and a default port replay."""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image, ImageChops


FRAMES = (1000, 3500, 4500, 7500, 12500, 14500, 16500)
GREEN, EMPTY, SPICE = (102, 238, 136), (64, 56, 54), (102, 204, 255)


def replay(root, rom, tag, width):
    prefix = root / tag
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    env.update(DB4A_CONF=str(root/'empty.conf'), DB4A_WIDE=str(width), DB4A_TALL='224',
               DB4A_MOUSE='0', DB4A_PLACE_SCROLL='1', DB4A_SKIPINTRO='0',
               DB4A_REPLAY='data/recordings/level1atredis.txt', DB4A_RAMDUMP='1',
               DB4A_SHOTS=','.join(map(str, FRAMES)), DB4A_PPM=str(prefix),
               DB4A_SAVE_AT=f'14510:{prefix}.state')
    binary = 'build/db4a-port'
    if tag == 'stock':
        binary = 'build/db4a'
        env.update(DB4A_NATIVE='0', DB4A_DRIVER='stock', DB4A_UNIT_BARS='0')
    elif tag == 'bars':
        if width == 320:
            env.update(DB4A_CONF=str(root/'enabled.conf'))
        else:
            env.update(DB4A_UNIT_BARS='1')
    proc = subprocess.run([binary, *([] if tag != 'stock' else [rom]), '16501'], env=env, text=True,
                          capture_output=True, check=True, timeout=180)
    assert 'invariants        : all clean' in proc.stdout, proc.stderr[-500:]


def check(root, rom, width):
    (root/'enabled.conf').write_text('unit_bars = yes\n')
    for tag in ('stock', 'default', 'bars'):
        replay(root, rom, tag, width)
    for suffix in ['state', *(f'{n}.ram' for n in FRAMES)]:
        expected = (root/f'stock.{suffix}').read_bytes()
        for tag in ('default', 'bars'):
            assert (root/f'{tag}.{suffix}').read_bytes() == expected, (width, tag, suffix)
    for n in FRAMES:
        stock = root/f'stock.{n}.ppm'
        assert (root/f'default.{n}.ppm').read_bytes() == stock.read_bytes()
        with Image.open(stock) as base, Image.open(root/f'bars.{n}.ppm') as shown:
            assert shown.size == (width, 224)
            box = ImageChops.difference(base, shown).getbbox()
            if n in (1000, 16500):
                assert not box, (width, n, box)
                continue
            assert box and box[2] <= width-80, (width, n, box)
            if n == 4500:  # scrolling, one-pixel vertical SAT delay
                assert box == (width-122, 27, width-108, 31), box
            if n == 14500:
                def gauge(left, y):
                    return [shown.getpixel((left+width-400+i, y)) for i in range(1, 13)]
                # Full harvester health, 24 units of cargo and a 12/20 soldier.
                assert gauge(150, 83) == [GREEN]*12
                assert gauge(150, 86) == [SPICE]*3 + [EMPTY]*9
                assert gauge(90, 133) == [GREEN]*8 + [EMPTY]*4
    print(f'{width}x224 stock, default and overlay RAM and save match across 16,501 frames')


if __name__ == '__main__':
    for width in (400, 320):
        with TemporaryDirectory(dir='build') as tmp:
            check(Path(tmp), sys.argv[1], width)
