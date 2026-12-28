"""Westwood LCW streams as consumed by the 68000 at $C32.

Lengths and absolute positions within this stream are little endian. The
surrounding cartridge uses big endian headers. Copies may overlap.
"""
from collections import defaultdict, deque
from struct import pack


def decode(data, start, size=None):
    """Return the decoded payload and first byte after the 0x80 marker."""
    out = bytearray()
    p = start

    def take(n):
        nonlocal p
        if p < 0 or p + n > len(data):
            raise ValueError(f"truncated LCW stream at {p:#x}")
        p += n
        return data[p-n:p]

    def word():
        return int.from_bytes(take(2), 'little')

    while True:
        code = take(1)[0]
        if code == 0x80:
            if size is not None and len(out) != size:
                raise ValueError(f"LCW at {start:#x} yielded {len(out)} bytes, expected {size}")
            return bytes(out), p
        if code < 0x80:
            n = 3 + (code >> 4)
            source = len(out) - ((code & 15) << 8 | take(1)[0])
        elif code < 0xc0:
            n = code & 63
            source = None
        elif code == 0xfe:
            n = word()
            source = None
        else:
            n = word() if code == 0xff else (code & 63) + 3
            source = word()
        if not n or len(out) + n > (65536 if size is None else size):
            raise ValueError(f"bad LCW length at {p:#x}")
        if source is None:
            out.extend(take(1) * n if code == 0xfe else take(n))
        else:
            if not 0 <= source < len(out):
                raise ValueError(f"bad LCW reference at {p:#x}")
            for i in range(n):
                out.append(out[source+i])


def encode(data):
    """Greedy LCW for changed art only. Keep original encodings for stock."""
    if len(data) > 65535:
        raise ValueError("LCW position exceeds word size")
    out = bytearray()
    recent = defaultdict(lambda: deque(maxlen=32))
    pos = pending = 0

    def literals(a, b):
        while a < b:
            n = min(63, b - a)
            out.append(0x80 + n)
            out.extend(data[a:a+n])
            a += n

    while pos < len(data):
        best, src = 0, 0
        for at in reversed(recent[data[pos:pos+3]]):
            n = 0
            while pos+n < len(data) and data[at+n] == data[pos+n]:
                n += 1
            if n > best:
                best, src = n, at
            if pos+n == len(data):
                break
        distance = pos - src
        if best >= 4 or (best == 3 and distance <= 4095):
            literals(pending, pos)
            if distance == 1 and best > 64:
                out.extend(pack("<BHB", 0xfe, best, data[pos]))
            elif distance <= 4095 and best <= 10:
                out.extend(((best-3) << 4 | (distance >> 8), distance & 255))
            elif best <= 64:
                out.extend(pack("<BH", 0xc0 | (best-3), src))
            else:
                out.extend(pack("<BHH", 0xff, best, src))
            pending = pos + best
        else:
            best = 1
        for i in range(pos, pos+best):
            recent[data[i:i+3]].append(i)
        pos += best
    literals(pending, pos)
    out.append(0x80)
    return bytes(out)
