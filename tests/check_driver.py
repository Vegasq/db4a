"""Cross-check the reference, driver shadow mode and standalone port."""
import argparse
from collections import Counter
import csv
import os
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

from decomp_routes import EXPECTED


def compare(path, other):
    if not path.stat().st_size or path.read_bytes() != other.read_bytes():
        raise ValueError(f"mismatch between {path} and {other}")


def evidence(path):
    metrics, pcs = Counter(), Counter()
    for line in path.read_text().splitlines():
        fields = line.split()
        if len(fields) == 3:
            program, pc, count = fields
            pcs[program, pc] += int(count)
        else:
            key, count = fields
            metrics[key] = int(count)
    if not metrics["steps"] or sum(pcs.values()) != metrics["steps"]:
        raise ValueError(f"incomplete driver log at {path}")
    return metrics, pcs


def route_checks():
    stock = Path("build/driver-check-routes")
    native = Path("build/driver-native-routes")
    counts, hits = Counter(), Counter()
    for name in EXPECTED:
        for ext in ("driver", "audit", "log"):
            file = f"{name}.{ext}"
            compare(stock/file, native/file)
        metrics, pcs = evidence(stock/f"{name}.driver")
        log = (stock/f"{name}.audit").read_text().splitlines()
        expected = Counter({row.split()[1]: int(row.split()[-1]) for row in log if row.startswith("Z ")})
        actual = Counter()
        for (_, pc), n in pcs.items():
            actual[pc] += n
        if actual != expected:
            raise ValueError(f"{name}: driver counts disagree with the Z80 audit")
        counts.update(metrics)
        hits.update(pcs)
    if counts["steps"] != 1323776008 or counts["events"] != 1188895319:
        raise ValueError(f"fixed route counts changed: {counts}")
    with Path("build/driver/sites.csv").open() as fp:
        sites = {(r["program"], r["pc"]) for r in csv.DictReader(fp)}
    if hits.keys() - sites:
        raise ValueError(f"unmapped Z80 entries: {hits.keys() - sites}")
    with Path("build/driver/coverage.csv").open("w", newline="") as fp:
        writer = csv.writer(fp)
        writer.writerow(("program", "pc", "fixed_routes"))
        for program, pc in sorted(sites):
            writer.writerow((program, pc, hits[program, pc]))
    for program in ("clear", "driver"):
        print(f"{program}: {sum(p == program for p, _ in hits)} / "
              f"{sum(p == program for p, _ in sites)} addresses executed in six routes")
    print("Matched driver counts", dict(counts))


def chip_checks(rom, tmp):
    outputs = {}
    for mode in ("stock", "check", "native"):
        env = {k: v for k, v in os.environ.items() if not k.startswith("DB4A_")}
        env.update(DB4A_NATIVE="0" if mode == "stock" else "1", DB4A_DRIVER=mode,
                   DB4A_REPLAY="data/recordings/level1atredis.txt",
                   DB4A_SKIPINTRO="0", DB4A_WIDE="320", DB4A_TALL="224", DB4A_MOUSE="0",
                   DB4A_AUDIO_CHECK="1", DB4A_SAVE_AT=f"6200:{tmp}/{mode}.state")
        if mode != "stock":
            env["DB4A_DRIVER_LOG"] = str(tmp/f"{mode}.driver")
        binary = "build/db4a-port" if mode == "native" else "build/db4a"
        out = subprocess.run([binary, *([] if mode == "native" else [rom]), "6300"], env=env, text=True,
                             stdout=subprocess.PIPE, check=True).stdout
        if "invariants        : all clean" not in out or "frames simulated  : 6300 " not in out:
            raise ValueError(f"{mode} failed during audio check")
        result = re.search(r"chip checksums +: YM ([1-9]\d*) ([0-9A-F]{16}) PSG ([1-9]\d*) ([0-9A-F]{16})", out)
        if not result or int(result[1]) != 2 * int(result[3]):
            raise ValueError(f"{mode}: missing or unequal chip sample counts")
        outputs[mode] = result.groups()
        if mode != "stock":
            compare(tmp/"stock.state", tmp/f"{mode}.state")
    if len(set(outputs.values())) != 1:
        raise ValueError(f"audio mismatch: {outputs}")
    compare(tmp/"native.driver", tmp/"check.driver")
    print("Matched stock chip checksums and save in both driver modes", outputs["stock"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom")
    parser.add_argument("--routes", action="store_true")
    args = parser.parse_args()
    if args.routes:
        route_checks()
    else:
        with TemporaryDirectory(dir="build") as tmp:
            chip_checks(args.rom, Path(tmp))
