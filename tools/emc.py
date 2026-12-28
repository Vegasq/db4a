"""Read the cartridge's FORM/EMC2 scripts. All script positions are word indices."""
import argparse
from dataclasses import dataclass
from pathlib import Path
import struct

# Indexed by bits 12..8 of the instruction. Bit 15 selects a direct jump.
OPCODES = (
    "jump", "set_result", "push_result_or_frame", "push", "push",
    "push_var", "push_local", "push_arg", "pop_result_or_frame",
    "pop_var", "pop_local", "pop_arg", "drop", "reserve", "callback",
    "jump_if_zero", "unary", "binary", "return_value",
)
UNARY = ("logical_not", "negate", "complement")
BINARY = ("both", "either", "equal", "unequal", "lt", "le", "gt", "ge",
          "add", "sub", "mul", "div", "asr", "lsl", "and", "or", "mod", "xor")
CALLBACKS = {"UNIT": 0xFED20, "TEAM": 0xFECE4, "BUILD": 0x6B998}


def callback_tables(rom):
    """Bound each registered table using the next independent ROM reference.

    The supplied script files call a strict subset of these slots. There
    is no corresponding registration for PLAYER in the known loader.
    """
    for name, site, limit, op in (("BUILD", 0x16c4a, 0xdb94, 0x43f9),
                                  ("TEAM", 0x16c2c, 0x16c0e, 0x4879),
                                  ("UNIT", 0x16c0e, 0x45e64, 0x49f9)):
        push, start = struct.unpack_from(">HI", rom, site)
        next_op, end = struct.unpack_from(">HI", rom, limit)
        if (push != 0x4879 or start != CALLBACKS[name] or next_op != op
                or end <= start or (end-start) % 4 or end-start > 1024):
            raise ValueError(f"invalid {name} callback bounds")
        yield name, start, struct.unpack_from(f">{(end-start)//4}I", rom, start)


@dataclass(frozen=True)
class Instruction:
    opcode: int
    operand: int
    form: str
    unused: int = 0

    def words(self):
        if self.form == "jump":
            return (0x8000 | self.operand,)
        head = self.opcode << 8 | self.unused
        if self.form == "byte":
            return (0x4000 | head | (self.operand & 255),)
        if self.form == "word":
            return (0x2000 | head, self.operand)
        if self.form == "none":
            return (head,)
        raise ValueError(self.form)

    def describe(self):
        op, arg = self.opcode, self.operand
        name = OPCODES[op] if op < len(OPCODES) else "stop"
        if op == 16 and 0 <= arg < len(UNARY):
            name += "." + UNARY[arg]
        if op == 17 and (arg & 31) < len(BINARY):
            name += "." + BINARY[arg & 31]
        return f"{op:02d} {name:<22} {arg:6d}  {self.form}"


def decode(words):
    pc = 0
    while pc < len(words):
        start = pc
        head = words[pc]
        pc += 1
        op = head >> 8 & 31
        if head & 0x8000:
            ins = Instruction(0, head & 0x7FFF, "jump")
        elif head & 0x4000:
            ins = Instruction(op, (head & 255) - 256 * bool(head & 128), "byte", head & 0x2000)
        elif head & 0x2000:
            if pc >= len(words):
                raise ValueError(f"truncated operand at word {start}")
            ins = Instruction(op, words[pc], "word", head & 255)
            pc += 1
        else:
            ins = Instruction(op, 0, "none", head & 255)
        yield start, ins


@dataclass(frozen=True)
class Script:
    index: int
    name: str
    address: int
    order: tuple
    instructions: dict

    @property
    def callbacks(self):
        return {ins.operand & 255 for ins in self.instructions.values() if ins.opcode == 14}

    def chunk(self, tag):
        """Payload address and byte count for the two even-sized chunks."""
        if tag == b"ORDR":
            return self.address + 20, 2 * len(self.order)
        if tag == b"DATA":
            size = 2 * sum(len(ins.words()) for ins in self.instructions.values())
            return self.address + 28 + 2 * len(self.order), size
        return 0, 0

    def encode(self):
        def chunk(tag, words):
            return tag + struct.pack(f">I{len(words)}H", len(words)*2, *words)
        words = [w for ins in self.instructions.values() for w in ins.words()]
        body = chunk(b"ORDR", self.order) + chunk(b"DATA", words)
        return b"FORM" + struct.pack(">I", len(body)+12) + b"EMC2" + body + b"\xff"*4

    def listing(self, rom):
        yield f"{self.name}.EMC   directory {self.index}   ROM ${self.address:06X}"
        yield "ORDR  " + " ".join(str(n) for n in self.order)
        base = CALLBACKS.get(self.name)
        for pc, ins in self.instructions.items():
            suffix = ""
            if ins.opcode == 14 and base is not None:
                target, = struct.unpack_from(">I", rom, base+4*(ins.operand & 255))
                suffix = f"  -> ${target:06X}"
            yield f"{pc:5d}  {ins.describe()}{suffix}"


def scripts(rom):
    # One-based index, see the $52C24 + index*8 lookup in $004A6C.
    index = 0
    while True:
        index += 1
        key, start = struct.unpack_from(">II", rom, 0x52C24+8*index)
        if not key:
            return
        filename = rom[key:rom.index(b"\0", key)].decode("ascii")
        if not filename.endswith(".EMC"):
            continue
        form, size, fmt = struct.unpack_from(">4sI4s", rom, start)
        end = start + size
        if (form, fmt) != (b"FORM", b"EMC2") or rom[end:end+4] != b"\xff"*4:
            raise ValueError(f"bad FORM at {start:#x}")
        pos = start + 12
        chunks = {}
        for expected in (b"ORDR", b"DATA"):
            tag, length = struct.unpack_from(">4sI", rom, pos)
            pos += 8
            if tag != expected or length % 2 or pos + length > end:
                raise ValueError(f"bad {expected!r} in {filename}")
            chunks[tag] = struct.unpack_from(f">{length//2}H", rom, pos)
            pos += length
        code = dict(decode(chunks[b"DATA"]))
        if pos != end or not set(chunks[b"ORDR"]) <= code.keys():
            raise ValueError(f"bad chunk or entry boundary in {filename}")
        yield Script(index, filename[:-4], start, chunks[b"ORDR"], code)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, default=Path("build/emc"))
    args = parser.parse_args()
    rom = args.rom.read_bytes()
    args.output.mkdir(exist_ok=True, parents=True)
    for script in scripts(rom):
        data = script.encode()
        if data != rom[script.address:script.address+len(data)]:
            raise ValueError(f"round trip failed for {script.name}")
        (args.output / (script.name+".txt")).write_text("\n".join(script.listing(rom))+"\n")
        print(script.name, len(script.instructions), "instructions,",
              len(script.callbacks), "callback indices, byte-identical")
