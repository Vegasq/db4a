"""Check script encoding, then reconcile the emulator probes with the ROM."""
from collections import defaultdict
import csv
import json
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from emc import CALLBACKS, Instruction, decode, scripts

DESCRIPTORS = {"UNIT": 0xFFC1B0, "TEAM": 0xFFC1E0, "BUILD": 0xFFC1C8}
EXPECTED = {"UNIT": (2446, 53), "TEAM": (134, 12), "BUILD": (432, 14), "PLAYER": (66, 3)}


def check_encoding(rom):
    # Test every header, including ignored bits and signed byte precedence.
    for head in range(65536):
        words = (head, 0x80ff) if head & 0xe000 == 0x2000 else (head,)
        assert next(decode(words))[1].words() == words
    assert next(decode([0x6380]))[1] == Instruction(3, -128, "byte", 0x2000)
    try:
        list(decode([0x2300]))
    except ValueError as e:
        assert "truncated" in str(e)
    else:
        raise AssertionError("accepted a truncated operand")

    files = list(scripts(rom))
    assert {s.name: (len(s.instructions), len(s.callbacks)) for s in files} == EXPECTED
    for s in files:
        encoded = s.encode()
        assert encoded == rom[s.address:s.address+len(encoded)]
        for pc, ins in s.instructions.items():
            if ins.opcode in (0, 15):
                assert (ins.operand & 0x7fff) in s.instructions, (s.name, pc, ins)
            if ins.opcode == 17:
                assert (ins.operand & 31) < 31
    # 31 would index the first handler's MOVEQ instruction instead of an
    # offset. Do not extend the table just because the mask allows it.
    offset, = struct.unpack_from(">h", rom, 0x172a0 + 2*31)
    assert offset == 0x7000 and 0x172a0 + offset == 0x1e2a0
    print("Four EMC files round-tripped, all entry and branch boundaries verified")


def callback_vectors(rom, path):
    """Use each real callback instruction, including dormant script paths.
    PLAYER has no identified table and cannot supply an expected target."""
    with path.open("w") as out:
        for s in scripts(rom):
            if s.name not in CALLBACKS:
                continue
            data, _ = s.chunk(b"DATA")
            table = CALLBACKS[s.name]
            for pc, ins in s.instructions.items():
                if ins.opcode != 14:
                    continue
                slot = ins.operand & 255
                target, = struct.unpack_from(">I", rom, table + 4 * slot)
                print(f"{s.index:x} {data + 2*pc:x} {table:x} {slot:x} {target:x}", file=out)


def owners(mapping):
    """Walk each table arm to RTS. Follow both sides of branches, and
    continue after returning callbacks. Shared tails retain all owners."""
    found = defaultdict(set)
    for jump, prefix in (("016F40", "op"), ("01729C", "op17.")):
        for index, target in enumerate(mapping["tables"][jump]["targets"]):
            label = prefix + str(index)
            todo = [int(target, 16)]
            while todo:
                pc = todo.pop()
                if label in found[pc] or pc == 0x173e8:  # shared function epilogue
                    continue
                assert 0x16f84 <= pc < 0x173e8, (label, hex(pc))
                found[pc].add(label)
                size, mnemonic, arg = mapping["insns"][f"{pc:06X}"]
                op = mnemonic.split(".")[0]
                if op in ("jmp", "rts"):
                    assert op == "rts" or pc == 0x1729c
                    continue
                if op.startswith("b") and arg.startswith("$"):
                    todo.append(int(arg[1:], 16))
                    if op == "bra":
                        continue
                todo.append(pc + size)
    return found


def check_routes(rom, folder):
    files = {s.index: s for s in scripts(rom)}
    mapping = json.loads(Path("build/codemap.json").read_text())
    # The only known setup calls build a filename from one of three
    # stems. PLAYER has a directory record but no matching setup call.
    assert set(mapping["xrefs"]["016D30"]) == {"016C1E", "016C3C", "016C5A"}
    assert mapping["xrefs"]["016D7E"] == ["016D5E"]
    player = files[2]
    record = 0x52c24 + player.index * 8
    name_addr, = struct.unpack_from(">I", rom, record)
    assert player.name == "PLAYER" and rom.upper().count(b"PLAYER") == 1
    for ptr, where in [(name_addr, record), (player.address, record + 4)]:
        raw = struct.pack(">I", ptr)
        assert rom.count(raw) == 1 and rom.index(raw) == where
    by_table = {CALLBACKS[s.name]: s for s in files.values() if s.name in CALLBACKS}
    rows = [line.split() for line in (folder/"extended.audit").read_text().splitlines()]
    observed, descriptors, calls, helpers = set(), set(), {}, set()
    loaded = []
    for kind, *row in rows:
        if kind == "LOAD":
            ptr, desc, table = (int(v, 16) for v in row)
            name = rom[ptr:rom.index(0, ptr)].decode("ascii")
            assert (desc, table) == (DESCRIPTORS[name], CALLBACKS[name])
            loaded.append(name)
        elif kind == "M":
            pc = int(row[0], 16)
            if 0x16f84 <= pc < 0x173e8:
                observed.add(pc)
        elif kind == "CHUNK":
            helper, _, index, tag, d0, a0 = row
            s = files[int(index)]
            tag = bytes.fromhex(tag)
            address, size = s.chunk(tag)
            result = size if helper == "004A6C" else address
            assert int(d0, 16) == result, row
            if address:
                assert int(a0, 16) == address, row
            helpers.add((s.name, helper, tag))
        elif kind == "DESC":
            addr, text, data, order, nw, nd, table, flag = row
            s = by_table[int(table, 16)]
            assert int(addr, 16) == DESCRIPTORS[s.name] and int(text, 16) == 0
            assert (int(order, 16), int(nw)*2) == s.chunk(b"ORDR")
            assert (int(data, 16), int(nd)*2) == s.chunk(b"DATA")
            assert int(flag) == 1
            descriptors.add(s.name)
        elif kind == "CALL":
            table, slot, target, count = row
            s = by_table[int(table, 16)]
            assert int(slot) in s.callbacks
            calls[s.name, int(slot)] = (int(target, 16), int(count))
    assert loaded == ["UNIT", "TEAM", "BUILD"]
    assert len(helpers) == 15 and descriptors == DESCRIPTORS.keys()
    assert len(calls) == 60 and len({pc for pc, _ in calls.values()}) == 58
    assert sum(n for _, n in calls.values()) == 166654
    with (folder/"callbacks.csv").open("w") as out:
        writer = csv.writer(out)
        writer.writerow(["script", "slot", "target", "extended_calls"])
        for s in files.values():
            for i in sorted(s.callbacks):
                pc = n = ""
                if s.name in CALLBACKS:
                    ptr, = struct.unpack_from(">I", rom, CALLBACKS[s.name]+4*i)
                    actual, n = calls.get((s.name, i), (ptr, 0))
                    assert ptr == actual
                    pc = f"{ptr:06X}"
                writer.writerow([s.name, i, pc, n])

    labels = owners(mapping)
    assert len(observed) == 59 and observed <= labels.keys(), observed - labels.keys()
    with (folder/"interpreter.csv").open("w") as out:
        writer = csv.writer(out)
        writer.writerow(["block", "paths"])
        for pc in sorted(observed):
            writer.writerow([f"{pc:06X}", " ".join(sorted(labels[pc]))])
    print("15 chunk results, 3 descriptors, 60 callback slots and 59 handler blocks verified")


if __name__ == "__main__":
    data = Path(sys.argv[1]).read_bytes()
    check_encoding(data)
    if sys.argv[2:3] == ["--vectors"]:
        callback_vectors(data, Path(sys.argv[3]))
    elif len(sys.argv) > 2:
        check_routes(data, Path(sys.argv[2]))
