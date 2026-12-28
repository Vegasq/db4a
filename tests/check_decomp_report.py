"""Exercise the migration reports on the six fixed routes, without a REA installation."""
from contextlib import redirect_stdout
import csv
from io import StringIO
import json
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from decomp_data import data_evidence
from decomp_report import (checked_counts, checked_edges, generated_callees, native_transfers,
                           rea_entries, remaining_blocks, replay_hits, slot_visits, untranslated)
from indirect import dispatch_evidence, fixture_edges, register_sources


def read_rows(path):
    with path.open(newline="") as f:
        return list(csv.DictReader(f))


def check_schedule(edges):
    # Entry totals alone conflate the mission loop with 360 updates
    # inside scenario setup. Compare individual pre-interrupt edges.
    for src, dst, count in (
        (0x1255e, 0x4664, 48019), (0x12564, 0x4c88, 48019),
        (0x125ca, 0x125d4, 1), (0x125de, 0x264f4, 1), (0x12634, 0x43784, 48018),
        (0x1263a, 0x1267c, 10), (0x1263a, 0x12642, 48008),
        (0x1265a, 0x2e444, 12002), (0x12662, 0xbcd8, 12002),
        (0x1266a, 0x2375c, 12002), (0x12672, 0xbcd8, 12002),
        (0x1267c, 0x5124, 48018), (0x12682, 0x11f34, 48018),
        (0x12692, 0xb224, 48018), (0x1269a, 0xb1c2, 48018),
        (0x466e, 0xfd4, 35066), (0x4672, 0x467e, 1),
        (0x26a38, 0x4664, 360), (0x26a3e, 0x43784, 360), (0x26a44, 0xbcd8, 360),
    ):
        assert edges.get((src, dst), {}).get("extended") == count, (hex(src), hex(dst))


def check_untranslated(out, rom, mapping, blocks, native, routes):
    evidence = data_evidence(rom)
    assert len(evidence) == 57
    assert blocks == native, blocks ^ native
    assert {f"{pc:06X}": use for pc, (use, _) in evidence.items()} == mapping["excluded"]
    assert not set().union(*routes.values()).intersection(evidence)
    # Two MOVEP decodes cross CRLF in the campaign text, three are fields
    # in the final two buildings, and the last is a construction tile row.
    movep = {int(site, 16) for site, (_, op, _) in mapping["insns"].items()
             if op.startswith("movep.")}
    assert not movep
    assert rom[0xd89e:0xd8a4] == bytes.fromhex("41f9 0006 ba1c")
    for pc in (0x54510, 0x5451a, 0x6b66c, 0x6b6d2, 0x6b6d8, 0x6ba1c):
        assert f"{pc:06X}" not in mapping["insns"]
    # Hiding a real implementation must expose an *observed* unknown.
    untranslated(out, rom, blocks, native - {0x4664}, {0x4664: 0x4664}, routes)
    rows = {r["block"]: r for r in read_rows(out / "untranslated.csv")}
    assert len(rows) == 1
    excluded = {r["block"]: r for r in read_rows(out / "excluded.csv")}
    assert excluded.keys() == mapping["excluded"].keys()
    assert excluded["005000"]["candidate_use"] == "extension"
    assert rows["004664"]["candidate_use"] == "unknown"
    assert rows["004664"]["rea_body"] == "004664"
    assert int(rows["004664"]["extended"]) == routes["extended"][0x4664] > 0


def check_duplicate(out, rom, mapping, blocks, native, routes):
    delta = 0x29ab0
    assert rom[:256] == rom[delta:delta+256]
    assert sum(rom[i] != rom[i+delta] for i in range(256, 512)) == 16
    assert rom[0x200:0x41dc] == rom[delta+0x200:delta+0x41dc]
    # One example from each class. Change one byte or introduce a
    # destination in the duplicate and make sure it returns to the queue.
    live = set().union(*routes.values())
    pc = 0x38e + delta
    entries = {0: "written", 0x38e: "written", 0x46d8: "failed", pc: "written"}
    owner = {p: p for p in entries}
    def audit(data, observed, spans):
        return rea_entries(out, data, entries, spans, mapping, blocks, native, observed)
    assert audit(rom, live, owner) == {"vectors": 1, "native": 2, "duplicate": 1}
    assert read_rows(out / "rea-entries.csv")[-1]["primary"] == "00038E"
    changed = bytearray(rom)
    changed[pc+2] ^= 1
    assert audit(changed, live, owner)["unclassified"] == 1
    assert audit(rom, live | {pc}, owner)["unclassified"] == 1
    assert audit(rom, live, {**owner, 0x2dc8c: pc})["unclassified"] == 1


def check_indirect(out, rom, mapping, blocks, edges, slots):
    fixture = checked_edges()
    path = Path("build/dispatch-selectors.csv")
    counts = dispatch_evidence(out, rom, mapping, blocks, fixture, path, edges, slots)
    assert counts["open"] == 4 and counts["review"] == 0
    assert counts["invalid selector"] == 1
    rows = read_rows(out / "dispatch-evidence.csv")
    candidates = [r for r in rows if r["origin"] == "ROM"]
    assert sum(int(r["checked_selectors"]) for r in rows) == 675
    assert len(candidates) == 507
    assert all(int(r["fixture_steps"]) or int(r["checked_selectors"]) for r in candidates)
    hooks = [r for r in rows if r["origin"] == "open"]
    assert {r["instruction"] for r in hooks} == {"000612", "0006B4", "00076C", "000F4C"}
    assert not any(int(r["gameplay_steps"]) for r in rows if r["origin"] != "ROM")
    callbacks = read_rows(out / "emc-tables.csv")
    assert len(callbacks) == 104 and len({r["target"] for r in callbacks}) == 88
    assert sum(int(r["script_reference"]) for r in callbacks) == 79
    assert sum(int(r["gameplay_calls"]) > 0 for r in callbacks) == len(slots)
    assert all(r["script_reference"] == "1" or r["gameplay_calls"] == "0" for r in callbacks)
    # An injected edge can use a familiar test callback. Real gameplay
    # must still flag it for review until its caller can be explained.
    seen = {**edges, (0xf4a, 0x47d2): {"test": 1}}
    assert dispatch_evidence(out, rom, mapping, blocks, fixture, path, seen, slots)["review"] == 1
    for pc in (0x181a, 0x16c0e, 0x27374):
        data = bytearray(rom)
        data[pc] ^= 1
        try:
            register_sources(data, mapping, blocks)
        except ValueError:
            continue
        raise AssertionError(f"changed dispatch source at {pc:06X}")
    for bad in ("000100 000200 1\n", "000100 000200 1\n000100 000200 1\n"):
        path = out / "broken.edges"
        path.write_text(bad)
        try:
            fixture_edges(path, {0x100: 2})
        except ValueError:
            continue
        raise AssertionError("accepted broken fixture edge dump")


def main(folder, out, rom):
    mapping = json.loads(Path("build/codemap.json").read_text())
    blocks = {int(s, 16) for s in re.findall(r"^static uint32_t blk_([0-9A-F]{6})",
                                             Path("src/gen/blocks.c").read_text(), re.M)}
    native = checked_counts("script_vm").keys() | checked_counts("unit").keys()
    routes, edges, slots = replay_hits(folder)
    check_indirect(out, rom, mapping, blocks, edges, slots)
    check_schedule(edges)
    check_duplicate(out, rom, mapping, blocks, native, routes)
    check_untranslated(out, rom, mapping, blocks, native, routes)
    assert len(slots) == 60
    slot_visits(folder, out, routes, slots)
    totals = {k: int(v) for k, v in re.findall(r"\b([A-F0-9]{6})=(\d+)\b",
                                               Path("tests/native.sh").read_text())}
    assert totals
    for addr, value in totals.items():
        pc = int(addr, 16)
        assert pc in native and routes["extended"][pc] == value, addr

    native_transfers(out, mapping, blocks, native, routes, edges)
    rows = read_rows(out / "native-transfers.csv")
    screens = {r["target"] for r in rows if r["instruction"] == "00181A"}
    assert screens == {"004500", "00608E", "006D0C", "00B540", "013144", "017C32", "024724", "024812"}
    assert any(r["source"] == "000F4A" and r["implementation"] == "unknown" for r in rows)
    # The direction table jumps to executable slots, including duplicate
    # handlers. Keep all sixteen addresses and their individual visit counts.
    direction = [r for r in rows if r["instruction"] == "0061EC"]
    assert {int(r["target"], 16) for r in direction} == set(range(0x61f0, 0x6230, 4))
    assert sum(int(r["extended"]) for r in direction) == 687

    # Temporarily hide one indirect destination, one direct destination
    # and a plain continuation. Each report must show the relevant gap.
    partial = native - {0x608e, 0x6712, 0x1812}
    native_transfers(out, mapping, blocks, partial, routes, edges)
    gaps = {(r["source"], r["target"]): r for r in read_rows(out / "native-transfers.csv")
            if r["implementation"] == "generated"}
    assert gaps["001818", "00608E"]["extended"] == "504"
    assert gaps["0017F4", "001812"]["kind"] == "other"
    generated_callees(out, mapping, blocks, partial, {}, routes, edges)
    transfers = next(r for r in read_rows(out / "generated-callees.csv") if r["target"] == "006712")
    assert "006D0C" in transfers["call_instructions"].split()
    assert int(transfers["extended"]) == 49534

    # Treat two blocks as one REA body and leave the rest unattributed.
    remaining_blocks(out, blocks, partial, {0x608e: "written"}, {0x608e: 0x608e, 0x6712: 0x608e}, routes)
    groups = read_rows(out / "remaining.csv")
    assert len(groups) == 2
    assert sum(int(r["generated_blocks"]) for r in groups) == len(blocks - partial)
    assert sum(int(r["observed_blocks"]) for r in groups) == len(set().union(*routes.values()) - partial)
    assert sum(int(r["extended_steps"]) for r in groups) == sum(
        n for pc, n in routes["extended"].items() if pc not in partial)
    return len(totals)


if __name__ == "__main__":
    # Suppress the report summaries for the intentionally incomplete registry.
    with TemporaryDirectory(dir="build") as output, redirect_stdout(StringIO()):
        count = main(Path(sys.argv[1]), Path(output), Path(sys.argv[2]).read_bytes())
    print(f"Verified {count} entry counts, world updates, transfers and 57 reviewed exclusions")
