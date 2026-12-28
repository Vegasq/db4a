"""Join a REA decompile-all index to db4a's replay and native block coverage.

Run after make check-decomp-report. To add all shorter recordings, run
make check-decomp-shadow and pass --recordings build/recording-shadow.
Use --retry after make check-retry to include both mission outcomes.
A path label is a control-flow observation, never a change to the
provider's procedure body.
"""
import argparse
from bisect import bisect_right
from collections import Counter, defaultdict
import csv
from hashlib import sha256
import json
from pathlib import Path
import re

from commands import streams
from decomp_data import data_evidence
from emc import CALLBACKS
from indirect import dispatch_evidence, fixture_edges

LEAVES = {0x1108a, 0xc652, 0x2e520, 0x2e52c, 0x2e538, 0x45f82, 0x446c4, 0x112ee, 0x45a88}
RETRY_DIGEST = "e522250e0ff338f1a2047989d3519c689002a5e3a551a40ef796f94bb7c7e190"


def checked_steps(log):
    """Only admit single-block implementations with a complete shadow log."""
    checks = log.read_text()
    total = re.search(r"^\[native\] ([1-9]\d*) calls checked, 0 mismatched\n?\Z", checks, re.M)
    rows = re.findall(
        r"^\[native\] PC ([0-9A-F]{6}) calls=([1-9]\d*) mismatched=0 internal_deadlines=0$", checks, re.M)
    tested = {int(pc, 16): int(n) for pc, n in rows}
    if (not total or len(tested) != len(rows) or len(rows) != checks.count("[native] PC ")
            or sum(tested.values()) != int(total[1])):
        raise ValueError(f"incomplete or failed native checks in {log}")
    return tested


def checked_counts(name):
    log = Path(f"build/test_{name}.log")
    if not log.exists():
        raise ValueError(f"run make check-{name.replace('_', '-')} first")
    tested = checked_steps(log)
    if name == "unit":
        # Unit ticks can execute the full interpreter and script leaves.
        # Count their checks above, then attribute those PCs solely to
        # test_script_vm, just as the route audit does.
        return {pc: n for pc, n in tested.items() if not 0x16e78 <= pc <= 0x173e8 and pc not in LEAVES}
    return tested


def checked_edges():
    result = Counter()
    for name in ("unit", "script_vm"):
        path = Path(f"build/test_{name}")
        result.update(fixture_edges(path.with_suffix(".edges"), checked_steps(path.with_suffix(".log"))))
    return result


def read_index(index, rom):
    document = json.loads(index.read_text())
    if sha256(rom).hexdigest() != document["target_sha256"]:
        raise ValueError("REA export belongs to a different cartridge")
    functions, owner = {}, {}
    for f in document["functions"]:
        start = int(f["address"], 16)
        functions[start] = f["status"]
        if f["status"] == "written":
            source = index.parent / f["relative_path"]
            if sha256(source.read_bytes()).hexdigest() != f["sha256"]:
                raise ValueError(f"changed pseudocode at {start:06X}")
        for span in f["body"]["ranges"]:
            # REA body endpoints are inclusive. A function can have several.
            lo, hi = (int(span[k], 16) for k in ("start", "end"))
            for pc in range(lo, hi + 1, 2):
                if owner.setdefault(pc, start) != start:
                    raise ValueError(f"ambiguous procedure at {pc:06X}")
    return functions, owner


def rea_entries(folder, rom, functions, owner, mapping, blocks, native, live):
    """Account for provider starts separately from executed entry points.

    There is a second header. Only the vectors and the bytes following
    the header match. A copy is evidence of content, never authorization
    to redirect execution (absolute and PC-relative addressing coexist).
    """
    delta, start, end = 0x29ab0, 0x200, 0x41dc
    same = (len(rom) >= delta + end and rom[:0x100] == rom[delta:delta+0x100]
            and rom[start:end] == rom[delta+start:delta+end])
    referenced = {int(k, 16) for k in mapping["xrefs"]} | live | blocks
    unreferenced = not any(delta <= addr < delta + end for addr in referenced)
    spans = defaultdict(list)
    for pc, entry in owner.items():
        spans[entry].append(pc)
    counts = Counter()
    with (folder / "rea-entries.csv").open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["entry", "export_status", "classification", "primary", "observed"])
        for pc, status in sorted(functions.items()):
            primary = ""
            if pc in blocks:
                kind = "native" if pc in native else "generated"
            elif not pc and rom[:8] == bytes.fromhex("fffffffa 00000200"):
                kind = "vectors"
            elif (same and unreferenced and delta + start <= pc < delta + end
                  and pc - delta in blocks and spans[pc]
                  and all(delta + start <= p < delta + end for p in spans[pc])):
                kind = "duplicate"
                primary = f"{pc-delta:06X}"
            else:
                kind = "unclassified"
            counts[kind] += 1
            writer.writerow([f"{pc:06X}", status, kind, primary, int(pc in live)])
    print("REA starts " + ", ".join(f"{n} {k}" for k, n in sorted(counts.items())))
    return counts


def replay_hits(folder, recordings=None, retry=None):
    routes, edges, slots = {}, defaultdict(Counter), defaultdict(Counter)
    names = ("mission", "house0", "house1", "house2", "extended", "menu")
    files = {name: folder / f"{name}.audit" for name in names}
    if retry:
        audit = retry / "level1atredis.stock.audit"
        lines = audit.read_bytes().splitlines(keepends=True)
        transitions = sorted(row for row in lines if row.startswith((b"M ", b"Z ")))
        if (sha256(b"".join(transitions)).hexdigest() != RETRY_DIGEST
                or (retry / "verified.sha256").read_text().strip() != sha256(b"".join(lines)).hexdigest()):
            raise ValueError("retry evidence changed, run make check-retry")
        files["retry"] = audit
    tables = {addr: script for script, addr in CALLBACKS.items()}
    expected = {}
    if recordings:
        # Only use runs included in the completed corpus summary. Old audit
        # files may remain on disk after the set of recordings changes.
        with (recordings / "coverage.csv").open(newline="") as f:
            reader = csv.DictReader(f)
            inputs = (reader.fieldnames or [])[2:]
            if not inputs or sorted(inputs) != sorted(p.stem for p in Path("data/recordings").glob("*.txt")):
                raise ValueError("recording list changed, rerun the corpus check")
            for name in inputs:
                key = f"recording_{name}"
                files[key] = recordings / f"{name}.stock.audit"
                expected[key] = {}
            for row in reader:
                for name in inputs:
                    if int(row[name]):
                        expected[f"recording_{name}"][int(row["block"], 16)] = int(row[name])
    for route, path in files.items():
        visits = Counter()
        calls = 0
        for row in path.read_text().splitlines():
            if row.startswith("M "):
                _, a, b, n = row.split()
                visits[int(a, 16)] += int(n)
                edges[int(a, 16), int(b, 16)][route] += int(n)
            elif row.startswith("CALL "):
                _, table, slot, target, n = row.split()
                slots[tables[int(table, 16)], slot, target][route] += int(n)
                calls += int(n)
        if not visits or calls != visits[0x171cc]:
            raise ValueError(f"missing replay data for {route}")
        if route in expected and visits != expected[route]:
            raise ValueError(f"recording coverage and audit disagree for {route}")
        routes[route] = visits
    if recordings:
        with (recordings / "slots.csv").open(newline="") as f:
            reader = csv.DictReader(f)
            if (reader.fieldnames or [])[3:] != inputs:
                raise ValueError("slot and block summaries cover different recordings")
            recorded = {}
            for row in reader:
                key = row["script"], row["slot"], row["target"]
                if key in recorded:
                    raise ValueError(f"duplicate recorded slot {key}")
                recorded[key] = [int(row[name]) for name in inputs]
        audited = {key: [counts[route] for route in expected] for key, counts in slots.items()
                   if counts.keys() & expected.keys()}
        if recorded != audited:
            raise ValueError("slot counts and recording audits disagree")
    return routes, edges, slots


def slot_visits(folder, output, routes, slots):
    """Keep shared implementations separate by descriptor and slot."""
    with (folder / "callbacks.csv").open(newline="") as f:
        known = {(row["script"], row["slot"], row["target"]): int(row["extended_calls"])
                 for row in csv.DictReader(f) if row["target"]}
    if slots.keys() - set(known):
        raise ValueError("observed callback absent from script tables")
    path = output / "slot-visits.csv"
    with path.open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["script", "slot", "target", *routes])
        for key, extended in known.items():
            counts = slots.get(key, {})
            if counts.get("extended", 0) != extended:
                raise ValueError(f"extended callback count differs at {key}")
            writer.writerow([*key, *(counts.get(name, 0) for name in routes)])
    print(f"{len(slots)}/{len(known)} known slots dispatched across {len(routes)} routes")
    print(path)


def callback_coverage(folder, functions, scripts, units, extended, output_dir):
    """Count EMC dispatches by slot. Shared callbacks also have other callers."""
    with (folder / "callbacks.csv").open(newline="") as f:
        rows = list(csv.DictReader(f))
    total = native = known = ported = 0
    output = output_dir / "callback-status.csv"
    with output.open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["script", "slot", "target", "extended_calls", "implementation",
                         "rea_status", "extended_entry_hits_all_callers"])
        for row in rows:
            target = row["target"]
            fields = [row["script"], row["slot"], target, row["extended_calls"]]
            if not target:
                writer.writerow([*fields, "unresolved", "", ""])
                continue
            pc, calls = int(target, 16), int(row["extended_calls"])
            known += 1
            total += calls
            module = "unit" if pc in units else "script" if pc in scripts else "generated"
            if module != "generated":
                ported += 1
                native += calls
            writer.writerow([*fields, module, functions.get(pc, ""), extended[pc]])
    if total != extended[0x171cc]:
        raise ValueError("callback slot counts and interpreter dispatches disagree")
    print(f"{ported}/{known} resolved slots native, {native}/{total} extended dispatches "
          f"({total - native} still generated)")
    print(output)


def generated_callees(folder, mapping, blocks, native, functions, routes, edges):
    """Rank direct calls from verified script and gameplay blocks.

    Use call instruction xrefs to include dormant sites. A block ends at
    the call, so its pre-interrupt edge count gives the number of calls.
    Return edges and the indirect EMC dispatch are deliberately excluded.
    The final column counts all visits to the target, including callers
    outside this set. Use it for the per-PC expectations in native.sh.
    """
    starts = sorted(blocks)
    callers = defaultdict(dict)
    destinations = defaultdict(set)
    for source, dest in edges:
        destinations[source].add(dest)
    for target, sites in mapping["xrefs"].items():
        dest = int(target, 16)
        if dest in native:
            continue
        for site in sites:
            if site not in mapping["insns"]:  # also contains data pointers
                continue
            size, instruction, _ = mapping["insns"][site]
            if instruction.split(".")[0] not in ("bsr", "jsr"):
                continue
            address = int(site, 16)
            index = bisect_right(starts, address) - 1
            if index < 0 or starts[index] not in native:
                continue
            source = starts[index]
            if dest not in blocks or index + 1 >= len(starts) or starts[index + 1] != address + size:
                raise ValueError(f"invalid call boundary at {site}")
            if destinations[source] and destinations[source] != {dest}:
                raise ValueError(f"direct call and replay disagree at {site}")
            callers[dest][source] = site

    counts = {dest: {name: sum(hits[src] for src in sites)
                     for name, hits in routes.items()} for dest, sites in callers.items()}
    output = folder / "generated-callees.csv"
    with output.open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["target", "rea_status", "call_instructions", *routes.keys(),
                         "extended_entry_hits"])
        for dest in sorted(callers, key=lambda pc: (-counts[pc]["extended"], pc)):
            addresses = " ".join(sorted(callers[dest].values()))
            writer.writerow([f"{dest:06X}", functions.get(dest, ""), addresses, *counts[dest].values(),
                             routes["extended"][dest]])
    extended = [values["extended"] for values in counts.values()]
    print(f"{sum(map(len, callers.values()))} direct call sites, {len(callers)} generated callees, "
          f"{sum(n > 0 for n in extended)} reached by {sum(extended)} calls in the extended replay")
    print(output)


def native_transfers(folder, mapping, blocks, native, routes, edges):
    """Report indirect transfers and observed non-return exits to generated blocks.

    The audit records the PC before IRQ delivery. For indexed branches
    count entry into the slot itself, even when several slots branch to
    the same handler. Register destinations only have replay evidence.
    """
    observed = defaultdict(set)
    for src, dst in edges:
        observed[src].add(dst)
    registers = {site for site, _ in mapping["indirect"]}
    totals = Counter()
    output = folder / "native-transfers.csv"
    with output.open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["source", "instruction", "kind", "target", "implementation", *routes])
        for src in sorted(native):
            pc = src
            while True:
                site = f"{pc:06X}"
                size, mnemonic, _ = mapping["insns"][site]
                pc += size
                if pc in blocks or f"{pc:06X}" not in mapping["insns"]:
                    break
            if mnemonic in ("rts", "rte", "rtr"):
                continue
            if site in mapping["tables"]:
                kind = "table"
                table = mapping["tables"][site]
                targets = {int(t, 16) for t in table["slots"] or table["targets"]}
                if observed[src] - targets:
                    raise ValueError(f"replay outside jump table at {site}")
            elif site in registers:
                kind = "register"
                targets = observed[src]
            else:
                kind = "other"
                targets = observed[src] - native
                if not targets:
                    continue
            totals[kind] += 1
            if not observed[src]:
                totals["dormant"] += 1
            for dst in sorted(targets) or [None]:
                if dst is None:
                    target, module = "", "unknown"
                else:
                    target = f"{dst:06X}"
                    module = "native" if dst in native else "generated"
                    if dst not in native and dst in observed[src]:
                        totals["exits"] += 1
                counts = edges.get((src, dst), {})
                writer.writerow([f"{src:06X}", site, kind, target, module,
                                 *(counts.get(name, 0) for name in routes)])
    print(f"{totals['register']} register sites, {totals['table']} table sites, "
          f"{totals['dormant']} unobserved sites, {totals['exits']} non-return edges to generated code")
    print(output)


def remaining_blocks(folder, blocks, native, functions, owner, routes):
    """Prioritize unconverted blocks without assigning guesses to REA gaps."""
    groups = defaultdict(list)
    for pc in blocks - native:
        groups[owner.get(pc)].append(pc)
    live = set().union(*routes.values())
    extended = routes["extended"]
    rows = []
    for entry, group in groups.items():
        address = "" if entry is None else f"{entry:06X}"
        rows.append([address, functions.get(entry, ""), f"{min(group):06X}", len(group),
                     len(live.intersection(group)), sum(extended[pc] for pc in group)])
    output = folder / "remaining.csv"
    with output.open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["rea_body", "export_status", "first_generated_block", "generated_blocks",
                         "observed_blocks", "extended_steps"])
        writer.writerows(sorted(rows, key=lambda r: (-r[-1], -r[-2], r[2])))
    print(f"{len(blocks - native)} generated blocks, {len(live - native)} observed, "
          f"{sum(extended[pc] for pc in blocks - native)} extended steps")
    print(output)


def untranslated(folder, rom, blocks, native, owner, routes):
    """Track reviewed exclusions independently of untranslated code."""
    evidence = data_evidence(rom)
    if evidence.keys() & (blocks | set().union(*routes.values())):
        raise ValueError("revisit excluded code candidates before reporting coverage")
    for name, addresses in [("untranslated", blocks - native), ("excluded", evidence)]:
        output = folder / f"{name}.csv"
        with output.open("w", newline="") as out:
            writer = csv.writer(out)
            writer.writerow(["block", "rea_body", "candidate_use", "evidence", *routes])
            for pc in sorted(addresses):
                entry = owner.get(pc)
                kind, detail = evidence.get(pc, ("unknown", ""))
                writer.writerow([f"{pc:06X}", "" if entry is None else f"{entry:06X}",
                                 kind, detail, *(hits[pc] for hits in routes.values())])
        print(output)


def paths(mapping, gaps, edges, rom):
    """Walk dispatch arms through direct control flow and call continuations.
    Multiple arms may converge on the same block."""
    insns = {int(k, 16): v for k, v in mapping["insns"].items()}
    labels = defaultdict(set)
    todo = []
    for site in ("009786", "016F40", "01729C", "01F76C", "01FA70", "02E186"):
        table = mapping["tables"][site]
        for i, target in enumerate(table["slots"] or table["targets"]):
            todo.append((int(target, 16), f"{site}[{i}]"))
    for _, commands in streams(rom):
        for command in commands:
            todo.append((command.handler, f"041900[{command.opcode:02X}]"))

    # Division helpers pass continuations in A0 and on the stack. The
    # PEA in $049BFC pushes $049C14, reached through the RTS at $049B2E.
    for src in (0x49b5a, 0x49c56):
        if (src, 0x49b1e) in edges:
            todo.append((0x49b1e, f"{src:06X}(A0)"))
    if (0x49b2e, 0x49c14) in edges and insns[0x49bfe][2] == "$49c14(pc)":
        todo.append((0x49c14, "049BFC(PEA)"))

    seen = set()
    while todo:
        pc, path = todo.pop()
        if (pc, path) in seen or pc not in insns:
            continue
        seen.add((pc, path))
        if pc in gaps:
            labels[pc].add(path)
        size, mnemonic, operand = insns[pc]
        op = mnemonic.split(".")[0]
        if op in ("rts", "rte", "jmp", "rtr", "illegal"):
            continue
        # JSR and BSR continue at their stacked return, never inside a
        # callee. DBcc has an explicit counter before its branch target.
        if op in ("bra", "bhi", "bls", "bcc", "bcs", "bne", "beq", "bvc",
                  "bvs", "bpl", "bmi", "bge", "blt", "bgt", "ble") or op.startswith("db"):
            target = operand.split(",")[-1].strip()
            todo.append((int(target.removeprefix("$"), 16), path))
            if op == "bra":
                continue
        todo.append((pc + size, path))
    return labels


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("index", type=Path)
    parser.add_argument("--routes", type=Path, default=Path("build/script-routes"))
    parser.add_argument("--recordings", type=Path,
                        help="add completed corpus audits and write combined reports under this directory")
    parser.add_argument("--retry", action="store_true",
                        help="add the verified mission retry from make check-retry")
    args = parser.parse_args()
    rom = args.rom.read_bytes()
    functions, owner = read_index(args.index, rom)
    mapping = json.loads(Path("build/codemap.json").read_text())
    source = Path("src/gen/blocks.c").read_text()
    blocks = {int(a, 16) for a in re.findall(r"^static uint32_t blk_([0-9A-F]{6})", source, re.M)}
    routes, edges, slots = replay_hits(args.routes, args.recordings,
                                     Path("build/mission-retry") if args.retry else None)
    live = set().union(*routes.values())
    if live - blocks:
        raise ValueError("replays and generated block list disagree")
    gaps = live - owner.keys()
    labels = paths(mapping, gaps, edges, rom)

    tested = checked_counts("script_vm")
    units = checked_counts("unit")
    if tested.keys() & units.keys() or (tested.keys() | units.keys()) - blocks:
        raise ValueError("native test entries overlap or have no reference block")
    folder = args.recordings / "combined" if args.recordings else args.routes
    folder.mkdir(exist_ok=True)
    output = folder / "blocks.csv"
    with output.open("w", newline="") as out:
        writer = csv.writer(out)
        writer.writerow(["block", "rea_body", "export_status", "possible_paths",
                         "script_native_test_hits", "unit_native_test_hits", *routes.keys()])
        for pc in sorted(blocks):
            entry = owner.get(pc)
            writer.writerow([f"{pc:06X}", "" if entry is None else f"{entry:06X}",
                             functions.get(entry, ""), " ".join(sorted(labels.get(pc, ()))),
                             tested.get(pc, 0), units.get(pc, 0), *(visits[pc] for visits in routes.values())])
    unknown = gaps - labels.keys()
    written = sum(status == "written" for status in functions.values())
    print(f"{len(functions)} REA entries, {written} pseudocode files checked")
    print(f"{len(live)}/{len(blocks)} executed blocks, {len(gaps)} outside REA bodies, "
          f"{len(unknown)} without a path")
    print(f"{len(tested)} tested native script entries, {len(live & tested.keys())} in replays")
    print(f"{len(units)} tested native unit entries, {len(live & units.keys())} in replays")
    print(output)
    callback_coverage(args.routes, functions, tested, units, routes["extended"], folder)
    slot_visits(args.routes, folder, routes, slots)
    native = tested.keys() | units.keys()
    rea_entries(folder, rom, functions, owner, mapping, blocks, native, live)
    generated_callees(folder, mapping, blocks, native, functions, routes, edges)
    native_transfers(folder, mapping, blocks, native, routes, edges)
    dispatch_evidence(folder, rom, mapping, blocks, checked_edges(),
                      Path("build/dispatch-selectors.csv"), edges, slots)
    remaining_blocks(folder, blocks, native, functions, owner, routes)
    untranslated(folder, rom, blocks, native, owner, routes)
    if unknown:
        print("Unattributed", " ".join(f"{pc:06X}" for pc in sorted(unknown)))


if __name__ == "__main__":
    main()
