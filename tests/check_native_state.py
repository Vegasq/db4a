"""Exchange a live mission save between the stock and native-only audits."""
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

SAVE = 5000
SHOTS = (SAVE + 1, 5600)


def run(rom, prefix, native, resume=None, port=False):
    env = {key: value for key, value in os.environ.items() if not key.startswith("DB4A_")}
    env.update(DB4A_REPLAY="data/recordings/level1atredis.txt", DB4A_NATIVE=str(int(native)),
               DB4A_MOUSE="0", DB4A_SKIPINTRO="0", DB4A_WIDE="320", DB4A_TALL="224",
               DB4A_PPM=str(prefix), DB4A_RAMDUMP="1", DB4A_SHOTS=",".join(map(str, SHOTS)),
               DB4A_AUDIT_FILE=str(prefix.with_suffix(".audit")),
               DB4A_SEEDS=str(prefix.with_suffix(".seeds")))
    if resume:
        env["DB4A_LOAD"] = str(resume)
    else:
        env["DB4A_SAVE_AT"] = f"{SAVE}:{prefix}.state"
    # The state contains the number of the next frame to simulate.
    stop = SHOTS[-1] + 1
    frames = stop - (SAVE + 1 if resume else 0)
    binary = "build/native-audit" if native else "build/decomp-audit"
    if port and native:
        binary = "build/port-audit"
    log = subprocess.run([binary, *([] if port and native else [rom]), str(frames)], env=env, check=True,
                         capture_output=True, text=True).stdout
    marker = f"resumed from {resume} at frame {SAVE + 1}" if resume else "state saved to"
    if (marker not in log or f"frames simulated  : {stop} " not in log
            or "invariants        : all clean" not in log or "replaying " not in log):
        raise ValueError(f"{prefix.name} failed to reach the comparison frame")
    return [line for line in prefix.with_suffix(".audit").read_bytes().splitlines()
            if not line.startswith((b"UNIT ", b"NATIVE "))]


def check(rom, folder, port=False):
    stock, native = folder / "stock", folder / "native"
    restock, renative = folder / "restock", folder / "renative"
    if run(rom, stock, False) != run(rom, native, True, port=port):
        raise ValueError("uninterrupted audit mismatch")
    if stock.with_suffix(".state").read_bytes() != native.with_suffix(".state").read_bytes():
        raise ValueError(f"serialized machine states disagree at frame {SAVE}")
    before = run(rom, restock, False, native.with_suffix(".state"))
    after = run(rom, renative, True, stock.with_suffix(".state"), port=port)
    if before != after:
        raise ValueError("resumed audit mismatch")
    for frame in SHOTS:
        for kind in ("ram", "ppm"):
            suffix = f".{frame}.{kind}"
            expected = stock.with_suffix(suffix).read_bytes()
            for item in (native, restock, renative):
                if not expected or item.with_suffix(suffix).read_bytes() != expected:
                    raise ValueError(f"{item.name} {kind} mismatch at frame {frame}")
    print(f"Identical save at frame {SAVE}, both reload directions matched at {SHOTS}")


if __name__ == "__main__":
    with TemporaryDirectory(dir="build") as directory:
        check(sys.argv[1], Path(directory), "--port" in sys.argv[2:])
