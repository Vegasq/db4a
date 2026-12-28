"""Static sources of 68000 indirect destinations and independent edge evidence.

All offsets refer to the European cartridge. These are candidate paths for
review. The engine never limits or redirects a register transfer using them.
"""
from bisect import bisect_right
from collections import Counter, defaultdict
import csv
from dataclasses import dataclass
import struct

from emc import callback_tables, scripts


def word(rom, pc):
    return struct.unpack_from('>H', rom, pc)[0]


def signed(rom, pc):
    return struct.unpack_from('>h', rom, pc)[0]


def long(rom, pc):
    return struct.unpack_from('>I', rom, pc)[0]


def source_blocks(mapping, blocks):
    """Map the address of each transfer instruction to its enclosing block."""
    starts = sorted(blocks)
    result = {}
    for key in [*mapping['tables'], *(pc for pc, _ in mapping['indirect'])]:
        site = int(key, 16)
        source = starts[bisect_right(starts, site)-1]
        pc = source
        while pc < site:
            pc += mapping['insns'][f'{pc:06X}'][0]
        if pc != site or mapping['insns'][key][1] not in ('jsr', 'jmp'):
            raise ValueError(f'no source block at transfer {site:06X}')
        result[site] = source
    if len(result) != len(set(result.values())):
        raise ValueError('multiple indirect transfers in one block')
    return result


def selectors(rom, mapping, blocks):
    """Retain the selector index even when many entries have the same exit."""
    sources = source_blocks(mapping, blocks)
    for pc, record in sorted(mapping['tables'].items()):
        site, base = int(pc, 16), int(record['table'], 16)
        kind = record['kind']
        for index, key in enumerate(record['slots'] or record['targets']):
            dst = int(key, 16)
            if kind == 'OFFSET':
                expect = base + signed(rom, base + 2*index)
            elif kind == 'CONSTANT':
                # MOVEA.L #target,A2 / SUBA.L #site,A2 / JMP (PC,A2.L).
                expect = site + long(rom, site-10) - long(rom, site-4)
            else:
                expect = base + index * (4 if kind == 'BRA_W' else 2)
            if dst != expect or dst not in blocks:
                raise ValueError(f'invalid {kind} selector {index} at {pc}')
            yield sources[site], site, index, kind, dst, base


def register_slots(rom, mapping, blocks):
    """Pointer tables whose exits are register calls in the raw code map."""
    sources = source_blocks(mapping, blocks)
    for site, addr, n, kind in [(0x87a, 0x8ac, 5, 'DMA'), (0x19fe4, 0x714e6, 3, 'FOOTPRINT')]:
        for i in range(n):
            yield sources[site], site, i, kind, long(rom, addr+4*i), addr
    for name, addr, targets in callback_tables(rom):
        for i, dst in enumerate(targets):
            yield sources[0x171e0], 0x171e0, i, name, dst, addr
    # Offset zero terminates a command stream before the dispatch.
    base = 0x4192e
    for i in range(1, 27):
        yield sources[0x41900], 0x41900, i, 'TITLE', base + signed(rom, base+2*i), base


@dataclass(frozen=True)
class Source:
    role: str
    evidence: str
    candidates: frozenset
    examples: frozenset


def register_sources(rom, mapping, blocks):
    """Trace inputs to the 30 register transfers, including register returns.

    Candidates come from code/data only. Additional constants used by
    synthetic unit fixtures are recorded as examples, never as call sites.
    """
    sources = {}
    dispatch = dict(mapping['indirect'])
    tables = defaultdict(set)
    for _, site, _, _, dst, _ in register_slots(rom, mapping, blocks):
        tables[site].add(dst)

    def add(sites, opcode, role, evidence, targets=(), examples=()):
        for site in sites:
            if site in sources or word(rom, site) != opcode or f'{site:06X}' not in dispatch:
                raise ValueError(f'unrecognized transfer at {site:06X}')
            candidates = frozenset(targets)
            if candidates - blocks:
                raise ValueError(f'unmapped destination from {site:06X}')
            sources[site] = Source(role, evidence, candidates, frozenset(examples))

    def relative(pc, opcode):
        if word(rom, pc) != opcode:
            raise ValueError(f'expected PC-relative operand at {pc:06X}')
        return pc + 2 + signed(rom, pc+2)

    def resumes(pc):
        # Include a caller's continuation only for direct calls. Unlike
        # BSR/JSR, an ordinary branch does not push its next PC.
        result = set()
        for site in mapping['xrefs'][f'{pc:06X}']:
            n, op, _ = mapping['insns'][site]
            if op == 'jsr' or op.startswith('bsr'):
                result.add(int(site, 16)+n)
        return result

    for site, address in [(0x612, 0xe012), (0x6b4, 0xe012), (0x76c, 0xe012),
                          (0xf4c, 0xe422), (0x181a, 0xe002)]:
        if long(rom, site-8) != 0x20380000 + address or word(rom, site-2) != 0x2040:
            raise ValueError(f'changed RAM hook at {site:06X}')
    add([0x612, 0x6b4, 0x76c], 0x4e90, 'palette hook',
        'RAM FFE012, no direct writer found', examples=[0x4500, 0x433c])
    add([0xf4c], 0x4e90, 'input hook',
        'RAM FFE422, no direct writer found', examples=[0x47d2])
    for _, _, operands in mapping['insns'].values():
        if any(operands.endswith(', $' + addr + signedness)
               for addr, signedness in [('e012', '.w'), ('e422', '.w'),
                                         ('ffe012', '.l'), ('ffe422', '.l')]):
            raise ValueError('review a new direct hook assignment')

    # The VBlank owner may be restored through $4792. Direct installs
    # give a lower bound, not all values that might reach RAM.
    handlers = set()
    for pc in (0x461a, 0x4922, 0x4d06, 0x4d3a, 0x81b6, 0x8efe, 0x2603e, 0x26460):
        if word(rom, pc) != 0x21fc or word(rom, pc+6) != 0xe002:
            raise ValueError(f'changed VBlank install at {pc:06X}')
        handlers.add(long(rom, pc+2))
    for pc in (0x13124, 0x17c12):
        if word(rom, pc) != 0x41f9 or long(rom, pc+6) != 0x21c8e002:
            raise ValueError(f'changed VBlank address at {pc:06X}')
        handlers.add(long(rom, pc+2))
    if word(rom, 0x26a28) != 0x2ebc or long(rom, 0x26a30) != 0x4792:
        raise ValueError('changed mission VBlank installation')
    handlers.add(long(rom, 0x26a2a))
    add([0x181a], 0x4e90, 'VBlank handler', 'RAM FFE002, direct installs and 004792',
        handlers, [0x6712])
    add([0x87a], 0x4ed4, 'DMA command', 'Five longwords at 0008AC', tables[0x87a])
    add([0x2728, 0x275c, 0x278e], 0x4e92, 'diagnostic character',
        'A2 set by LEA at 002700 before BSR 00270A', [relative(0x2700, 0x45fa)])

    for sites, addresses, role in [([0x776c, 0x77c4, 0x7818], (0x78f8, 0x7906, 0x792a, 0x7938), 'column'),
                                   ([0x7870, 0x78c8], (0x7962, 0x7970, 0x7994, 0x79a2), 'row')]:
        add(sites, 0x4e95, f'scroll {role}', 'A5 selected by the two plane passes',
            [relative(pc, 0x4bfa) for pc in addresses])
    if word(rom, 0x115c2) != 0x205f or word(rom, 0x49b4a) != 0x205f:
        raise ValueError('changed stack continuation')
    add([0x115cc], 0x4ed0, 'distance return', 'A0 popped at 0115C2', resumes(0x115c2))
    add([0x12b30, 0x12b88, 0x12bb8, 0x12be2, 0x12c92], 0x4e92, 'route cost',
        'PEA at 0453F8 passed to 012AAE as frame +18', [relative(0x453f8, 0x487a)])
    add([0x12df6, 0x12f2a, 0x12fda], 0x4e93, 'detour cost',
        'Same callback forwarded to 012D5A and 012E62', [relative(0x453f8, 0x487a)])
    for pc in (0x19cca, 0x19cf0, 0x19d10):
        if long(rom, pc+2) != 0x714e6:
            raise ValueError(f'changed footprint callback at {pc:06X}')
    add([0x19fe4], 0x4e92, 'footprint', 'Three longwords at 0714E6', tables[0x19fe4])
    add([0x171e0], 0x4e90, 'EMC', 'Registered UNIT, TEAM and BUILD tables', tables[0x171e0])
    add([0x41900], 0x4eb0, 'title command', '26 signed offsets at 04192E', tables[0x41900])

    positive = relative(0x49b18, 0x41fa)
    quotient = resumes(0x49b42) | {positive, relative(0x49b3c, 0x41fa)}
    # The only signed callers divide a fixed-point direction by a signed
    # word, or an extended price by 100. In either case |D0| <= 32768.
    # Neither caller can take the wide divisor path to $049BB4.
    if (resumes(0x49b42) != {0x1999a, 0x2737c}
            or rom[0x1997e:0x19994] != bytes.fromhex('48c1 48c0 e188 c340 600c 7801 4a40 670e 48c0 48c1 e189')
            or word(rom, 0x27374) != 0x7064
            or rom[0x49b4c:0x49b56] != bytes.fromhex('4840 3240 4840 3409 6620')):
        raise ValueError('review division operand widths')
    if positive != long(rom, 0x49c04) or long(rom, 0x49c0a) != 0x49c0e:
        raise ValueError('changed remainder correction')
    remainder = {positive, relative(0x49c28, 0x41fa), relative(0x49c62, 0x41fa)}
    # BACK in unit_fixture.h is the synthetic caller, not an entry point.
    add([0x49b60, 0x49b74], 0x4ed0, 'quotient continuation',
        'A0 popped at 049B4A or set by 049B18 / 049B3C', quotient, [0x1234])
    add([0x49bb4], 0x4ed0, 'wide division continuation',
        'A0 set before 049B76, signed callers have word divisors',
        remainder, [0x1234, relative(0x49b3c, 0x41fa)])
    add([0x49c5e], 0x4ed0, 'remainder continuation',
        'A0 selected by 049BFC / 049C28 / 049C60', remainder)
    if set(sources) != {int(k, 16) for k in dispatch}:
        raise ValueError('unclassified register site')
    return sources


def fixture_edges(path, checked):
    """Reject incomplete dumps, even when every source PC appears."""
    edges = Counter()
    totals = Counter()
    with path.open() as f:
        for line in f:
            a, b, n = line.split()
            src, dst, count = int(a, 16), int(b, 16), int(n)
            if (src, dst) in edges or count <= 0:
                raise ValueError(f'invalid fixture edge in {path}')
            edges[src, dst] = count
            totals[src] += count
    if totals != checked:
        raise ValueError(f'fixture edges disagree with checked calls in {path}')
    return edges


def checked_selectors(path, cases):
    """The file written only after a successful differential selector sweep."""
    with path.open(newline='') as f:
        got = list(csv.reader(f))
    expected = [['block', 'instruction', 'selector', 'kind', 'target', 'table']]
    expected.extend([f'{src:06X}', f'{site:06X}', str(i), name, f'{dst:06X}', f'{base:06X}']
                    for src, site, i, name, dst, base in cases)
    if got != expected:
        raise ValueError(f'rerun make check-indirect, selector results disagree in {path}')


def dispatch_evidence(out, rom, mapping, blocks, fixture, selector_path, edges, slots):
    """Keep three experiments separate. A single-step selector sweep does
    not execute a callee. Fixtures can use arbitrary return addresses. Only
    gameplay edges show actual use on one of the recorded routes.
    """
    srcs = source_blocks(mapping, blocks)
    sources = register_sources(rom, mapping, blocks)
    indexed = list(selectors(rom, mapping, blocks))
    registers = list(register_slots(rom, mapping, blocks))
    checked_selectors(selector_path, indexed + registers)
    sweep = Counter((src, dst) for src, _, _, _, dst, _ in indexed + registers)
    for pc, record in mapping['tables'].items():
        targets = record['slots'] or record['targets']
        sources[int(pc, 16)] = Source('indexed jump', f"{record['kind']} at {record['table']}",
                                      frozenset(int(t, 16) for t in targets), frozenset())

    # Slot identity matters for EMC. Several scripts share an implementation.
    script_refs = {s.name: s.callbacks for s in scripts(rom)}
    registered = set()
    emc = []
    for _, site, i, script, dst, base in registers:
        if site != 0x171e0:
            continue
        key = script, str(i), f'{dst:06X}'
        used = i in script_refs[script]
        if used:
            registered.add(key)
        emc.append([script, i, f'{base + 4*i:06X}', key[2], int(used), sum(slots.get(key, {}).values())])
    if slots.keys() - registered or len(registered) != sum(len(refs) for name, refs in script_refs.items()
                                                          if name != 'PLAYER'):
        raise ValueError('inconsistent resident script callback evidence')
    with (out / 'emc-tables.csv').open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['script', 'slot', 'pointer', 'target', 'script_reference', 'gameplay_calls'])
        writer.writerows(emc)
    print(f'{len(emc)} registered callback slots, {len(registered)} requested, '
          f'{len(slots)} seen in gameplay')

    observed = defaultdict(set)
    for src, dst in fixture.keys() | edges.keys():
        observed[src].add(dst)
    counts = Counter()
    with (out / 'dispatch-evidence.csv').open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['block', 'instruction', 'role', 'evidence', 'target', 'origin',
                         'checked_selectors', 'fixture_steps', 'gameplay_steps'])
        for site, src in sorted(srcs.items()):
            info = sources[site]
            if not info.candidates:
                writer.writerow([f'{src:06X}', f'{site:06X}', info.role, info.evidence, '', 'open', 0, 0, 0])
                counts['open'] += 1
            for dst in sorted(info.candidates | observed[src]):
                live = sum(edges.get((src, dst), {}).values())
                tests = fixture[src, dst]
                if dst in info.candidates:
                    origin = 'ROM'
                elif live:
                    origin = 'review'
                elif dst in info.examples:
                    origin = 'fixture'
                elif site == 0x1729c and dst == 0x1e2a0:
                    # VM invalid selector 31 reads the word after the offset
                    # table. The test inspects the resulting PC and stops.
                    origin = 'invalid selector'
                else:
                    origin = 'review'
                counts[origin] += 1
                if origin == 'ROM':
                    counts['selector'] += bool(sweep[src, dst])
                    counts['tested'] += bool(tests)
                    counts['live'] += bool(live)
                writer.writerow([f'{src:06X}', f'{site:06X}', info.role, info.evidence,
                                 f'{dst:06X}', origin, sweep[src, dst], tests, live])
    print(f"{counts['ROM']} candidate edges, {counts['selector']} stepped by selector, "
          f"{counts['tested']} in fixtures, {counts['live']} in gameplay, "
          f"{counts['open']} open RAM hooks, {counts['review']} unexplained observations")
    return counts
