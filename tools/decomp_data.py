"""ROM evidence for suspect 68000 block starts on the European cartridge.

The reference decoder follows plausible pointers into text and graphics.
Keep an inventory outside the active map. Only suppress speculative
seeds. A new control-flow target must trigger another review.
"""
from struct import unpack_from


def data_evidence(rom):
    """Return PC -> (category, evidence) without modifying the code map."""
    evidence = {}

    def word(pc):
        return unpack_from(">H", rom, pc)[0]

    def long(pc):
        return unpack_from(">I", rom, pc)[0]

    def relative(site):
        return site + 2 + unpack_from(">h", rom, site + 2)[0]

    def record(pcs, kind, detail, matches):
        if not matches:
            raise ValueError(f"ROM evidence changed at {pcs[0]:06X} ({detail})")
        for pc in pcs:
            if pc in evidence:
                raise ValueError(f"multiple classifications at {pc:06X}")
            evidence[pc] = kind, detail

    # Region warning. The transfer uses a word count, with two pixels
    # per byte. The following four colour words have a separate caller.
    font = relative(0x28b4)
    colours = relative(0x28ac)
    record([0x1f00, 0x2120, 0x2132, 0x2250, 0x2350, 0x2500, 0x2570],
           "tiles", "Region font at 001ED6 loaded by 0028B4",
           font == 0x1ed6 and font + 2 * word(0x28be) == colours
           and not any(b & 0xcc for b in rom[font:colours]))
    record([0x2636], "palette", "Four region colours loaded by 0028A6",
           colours == 0x2636 and word(0x28aa) == 0x7404 and word(0x263e) == 0xe588)
    record([0x5000], "extension", "Immediate operand of BTST at 004FFE",
           rom[0x4ffe:0x5008] == bytes.fromhex("0829 0007 0007 6600 0038"))

    icons = sorted({long(0x7e52 + i * 4) for i in range(7)})
    record(icons, "sprite", "Catalog pointers at 007E52 to 14-byte descriptors",
           icons == list(range(0x883a, 0x8872, 14))
           and all(long(p + 2) == 0x00100010 for p in icons))
    record([0x9aba], "pointer", "Second building sprite pointer in 009AB6",
           long(0x9a7c) == 0x207b0038 and long(0x9aba) == 0x657a4)
    # Two screen descriptors point at consecutive sets of uncompressed
    # 4-bit tiles. The first set occupies 21 tiles.
    record([0x9f00, 0x9f90, 0x9f9a, 0xa000], "tiles",
           "Result screen tiles between the pointers in 009D80 and 009D8C",
           long(0x9d80) == 0x9dd8 and long(0x9d8c) == 0x9dd8 + 21 * 32
           and long(0x9d88) == long(0x9d94) == 0xa3d8)

    # The building table also covers three of the apparent MOVEPs.
    buildings = [long(0x6b94c + i * 4) for i in range(19)]
    record([0x6b66c, 0x6b6d2], "record", "Building records 17 and 18 in 06B94C",
           buildings == [0x6afa6 + 102 * i for i in range(19)])
    names = [long(p + 8) for p in buildings]
    for i, pcs in [(3, [0xbba0, 0xbba2, 0xbba6]), (9, [0xbc1a, 0xbc1c]),
                   (15, [0xbc90]), (17, [0xbcba, 0xbcbc])]:
        start = names[i]
        end = rom.index(b"\0", start)
        record(pcs, "text", f"Building {i} animation name at {start:06X}",
               rom[start:end].endswith(b".wsa") and start <= min(pcs) <= max(pcs) < end)

    for pc, site in [(0x126c6, 0x126f2), (0x16088, 0x160de), (0x16b86, 0x16c1a),
                     (0x16b90, 0x16c56), (0x173f0, 0x1755e), (0x173f8, 0x17812),
                     (0x215b6, 0x21624)]:
        end = rom.index(b"\0", pc)
        record([pc], "text", f"String argument pushed by PEA at {site:06X}",
               word(site) == 0x487a and relative(site) == pc and end > pc
               and all(32 <= b < 127 for b in rom[pc:end]))

    record([0x54500, 0x54506, 0x5450a, 0x5450c, 0x54510, 0x54526,
            0x54528, 0x5453e, 0x54540, 0x545b4, 0x545b8, 0x545bc],
           "text", "Campaign lines around GROUP2 in the text at 054074",
           rom.rfind(b"\0", 0, 0x54500) + 1 == 0x54074
           and rom[0x54510:0x5451c] == b"\r\n[GROUP2]\r\n"
           and all(b in (10, 13) or 32 <= b < 127 for b in rom[0x54500:0x545c8]))

    record([0x65000], "pointer", "Low word of sprite pointer at 064FFE",
           long(0x4c0e) == 0x64fe2 and long(0x64ffe) == 0x6514e
           and long(0x64ffa) + 50 == long(0x64ffe) == long(0x65002) - 50)
    for pc, site, kind, role in [
        (0x4ade8, 0x5a00, "tiles", "Map patterns"),
        (0x65b40, 0x9c72, "record", "HUD lock position"),
        (0x68c66, 0x4f56, "sprite", "Radar descriptor"),
        (0x6a7c6, 0x9c92, "record", "HUD icon position"),
        (0x6a80c, 0x4eaa, "tiles", "Radar transfer"),
        (0x6a83a, 0x4ed4, "sprite", "Radar descriptor"),
        (0x6b930, 0x10794, "record", "Building footprint offsets"),
        (0x6c5b4, 0xfca2, "pointer", "Unit type pointers"),
        (0xa6e10, 0x1750a, "palette", "Title palette"),
    ]:
        record([pc], kind, f"{role} referenced at {site:06X}", long(site + 2) == pc)
    return evidence
