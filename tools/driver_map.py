"""Reachability of the two Z80 programs uploaded by the European cartridge.

Usage: python3 tools/driver_map.py <rom>
The driver modifies code in RAM. Preserve the legal alternatives by address,
and treat the power-on RAM clear at $2C4 as a different program.
"""
import argparse
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
import csv
from z80scan import decode

UPLOAD = 0x294e
SIZE = 0x41d8 - UPLOAD
CLEAR = 0x2c4
CLEAR_SIZE = 38

# Stores at $2D4, $2DB and $2E2/$2E7 switch the sample entry. The setup
# at $13F6..$141F switches the two decoders and return at $2CF. $13DE
# activates the refill handler. $15F4 and $1613 change IX displacements.
ALTERNATIVES = {0x2b7: ('c9', 'd9'), 0x2b8: ('08',), 0x2c4: ('00',),
                0x2c5: ('00',), 0x2cf: ('00',), 0x302: ('00',)}
DISPLACEMENTS = {0x15f9, 0x1616}


@dataclass(frozen=True)
class Instruction:
    pc: int
    raw: bytes
    kind: str
    target: int | None

    @property
    def after(self):
        return self.pc + len(self.raw)

    def successors(self):
        if self.target is not None:
            yield self.target
        if self.kind not in ('jp', 'jr', 'ret', 'ed_ret', 'indirect', 'halt'):
            yield self.after


def discover(image, clear=False):
    ram = image.ljust(8192, b'\0')
    todo = [0] if clear else [0, 0x38]
    sites = {}
    while todo:
        pc = todo.pop()
        if pc in sites:
            continue
        if not 0 <= pc < len(image):
            raise ValueError(f'branch outside program to {pc:04X}')
        # $2B8 and $2C5 are the second bytes of jumps until overwritten.
        forms = [] if pc in (0x2b8, 0x2c5) else [ram]
        for raw in ALTERNATIVES.get(pc, ()):
            op = bytes.fromhex(raw)
            forms.append(ram[:pc] + op + ram[pc+len(op):])
        # The final clear instruction writes JP (HL) at the address in HL.
        if clear and pc == 0:
            forms.append(b'\xe9' + ram[1:])
        sites[pc] = []
        for memory in forms:
            n, kind, dst = decode(memory, pc)
            if n < 1 or pc+n > len(image):
                raise ValueError(f'truncated instruction at {pc:04X}')
            ins = Instruction(pc, memory[pc:pc+n], kind, dst)
            sites[pc].append(ins)
            todo.extend(ins.successors())
    used = {}
    for pc, forms in sorted(sites.items()):
        for ins in forms:
            for byte in range(pc, ins.after):
                if used.setdefault(byte, pc) != pc and byte not in (0x2b8, 0x2c5):
                    raise ValueError(f'unexpected overlapping instruction at {pc:04X}')
    return dict(sorted(sites.items())), set(used)


def programs(rom):
    for name, start, length in [('clear', CLEAR, CLEAR_SIZE), ('driver', UPLOAD, SIZE)]:
        data = rom[start:start+length]
        if len(data) != length:
            raise ValueError(f'truncated {name} program')
        sites, used = discover(data, name == 'clear')
        yield name, data, sites, used


def write_reports(rom, out):
    out.mkdir(parents=True, exist_ok=True)
    with (out/'sites.csv').open('w', newline='') as rows, (out/'data.csv').open('w', newline='') as gaps:
        table, ranges = csv.writer(rows), csv.writer(gaps)
        table.writerow(('program', 'pc', 'bytes', 'flow', 'target', 'changed'))
        ranges.writerow(('program', 'start', 'end_exclusive', 'size'))
        for name, data, sites, used in programs(rom):
            print(f'{name}  {len(sites)} instruction addresses, {sum(map(len, sites.values()))} forms, '
                  f'{len(used)} code bytes and {len(data)-len(used)} other bytes')
            for p, forms in sites.items():
                for ins in forms:
                    changed = 'offset' if p in DISPLACEMENTS else (
                        'opcode' if len(forms) > 1 or p in ALTERNATIVES else '')
                    target = '' if ins.target is None else f'{ins.target:04X}'
                    table.writerow([name, f'{p:04X}', ins.raw.hex(), ins.kind, target, changed])
            i = 0
            while i < len(data):
                if i in used:
                    i += 1
                    continue
                j = i+1
                while j < len(data) and j not in used:
                    j += 1
                ranges.writerow([name, f'{i:04X}', f'{j:04X}', j-i])
                i = j


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rom', type=Path)
    parser.add_argument('--output', type=Path, default=Path('build/driver'))
    args = parser.parse_args()
    write_reports(args.rom.read_bytes(), args.output)
