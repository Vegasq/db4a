"""Compare stock and native code on all input recordings in the workspace.

This supplements the fixed six-route baseline in decomp_routes.py. Recordings
can grow without changing the hash expectations for those six routes.
Use --shadow for a third run with CPU, bus and RAM comparisons per block.
Use --native-only to compare stock with a separately linked 68000 audit.
Use --port to omit the reference implementations for both processors.
"""
import argparse
from collections import Counter, defaultdict
import csv
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from decomp_report import LEAVES, checked_counts, checked_steps
from emc import CALLBACKS

TABLES = {v: k for k, v in CALLBACKS.items()}
MODES = {"stock": "0", "native": "1", "shadow": "check", "standalone": "1", "port": "1"}


def launch(rom, recording, mode, prefix, frames, shots, folder, *, settings=None):
    name = recording.stem
    audit = folder / f"{name}.{mode}.audit"
    env = {k: v for k, v in os.environ.items() if not k.startswith("DB4A_")}
    env.update(DB4A_NATIVE=MODES[mode], DB4A_WIDE="400", DB4A_TALL="224",
               DB4A_SKIPINTRO="0", DB4A_MOUSE="0", DB4A_PLACE_SCROLL="1",
               DB4A_AUDIT_FILE=str(audit), DB4A_REPLAY=str(recording),
               DB4A_PPM=str(prefix), DB4A_SHOTS=",".join(map(str, shots)), DB4A_RAMDUMP="1")
    audit.write_text("")
    if mode == "port":
        env["DB4A_DRIVER_LOG"] = str(audit.with_suffix(".driver"))
    if settings:
        env.update(settings)
    with audit.with_suffix(".err").open("w") as errors:
        binary = "build/native-audit" if mode == "standalone" else "build/decomp-audit"
        if mode == "port":
            binary = "build/port-audit"
        result = subprocess.run([binary, *([] if mode == "port" else [rom]), str(frames)], env=env,
                                stdout=subprocess.PIPE, stderr=errors, text=True)
    log = result.stdout
    audit.with_suffix(".log").write_text(log)
    if (result.returncode or f"frames simulated  : {frames} " not in log
            or "invariants        : all clean" not in log or "no block for PC" in log
            or "replaying " not in log):
        raise ValueError(f"{name} {mode}: replay failed, see {audit.with_suffix('.err')} and .log")
    return log.replace(str(prefix), "capture"), audit.read_text().splitlines()


def observations(lines):
    return [line for line in lines if not line.startswith(("NATIVE ", "UNIT "))]


def compare(rom, recording, units, scripts, folder, shadow, native_only, port=False):
    last = max(int(line.split()[0]) for line in recording.read_text().splitlines()
               if line.strip() and not line.lstrip().startswith("#"))
    frames = last + 600
    shots = sorted({frames // 2, last, frames - 1})
    name = recording.stem
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        original = Path(tmp) / "stock"
        log, stock = launch(rom, recording, "stock", original, frames, shots, folder)
        visits, slots = Counter(), Counter()
        for row in stock:
            if row.startswith("M "):
                _, source, _, count = row.split()
                visits[int(source, 16)] += int(count)
            elif row.startswith("CALL "):
                _, table, slot, target, count = row.split()
                key = TABLES[int(table, 16)], int(slot), int(target, 16)
                if key[2] not in units and key[2] not in scripts:
                    raise ValueError(f"{name}: unexpected generated callback {key}")
                slots[key] += int(count)
        total = re.search(r"^blocks executed +: (\d+)$", log, re.M)
        if (not total or not visits or sum(visits.values()) != int(total[1])
                or sum(slots.values()) != visits[0x171cc] or "NATIVE 0 0" not in stock):
            raise ValueError(f"{name}: incomplete stock audit")
        expected = {pc: n for pc, n in visits.items() if pc in units}
        all_steps = {pc: n for pc, n in visits.items() if pc in units or pc in scripts}
        if visits.keys() - all_steps.keys():
            missing = " ".join(f"{pc:06X}" for pc in sorted(visits.keys() - all_steps.keys()))
            raise ValueError(f"{name}: missing native coverage at {missing}")
        vm = sum(visits[pc] for pc in scripts if pc not in LEAVES)
        leaf = sum(visits[pc] for pc in LEAVES)
        modes = ("native", "shadow") if shadow else ("standalone" if native_only else "native",)
        if port:
            modes = ("port",)
        for mode in modes:
            replacement = Path(tmp) / mode
            actual, native = launch(rom, recording, mode, replacement, frames, shots, folder)
            if actual != log or observations(stock) != observations(native):
                raise ValueError(f"{name} {mode}: reports or audit observations differ, see {folder}")
            for frame in shots:
                for ext in ("ram", "ppm"):
                    suffix = f".{frame}.{ext}"
                    before = original.with_suffix(suffix).read_bytes()
                    if not before or before != replacement.with_suffix(suffix).read_bytes():
                        raise ValueError(f"{name} {mode}: {ext} differs at frame {frame}")
            hit = {int(pc, 16): int(n) for _, pc, n in
                   (line.split() for line in native if line.startswith("UNIT "))}
            if hit != expected or f"NATIVE {vm} {leaf}" not in native:
                raise ValueError(f"{name} {mode}: wrong native counts")
            if mode == "shadow":
                err = folder / f"{name}.{mode}.err"
                if checked_steps(err) != all_steps:
                    raise ValueError(f"{name}: shadow counts differ from stock visits, see {err}")
    checks = sum(all_steps.values()) if shadow else 0
    detail = f", {checks} steps checked" if shadow else ""
    print(f"{name}: {frames} frames, {len(visits)} PCs, {len(expected)} gameplay PCs, "
          f"{len(slots)} slots, {len(shots)} RAM and picture samples identical{detail}", flush=True)
    return visits, slots, checks


def main(rom, recordings, shadow, native_only, port=False):
    if not recordings:
        raise ValueError("no input recordings")
    folder = Path("build/recording-port" if port else "build/recording-native" if native_only else
                  "build/recording-shadow" if shadow else "build/recording-routes")
    folder.mkdir(exist_ok=True, parents=True)
    units, scripts = checked_counts("unit"), checked_counts("script_vm")
    covered, calls = defaultdict(dict), defaultdict(dict)
    total = 0
    for recording in recordings:
        visits, slots, checks = compare(rom, recording, units, scripts, folder, shadow, native_only, port)
        total += checks
        for pc, n in visits.items():
            covered[pc][recording.stem] = n
        for key, n in slots.items():
            calls[key][recording.stem] = n
    names = [p.stem for p in recordings]
    with (folder / "coverage.csv").open("w", newline="") as fp:
        writer = csv.writer(fp)
        writer.writerow(["block", "implementation", *names])
        for pc, counts in sorted(covered.items()):
            group = "gameplay" if pc in units else "script" if pc in scripts else "generated"
            writer.writerow([f"{pc:06X}", group, *(counts.get(name, 0) for name in names)])
    with (folder / "slots.csv").open("w", newline="") as fp:
        writer = csv.writer(fp)
        writer.writerow(["script", "slot", "target", *names])
        for (script, slot, target), counts in sorted(calls.items()):
            writer.writerow([script, slot, f"{target:06X}", *(counts.get(name, 0) for name in names)])
    detail = f", {total} shadow checks" if shadow else ""
    print(f"{len(names)} recordings, {len(covered)} PCs, "
          f"{len(covered.keys() & units.keys())} gameplay PCs, "
          f"{len(covered.keys() & scripts.keys())} script PCs, {len(calls)} slots{detail}, {folder}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--shadow", action="store_true")
    mode.add_argument("--native-only", action="store_true")
    mode.add_argument("--port", action="store_true")
    args = parser.parse_args()
    main(args.rom, sorted(Path("data/recordings").glob("*.txt")), args.shadow, args.native_only, args.port)
