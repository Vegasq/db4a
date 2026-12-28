"""Differentially step each mapped jump selector, including repeated slots."""
import csv
import json
import os
from pathlib import Path
import re
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from indirect import register_slots, selectors


def exercise(path, out):
    rom = path.read_bytes()
    mapping = json.loads(Path('build/codemap.json').read_text())
    blocks = {int(a, 16) for a in re.findall(r'^static uint32_t blk_([0-9A-F]{6})',
                                             Path('src/gen/blocks.c').read_text(), re.M)}
    cases = list(selectors(rom, mapping, blocks))
    assert len(cases) == 537 and len({site for _, site, *_ in cases}) == 52
    slots = list(register_slots(rom, mapping, blocks))
    assert len(slots) == 138 and all(dst in blocks for _, _, _, _, dst, _ in slots)
    inputs = ''.join(f'{src:06X} {site:06X} {index} {addr:06X}\n'
                     for src, site, index, _, _, addr in cases+slots)
    env = {k: v for k, v in os.environ.items() if not k.startswith('DB4A_')}
    proc = subprocess.run(['build/test_unit', path, '--dispatch'], input=inputs, text=True,
                          capture_output=True, timeout=30, env=dict(env, DB4A_NATIVE='check'))
    assert proc.returncode == 0 and f'{len(cases)+len(slots)} calls checked, 0 mismatched' in proc.stderr, (
        proc.stderr[-600:])
    expected = [f'{site:06X} {i} {target:06X}' for _, site, i, _, target, _ in cases+slots]
    actual = proc.stdout.splitlines()
    assert len(actual) == len(expected)
    for exp, got in zip(expected, actual):
        assert exp == got, (exp, got)
    with out.open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['block', 'instruction', 'selector', 'kind', 'target', 'table'])
        for src, site, index, kind, dst, addr in cases+slots:
            writer.writerow([f'{src:06X}', f'{site:06X}', index, kind, f'{dst:06X}', f'{addr:06X}'])
    print(f'{len(cases)} selectors at 52 table jumps matched stock. '
          f'{len({(s, d) for s, _, _, _, d, _ in cases})} distinct source and target pairs. '
          f'{len(slots)} additional DMA, footprint, title and EMC slots checked.')


if __name__ == '__main__':
    exercise(Path(sys.argv[1]), Path('build/dispatch-selectors.csv'))
