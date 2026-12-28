"""Regression checks for the European cartridge's 68000 entry points."""
import json
from pathlib import Path
import re

m = json.loads(Path("build/codemap.json").read_text())
insns = m["insns"]
blocks = set(re.findall(r"^static uint32_t blk_([0-9A-F]{6})", Path("src/gen/blocks.c").read_text(), re.M))
starts = set(m["starts"])
sites = m["tables"]
assert starts <= insns.keys(), starts - insns.keys()
assert set(m["static"]) <= starts
assert set(m["checkpoints"]) <= blocks
assert len(m["excluded"]) == 57 and not m["excluded"].keys() & insns.keys()
assert insns["004FFE"] == [6, "btst.b", "#$7, $7(a1)"]
assert "005000" not in blocks

# 28 conflicting pairs used to come from 25 invented entry points. Check
# the entire map so a conflict cannot silently move somewhere else.
last_end = 0
for addr, (size, op, args) in sorted(insns.items()):
    pc = int(addr, 16)
    assert last_end <= pc, f"overlap at {addr}"
    last_end = pc + size
for addr in ("009000", "00FF00"):
    assert addr not in insns, addr
for addr in ("008FFE", "00FEFE", "00FF02", "009004"):
    assert addr in insns, addr
assert {"0066F0", "006F00", "008888", "009AAA", "00DDE0", "009004", "00FF02"} <= blocks

# Allow branch instructions through their base mnemonic, including sizes.
bsr = set()
for src, (_, op, arg) in insns.items():
    if op.split(".")[0] != "bsr":
        continue
    dst = int(arg[1:], 16)
    if dst & 1 or dst >= 0x100000:
        assert f"{dst:06X}" not in starts
        continue
    target = f"{dst:06X}"
    assert target in starts & blocks and src in m["xrefs"][target], (src, target)
    bsr.add(target)
assert len(bsr) == 108
assert {"001E24", "00263E", "00266A", "0027CA", "0027E2", "002806",
        "00721C", "007A78", "007C88"} <= bsr
assert {"00045C", "0007F0", "00270A"} <= bsr
assert "06A7CC" not in insns  # descriptor passed to the HUD reset at A662

# A branch table may include one final inline case. Include masked
# dispatches whose last case has no runtime seed.
for site in ("00852A", "00921E", "02E186", "02E206", "02E266", "02E35E", "02E30A"):
    t = sites[site]
    base = int(t["table"], 16)
    assert t["slots"] == [f"{base + 2*i:06X}" for i in range(4)], site
    for slot in t["slots"]:
        assert slot in blocks and site in m["xrefs"][slot], (site, slot)
assert sites["02E30A"]["kind"] == "INLINE"
assert sites["049C42"]["kind"] == "CONSTANT"
assert sites["049C42"]["targets"] == ["049B76"]
for site in ("00847A", "009184"):
    table = sites[site]
    base = int(table["table"], 16)
    assert len(table["targets"]) == 14
    assert table["slots"] == [f"{base + 2*i:06X}" for i in range(16)]
    assert insns[table["slots"][14]][1] == "nop"
    for slot in table["slots"]:
        assert slot in blocks and site in m["xrefs"][slot], (site, slot)

for site, t in sites.items():
    if t["kind"] == "OFFSET":
        assert not t["slots"], site
        base = int(t["table"], 16)
        for i in range(len(t["targets"])):
            assert f"{base + 2*i:06X}" not in insns, site
    for target in t["targets"]:
        assert target in blocks, (site, target)
for site, size in (("016F40", 32), ("01729C", 31), ("049D4C", 8), ("049E26", 8)):
    assert len(sites[site]["targets"]) == size, site
print(f"{len(bsr)} BSR entries, {len(sites)} dispatches, {len(blocks)} blocks, no overlaps")
