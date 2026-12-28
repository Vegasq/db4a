"""One reviewed routine per trial. See docs/decompilation-plan.md."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

# Entry counts for 19,000 frames of the recorded mission at 320 pixels.
CALLS = {
    "00433C": 70845, "0049D0": 41, "004DA8": 13540, "0076FC": 9556,
    "00C652": 140, "01179A": 1002, "01108A": 3011,  # last is the control
}
FRAMES = (6000, 9000, 12000, 15000, 18000)
WORK = Path("build/decomp")


def packet(pc):
    source = Path("src/gen/blocks.c").read_text()
    header = f"static uint32_t blk_{pc}(void) {{"
    block = source.partition(header)[2].partition("\n}")[0]
    cycles = re.search(r"CPU.cycles \+= (\d+);", block)
    listing = re.findall(r"/\* ([0-9A-F]{6} .*?) \*/", block)
    if not cycles or not listing or listing[-1].split()[1] != "rts" or "m68k_unimplemented" in block:
        sys.exit("Block changed. Review the trial before continuing.")
    brief = f"""Implement one 68000 routine at ${pc} in readable C11.
Return a single file defining uint32_t candidate(void). Include "m68k.h".
Use CPU, the m68k_read/write helpers and flag helpers from include/m68k.h.
Memory is big-endian. Preserve register upper bits on partial writes, XNZVC,
the stack, and every RAM effect. RTS pops a long and returns that PC.
Add {cycles[1]} to CPU.cycles exactly once. No I/O, new state or calls to generated
code. Explain any assumptions in comments. If the contract is unclear, stop.

"""
    return brief + "".join(line.rstrip() + "\n" for line in listing)


def trial(pc, rom, build):
    candidate = WORK / f"{pc}.c"
    if not candidate.is_file():
        sys.exit(f"Expected reviewed C in {candidate}. Run make decomp-packet PC={pc}.")
    with tempfile.TemporaryDirectory(dir=WORK) as name:
        tmp = Path(name)
        hook = tmp / "lookup.c"
        binary = tmp / "trial"
        hook.write_text(f'''#include "native.h"
#include "m68k.h"
#include <stdio.h>
#include <stdlib.h>
extern uint32_t candidate(void);
/* Reject an invalid RTS before using its result, including in direct mode. */
static uint32_t checked_leaf(void) {{
    m68k_t before = CPU;
    uint32_t ret = m68k_read32(before.a[7]);
    uint32_t next = candidate();
    if (next != ret || CPU.a[7] != before.a[7] + 4 || CPU.pc != before.pc ||
        CPU.usp != before.usp || CPU.ssp != before.ssp || CPU.imask != before.imask ||
        CPU.super != before.super || CPU.trace != before.trace || CPU.stopped != before.stopped) {{
        fprintf(stderr, "{pc} invalid return, stack or CPU control state\\n");
        exit(1);
    }}
    return next;
}}
native_fn pilot_lookup(uint32_t pc) {{
    return pc == 0x{pc}u ? checked_leaf : NULL;
}}
''')
        # Route only this dispatcher's lookup to the trial, leaving cursor.o
        # and the existing settings, timing and differential checker intact.
        subprocess.run([*build, "-Dnative_lookup=pilot_lookup", "src/dispatch.c",
                        hook, candidate, "-o", binary, "-lm"], check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith("DB4A_")}
        env.update(DB4A_REPLAY="data/recordings/level1atredis.txt", DB4A_WIDE="320",
                   DB4A_MOUSE="0", DB4A_SKIPINTRO="0", DB4A_SEEDS=str(tmp / "seeds"))

        def run(exe, mode):
            result = subprocess.run([exe, rom, "19000"], env=dict(env, DB4A_NATIVE=mode),
                                    text=True, capture_output=True, timeout=180)
            if (result.returncode or "frames simulated  : 19000 " not in result.stdout
                    or "invariants        : all clean" not in result.stdout
                    or "no block for PC" in result.stdout):
                sys.exit(f"Trial failed in mode {mode}\n{result.stderr[:1500]}\n{result.stdout[:1500]}")
            return result

        checked = run(binary, "check")
        expected = f"[native] {CALLS[pc]} calls checked, 0 mismatched"
        if expected not in checked.stderr.splitlines():
            sys.exit(f"Expected {expected}\n{checked.stderr[:2000]}")
        print(pc, expected, flush=True)

        # The checker keeps the original results. Exercise the replacement
        # directly too, against a separate stock process.
        env.update(DB4A_SHOTS=",".join(map(str, FRAMES)), DB4A_RAMDUMP="1")
        for exe, mode in (("build/db4a", "0"), (binary, "1")):
            env["DB4A_PPM"] = str(tmp / mode)
            run(exe, mode)
        for frame in FRAMES:
            for ext in ("ram", "ppm"):
                stock, actual = [(tmp / f"{mode}.{frame}.{ext}").read_bytes()
                                 for mode in ("0", "1")]
                if not stock or (ext == "ram" and len(stock) != 65536) or actual != stock:
                    sys.exit(f"{pc} {ext} mismatch at frame {frame}")
        print(f"{pc} RAM and framebuffers identical at {len(FRAMES)} checkpoints")


if __name__ == "__main__":
    action, pc, *args = sys.argv[1:]
    pc = pc.upper()
    if pc not in CALLS:
        sys.exit("Choose a pilot PC from " + ", ".join(CALLS))
    WORK.mkdir(exist_ok=True)
    brief = packet(pc)
    if action == "packet":
        (WORK / f"{pc}.txt").write_text(brief)
        print(brief, end="")
    elif action == "check":
        trial(pc, args[0], args[1:])
    else:
        sys.exit("Use make decomp-packet or make check-decomp-pilot")
