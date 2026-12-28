"""A live campaign retry using only the pad and the original recording."""
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from check_driver import compare, evidence
from replay_corpus import launch, observations
from decomp_report import checked_steps, LEAVES, RETRY_DIGEST

ROUTE = Path('data/recordings/level1atredis.txt')
OUT = Path('build/mission-retry')
MODES = ('stock', 'port', 'shadow')
SHOTS = (19000, 48000, 74000, 95000, 95500, 96700, 97500, 99000, 102000, 104999)


def replay(rom, folder, mode):
    prefix = folder / mode
    settings = dict(DB4A_WIDE='320', DB4A_HOLD='8',
                    DB4A_PRESS=','.join(f'{f}:b' for f in range(95040, 100000, 150)),
                    DB4A_SAVE_AT=f'95000:{prefix}.state',
                    DB4A_SEEDS=str(OUT / (mode + '.unknown')))
    if mode == 'shadow':
        settings.update(DB4A_DRIVER='check',
                        DB4A_DRIVER_LOG=str(OUT / (ROUTE.stem + '.shadow.driver')))
    return launch(rom, ROUTE, mode, prefix, 105000, SHOTS, OUT, settings=settings)


def test(rom, folder):
    marker = OUT / 'verified.sha256'
    marker.write_text('')
    # Each executable boots independently and receives the same inputs.
    with ThreadPoolExecutor(max_workers=3) as pool:
        stock, port, shadow = list(pool.map(lambda m: replay(rom, folder, m), MODES))
    lines = stock[1]
    state = observations(lines)
    assert 'NATIVE 0 0' in lines and port == shadow
    assert port[0] == stock[0] and observations(port[1]) == state
    raw = ''.join(row+'\n' for row in sorted(state) if row.startswith(('M ', 'Z ')))
    assert sha256(raw.encode()).hexdigest() == RETRY_DIGEST
    visits = Counter()
    for row in state:
        if row.startswith('M '):
            _, src, _, count = row.split()
            visits[int(src, 16)] += int(count)
    assert checked_steps(OUT / (ROUTE.stem + '.shadow.err')) == visits
    # Win statistics advance the stage. A later loss runs the other
    # dialog and score path before reloading the current scenario.
    assert visits[0x22b8c] == visits[0x22bfe] == visits[0x22c84] == 1
    assert visits[0x22c88] == visits[0x125de] == visits[0x125f0] == 2
    assert visits[0x264f4] == 3 and not visits[0x126be]
    units = {int(pc, 16): int(n) for _, pc, n in
             (r.split() for r in port[1] if r.startswith('UNIT '))}
    vm = sum(n for pc, n in visits.items() if 0x16e78 <= pc <= 0x173e8)
    callbacks = sum(visits[pc] for pc in LEAVES)
    assert f'NATIVE {vm} {callbacks}' in port[1]
    assert sum(units.values()) + vm + callbacks == sum(visits.values())
    assert all(visits[pc] == n for pc, n in units.items())
    for mode in MODES[1:]:
        compare(folder/'stock.state', folder/(mode+'.state'))
        for frame in SHOTS:
            for ext in ('ram', 'ppm'):
                suffix = f'.{frame}.{ext}'
                compare(folder/('stock'+suffix), folder/(mode+suffix))
    # At defeat we have no buildings. The retry request is consumed
    # without advancing the stage. The player has buildings again.
    for frame, buildings, pending in ((95000, False, 0), (96700, False, 1), (99000, True, 0)):
        ram = (folder/f'stock.{frame}.ram').read_bytes()
        def word(a):
            return int.from_bytes(ram[a:a+2], 'big')
        assert len(ram) == 65536 and word(0xc050) == 1 and word(0xc04c) == 2
        assert bool(word(0xdbee)) == buildings and word(0xc14c) == pending and word(0xc19c) == 1
    driver = OUT / (ROUTE.stem + '.shadow.driver')
    compare(driver, OUT / (ROUTE.stem + '.port.driver'))
    metrics, _ = evidence(driver)
    assert metrics['steps'] == sum(int(r.split()[-1]) for r in state if r.startswith('Z '))
    marker.write_text(sha256((OUT / (ROUTE.stem + '.stock.audit')).read_bytes()).hexdigest()+'\n')
    print(f"Campaign retry matched stock for {sum(visits.values())} 68000 steps at {len(visits)} PCs, "
          f"{metrics['steps']} driver steps and {metrics['events']} accesses, "
          f"{len(SHOTS)} picture and RAM pairs and the save at frame 95000.")


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=OUT) as tmp:
        test(sys.argv[1], Path(tmp))
