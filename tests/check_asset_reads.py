"""Join observed standalone cartridge bus reads to the extracted parts."""
from collections import Counter
import csv
import json
import os
from pathlib import Path
import subprocess
import sys


def main(folder):
    path = Path('build/cartridge-reads.csv')
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    env.update(DB4A_ASSET_LOG=str(path), DB4A_WIDE='400', DB4A_TALL='224', DB4A_MOUSE='0',
               DB4A_SKIPINTRO='0', DB4A_PLACE_SCROLL='1', DB4A_REPLAY='data/recordings/level1atredis.txt')
    proc = subprocess.run(['build/asset-audit', 'build/db4a-stock.bin', '15000'], env=env,
                          capture_output=True, text=True, check=True, timeout=120)
    assert 'frames simulated  : 15000 ' in proc.stdout and 'invariants        : all clean' in proc.stdout
    assert 'excluded 1048064 checksum bytes' in proc.stderr, proc.stderr[-300:]
    parts = iter(json.loads((folder/'manifest.json').read_text())['parts'])
    p = next(parts)
    distinct, groups, readers = Counter(), Counter(), {}
    previous = -1
    with path.open() as f:
        for row in csv.DictReader(f):
            a, pc, visits = int(row['address'], 16), row['reader'], int(row['visits'])
            assert a > previous and visits > 0
            previous = a
            while a >= p['start']+p['size']:
                p = next(parts)
            assert p['start'] <= a
            distinct[p['kind']] += 1
            groups[p['kind'], p['path'], pc] += 1
            if p['kind'] == 'm68k':
                readers[a] = (pc, visits)
    with Path('build/cartridge-parts.csv').open('w', newline='') as f:
        out = csv.writer(f)
        out.writerow(('kind', 'path', 'first_reader', 'distinct_bytes'))
        for key, count in groups.most_common():
            out.writerow((*key, count))
    print(f'{sum(distinct.values())} distinct bytes, {distinct["retained"]} unclassified, '
          f'{distinct["m68k"]} in mapped 68000 code')
    print('Code bytes and first readers', [(hex(a), *v) for a, v in readers.items()])
    assert readers == {0x16ba4+i: (f'{0x49eb6+2*i:06X}', 1) for i in range(5)}


if __name__ == '__main__':
    main(Path(sys.argv[1]))
