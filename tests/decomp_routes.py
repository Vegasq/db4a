"""Compare pre-interrupt block edges and Z80 PC counts with the D0 baseline."""
import argparse
import hashlib
from collections import Counter
import os
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import commands
from decomp_report import LEAVES, checked_counts

# Sorted M and Z rows from the generated blocks at 1e8b557.
# Hash counts as well as the set of edges.
EXPECTED = {
    "mission": "8b59e80ac4221f7d4bce865f000568c79104df88e3f9acc731383350f9b62cbf",
    "house0": "ed0890837b4d818828047e575e9ebf5031a24d81f4596fa05b2e19585470fd30",
    "house1": "f64dce244b90a8988fb09b7e7358c3f8cb969cf97bf6e2816b64be36ca6fd952",
    "house2": "c7a40a65ff212b3f1a0b483f0e5e7edce92f1e93dd40520dc8f13268e145225c",
    "extended": "55288b4490badd83e15cbbb9143a2cc45fcc1fb4b0b71f97ca74f772d14d9c83",
    "menu": "5e18369773cc78af286c42eafee0dfc7c596cbb382cbad5726a3ddd540abca78",
}
# All 15 helper calls and 32 rows of opcode, suboperation and UNIT[0] counts.
VM = "8cd330fa823a193d0b2d9bc4695c73460ad62e80b3c7c6a557e153e238842ca7"


def run(name, rom, folder, scripts=False, native_only=False, driver=None):
    env = {k: v for k, v in os.environ.items() if not k.startswith("DB4A_")}
    env.update(DB4A_NATIVE="1" if scripts else "0", DB4A_MOUSE="0", DB4A_WIDE="320", DB4A_SKIPINTRO="0",
               DB4A_SEEDS=str(folder / "unknown.txt"), DB4A_AUDIT_FILE=str(folder / (name+".audit")))
    if driver:
        env.update(DB4A_DRIVER=driver, DB4A_DRIVER_LOG=str(folder / (name+".driver")))
    if name == "menu":
        # Select the third item, then wait for the menu's idle timeout.
        frames = 50000
        env.update(DB4A_HOLD="8", DB4A_PRESS="2400:down,2460:down,2560:start")
    elif name.startswith("house"):
        frames = 6600
        moves = [f"{2760 + 60*i}:right" for i in range(int(name[-1]))]
        presses = ["2400:start", *moves, *(f"{i}:b" for i in range(3100, 5400, 200))]
        env.update(DB4A_HOLD="8", DB4A_PRESS=",".join(presses))
    else:
        frames = 95000 if name == "extended" else 19000
        env["DB4A_REPLAY"] = "data/recordings/level1atredis.txt"
    binary = "build/native-audit" if native_only else "build/decomp-audit"
    if native_only and driver == "native":
        binary = "build/port-audit"
    result = subprocess.run([binary, *([] if native_only and driver == "native" else [rom]), str(frames)], env=env,
                            stdout=subprocess.PIPE, text=True, check=True)
    (folder / (name+".log")).write_text(result.stdout)
    if f"frames simulated  : {frames} " not in result.stdout:
        sys.exit(f"{name} stopped before frame {frames}")
    check(name, folder, scripts, native_only)
    if name == "menu":
        commands.verify(Path(rom).read_bytes(), folder / "menu.audit", folder / "commands.csv")


def check(name, folder, scripts=False, native_only=False):
    log = (folder / (name+".log")).read_text()
    if "no block for PC" in log or "invariants        : all clean" not in log:
        sys.exit(f"{name} failed, see {folder}/{name}.log")
    rows = (folder / (name+".audit")).read_bytes().splitlines(keepends=True)
    edges = sorted(r for r in rows if r.startswith((b"M ", b"Z ")))
    if hashlib.sha256(b"".join(edges)).hexdigest() != EXPECTED[name]:
        sys.exit(f"{name} block transitions or Z80 PC counts changed in {folder}/{name}.audit")
    if scripts:
        counts = [(int(pc, 16), int(n)) for kind, pc, _, n in map(bytes.split, edges) if kind == b"M"]
        vm = sum(n for pc, n in counts if 0x16e78 <= pc <= 0x173e8)
        callback = sum(n for pc, n in counts if pc in LEAVES)
        if f"NATIVE {vm} {callback}\n".encode() not in rows:
            sys.exit(f"{name} missed a native script entry")
        expected = Counter()
        for pc, n in counts:
            if pc not in LEAVES and not 0x16e78 <= pc <= 0x173e8:
                expected[pc] += n
        # The standalone run needs no fixture logs or generated functions.
        if not native_only and expected.keys() - checked_counts("unit").keys():
            sys.exit(f"{name} reached a gameplay PC without a checked implementation")
        actual = {int(pc, 16): int(n) for _, pc, n in
                  (r.split() for r in rows if r.startswith(b"UNIT "))}
        if actual != expected:
            sys.exit(f"{name} native unit counts differ from the reference edges")
        total = sum(n for _, n in counts)
        native = vm + callback + sum(actual.values())
        if total != native:
            sys.exit(f"{name} accounted for {native} of {total} steps in native C")
        print(f"{name}: {vm} interpreter steps, {callback} leaf calls, "
              f"{sum(actual.values())} native unit steps at {len(actual)} PCs")
    if name == "extended":
        stats = b"".join(r for r in rows if r.startswith((b"CHUNK ", b"SLOT ")))
        if hashlib.sha256(stats).hexdigest() != VM:
            sys.exit("Resource helpers or interpreter selectors changed")
    blocks = {r.split()[1] for r in edges if r.startswith(b"M ")}
    print(f"{name}: {len(blocks)} blocks, all transition and Z80 counts matched", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom")
    parser.add_argument("routes", nargs="*")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--scripts", action="store_true")
    mode.add_argument("--native-only", action="store_true")
    parser.add_argument("--driver", choices=["native", "check"])
    args = parser.parse_intermixed_args()
    if args.driver and not args.native_only:
        parser.error("--driver requires --native-only")
    folder = Path(f"build/driver-{args.driver}-routes" if args.driver else
                  "build/native-routes" if args.native_only else
                  "build/script-routes" if args.scripts else "build/routes")
    folder.mkdir(exist_ok=True)
    for route in args.routes or EXPECTED:
        if route not in EXPECTED:
            parser.error(f"unknown route {route}")
        run(route, args.rom, folder, args.scripts or args.native_only, args.native_only, args.driver)
