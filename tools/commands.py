"""Decode the six command streams used by the title screen ($0418D4)."""
from dataclasses import dataclass
import struct

# Command words are byte offsets, not element numbers. These lengths
# follow the increments of A2 in each handler. $30 consumes a C string.
WORDS = {
    0x02: 1, 0x04: 1, 0x06: 1, 0x08: 0, 0x0a: 1, 0x0c: 2,
    0x0e: 0, 0x10: 2, 0x12: 1, 0x14: 0, 0x16: 2, 0x18: 1,
    0x1a: 0, 0x1c: 0, 0x1e: 0, 0x20: 0, 0x22: 3, 0x24: 0,
    0x26: 2, 0x28: 0, 0x2a: 0, 0x2c: 2, 0x2e: 0, 0x32: 0, 0x34: 0,
}


@dataclass(frozen=True)
class Command:
    pc: int
    opcode: int
    handler: int
    end: int
    loop: int | None


def streams(rom):
    starts = struct.unpack_from(">8I", rom, 0x4190e)
    for index, start in enumerate(starts):
        if not start:
            continue
        limit = min((p for p in starts if p > start), default=0x42946)
        pc, loop = start, None
        commands = []
        while pc + 2 <= limit:
            op, = struct.unpack_from(">H", rom, pc)
            if op == 0:
                yield index, commands
                break
            if op == 0x30:
                end = (rom.index(0, pc + 2, limit) + 2) & ~1
            elif op == 0x0c:
                # This handler loads an absolute pointer instead of advancing.
                # No stream in the European ROM uses it.
                raise ValueError(f"unexpected stream redirection at {pc:06X}")
            elif op in WORDS:
                end = pc + 2 + 2 * WORDS[op]
            else:
                raise ValueError(f"unknown command {op:04X} at {pc:06X}")
            if op in (0x08, 0x12):
                loop = end  # A5, shared by the two kinds of loop
            repeat = loop if op in (0x0a, 0x14) else None
            offset, = struct.unpack_from(">h", rom, 0x4192e + op)
            commands.append(Command(pc, op, 0x4192e + offset, end, repeat))
            pc = end
        else:
            raise ValueError(f"unterminated stream {index}")


def verify(rom, audit, output):
    """Check handler PCs, loop backs, return values and stream boundaries."""
    import csv
    from collections import Counter

    decoded = dict(streams(rom))
    assert {i: len(cmds) for i, cmds in decoded.items()} == {
        0: 15, 1: 20, 3: 132, 5: 134, 6: 205, 7: 6,
    }
    lookup = {(i, cmd.pc): cmd for i, cmds in decoded.items() for cmd in cmds}
    hits = Counter()
    choices = []
    stream = expected = None
    for line in audit.read_text().splitlines():
        kind, *args = line.split()
        if kind == "MENU":
            choices.append(int(args[0]))
        elif kind == "STREAM":
            if stream is not None:
                assert expected == decoded[stream][-1].end, line
            stream, expected = int(args[0]), int(args[1], 16)
            assert expected == decoded[stream][0].pc, line
        elif kind == "CMD":
            i = int(args[0])
            pc, handler, next_pc, result = (int(v, 16) for v in args[1:])
            assert (i, pc) == (stream, expected), line
            cmd = lookup[i, pc]
            assert handler == cmd.handler and result == 0, line
            assert next_pc in (cmd.end, cmd.loop), line
            hits[i, pc] += 1
            expected = next_pc
    # The last playback may still be in progress at the frame limit.
    assert choices[:2] == [2, 3]
    assert hits.keys() == lookup.keys(), lookup.keys() - hits.keys()
    with output.open("w") as out:
        writer = csv.writer(out)
        writer.writerow(["stream", "pc", "opcode", "handler", "end", "loop", "calls"])
        for (i, pc), cmd in lookup.items():
            writer.writerow([i, f"{pc:06X}", f"{cmd.opcode:02X}", f"{cmd.handler:06X}",
                             f"{cmd.end:06X}", f"{cmd.loop:06X}" if cmd.loop else "", hits[i, pc]])
    print(f"Both menu paths, {len(decoded)} streams, {len(hits)} commands, {sum(hits.values())} returns verified")
