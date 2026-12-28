# What remains to decompile db4a

Assessment of `1e8b557` and the European cartridge, 2026-12-27.

See the [M9 implementation plan](decompilation-plan.md) for dependencies,
test criteria and the six-routine model trial. This survey records the
original baseline. The [sixth replay](decompilation-plan.md#the-second-interpreter)
subsequently reached both menu branches and all six command streams.

**Start with the script interpreter and the code map.** REA exported
pseudocode for all 58 observed script callbacks, but Ghidra could not
decompile the interpreter that invokes them. Recovering its two dispatch
tables accounts for 59 of the 123 executed blocks that Ghidra left outside
procedure bodies. Keep the existing recompiler running as a reference
while replacing one tested routine at a time.

## Scope

The target here is readable, buildable source that reproduces cartridge
behaviour. That includes the 68000 program, the Z80 driver, game scripts and
the formats needed to load their data. The existing SDL frontends, hardware
models, input support and tests are already source. Keep them.

The cartridge can remain the source of asset bytes. Building without a ROM
would also require an asset extraction and packaging pipeline. Rebuilding a
byte-identical cartridge would add a separate compiler, assembler, linker and
layout matching project. Original names and comments generally require
external source or symbols.

## Measured baseline

REA identified a plain 1,048,576-byte Mega Drive image, checksum `$5E34`
verified. ROM maps at `$000000–$0FFFFF`, work RAM at `$FF0000–$FFFFFF`.
Of the first 64 vector slots, slot 0 holds the stack pointer, 62 point to
reset at `$000200` and slot 30 points to the level 6 interrupt at `$0017F4`.
The image SHA-256 is
`31979d1d9a5d6fe5c9ae95f3cfc1dd6f9f51e9e075268bb8a9f9ca57da847547`.

I regenerated the map and C in an isolated checkout using Capstone 5.0.7.
Both matched the existing outputs byte for byte.

| Measure | Result | Interpretation |
|---|---:|---|
| Decoded 68000 instructions | 41,107 | Includes speculative paths |
| Distinct bytes these decodes claim | 137,720 | The tracer reports 137,782 before deduplicating overlaps |
| Generated basic blocks | 11,977 | Dispatch units, often several per routine |
| Candidate entries in `starts` | 1,149 | Includes table slots and seeds, misses genuine calls |
| Discovery inputs and conflicts | 49 runtime seeds, 28 overlap pairs | Each needs provenance and a code or data decision |
| Indexed dispatches and remaining indirect sites | 52 and 26 | Both lists contain unfinished work |
| In-tree native overrides | 2 | Cursor scroll at `$706C` has a faithful mode. Placement at `$64D2` deliberately differs and rejoins at `$66F4` |

I counted the PC returned by each generated block before interrupt delivery
with `DB4A_NATIVE=0`, mouse off and 320×224 output. The runs used
`level1atredis.txt` for 19,000 and 95,000 frames and the three
[house selection routes](../tests/houses.sh) for 6,600 frames each.

| Run | Distinct 68000 blocks |
|---|---:|
| Recorded mission and transition | 6,855 |
| Same inputs followed by idle time | 7,206 |
| Atreides / Ordos / Harkonnen starts | 4,006 / 4,151 / 3,988 |
| Union | **7,372 of 11,977 (61.55%)** |

All five runs finished without unknown PCs or invariant failures. The
4,605 unseen blocks include untested paths and possible data. Neither the
61.55% replay coverage nor the 13.1% ROM footprint measures decompilation
progress. A trustworthy total routine count still needs a reviewed map.

## What REA recovered

I matched the final instruction of each executed block to its destination.
Only `JSR` and `BSR` edges counted as calls. This yielded **586 distinct
call targets** across the five runs. The comparison below uses exact entry
addresses. A jump into a procedure does not count as a call to its entry.

| Ghidra input | Inventory entries | Observed call targets listed | Observed EMC targets listed |
|---|---:|---:|---:|
| [Three initial seeds](../data/rea-ghidra.tsv) | 764 | 560 / 586 | 47 / 58 |
| All observed calls plus reset and VBlank | 791 | 586 / 586 | 58 / 58 |
| [Replay seeds](../data/rea-replay.tsv) | 791 | 586 / 586 | 58 / 58 |

The last profile adds just the 26 missing calls to the initial three
functions. It marks 159 observed indexed jump destinations as code inside
routines. Ghidra accepted all seeds. The new inventory also contains
`$005980`, a static call target that none of these runs called.

**779 pseudocode files were written and 12 procedures failed.** Of the 586
observed call targets, 575 produced pseudocode. A file can still contain a
truncated path, an incorrect signature or missing code. Six files warn of
unrecovered jump tables and four of truncated flow. One of the latter is
the raw loader's artificial entry at zero, where the vector table lives.
These counts describe tool output. They cannot establish a percentage of
source recovered.

### What needs manual review

1. **Reconnect the executed blocks.** I compared each block start against
   Ghidra's inclusive procedure ranges, including failed functions, and
   checked each gap with REA's instruction view. All 123 gaps decoded with
   matching bytes and no containing procedure. Six indexed jumps account
   for 42 of these block starts directly. Follow the subsequent branches
   and returns to assign the rest.

   | Region | Executed blocks outside procedures | Indexed jumps and counts of unassigned destinations |
   |---|---:|---|
   | Script interpreter | 59 | `$016F40` (16), `$01729C` (11) |
   | `$01F77A–$01FB98` | 42 | `$01F76C` (3), `$01FA70` (5) |
   | `$00978A–$009850` | 12 | `$009786` (4) |
   | `$02E18C–$02E1C6` | 7 | `$02E186` (3) |
   | `$049B1E`, `$049B2E`, `$049C14` | 3 | Trace register jumps and the return at `$049B2E` |

2. **Check the calling conventions.** Eleven procedures failed with
   `Cannot properly adjust input varnodes`. Start with `$0046D8` and
   `$004A6C` below. Then check `$0044C0`, `$00AEDA`, `$012AAE`, `$012D5A`,
   `$019B48`, `$019E0C`, `$01F622`, `$0468B2` and `$049A8C` against their
   callers. Only the last went uncalled in the five runs. The twelfth
   failure, `$016EF0`, exceeded Ghidra's bad-instruction limit. Its listed
   control flow has no successors at `$016F40`. Even after adding code
   seeds, REA sees the `JSR (A0)` at `$0171E0` without an enclosing function.
   The [later service work](decompilation-plan.md#shared-services)
   covers 200 blocks in five of the failed bodies using the ROM,
   the code map and differential tests. The export still records the failures.
3. **Reconcile the two inventories.** Excluding address zero, 63 Ghidra
   entries have no instruction at that address in the project map. REA
   reports 40 incoming calls to 15 of them, all from within this same set.
   Trace a path from a live caller or data pointer before promoting them.
   Conversely, 9 of 633 aligned direct call targets in the project have no
   Ghidra entry. All nine are downstream of the command interpreter below
   in the static map. Separately, review the apparent `BSR.B` at `$00BCBA`
   to odd address `$00BD23`. It was excluded from the count.

### An untested command interpreter

The REA export for `$0418D4` shows a word stream and an indirect call.
Its caller at `$030674` appears to pass the same argument six times.
The 68000 instructions show a second, word-sized argument selecting
streams 0, 1, 3, 5, 6 and 7. These correspond to the six nonzero pointers
in the eight-entry table at `$04190E`. Recover this format separately
from the FORM/EMC2 files.

The loop at `$0418F2` reads a word through A2. Zero stops the loop.
Otherwise the word is a byte index into a table of 16-bit offsets at
`$04192E`. The call at `$041900` has 26 candidate handlers. Some consume
additional words or redirect A2. Follow those effects to find command
boundaries. A linear scan for zero would also stop at zero-valued operands.

| Candidate calls missing from Ghidra | How to reach them in the static map |
|---|---|
| `$0418A4`, `$041662`, `$04176A` | Handlers starting at `$041964`, `$041970`, `$041980` |
| `$01314A`, `$0131C0`, `$0131F8` | Handlers starting at `$041A3E`, `$041A50`, `$041A5A` |
| `$0417E0` | Called from `$04176A` |
| `$013134`, `$013144` | Called from `$0131C0` |

For a new replay, watch for D3's low word equal to 2 or 3 at `$009472`.
Those paths call `$030674` through `$0094B2` or `$0094BA`. Record the
stream address, A2 before and after each handler, and the D0 result.
None of the five runs reached `$0418D4`. Which streams and handlers
actually execute remains open.

## The script layer

REA found script names and chunk tags. The 68000 lookup at `$004A30`
walks pairs of big-endian name and data pointers starting at `$052C2C`.
Parsing to the null name at `$052D54` gave **37 entries** in this directory.
Four are FORM/EMC2 scripts, six are configuration or region files and 27
are scenarios, nine per house. The scenarios have binary fields despite
their `.INI` suffix. Other resources exist outside this directory.

The loader at `$016D30` constructs the filename. Code at `$016D7E` installs
the callback table at descriptor offset `+$10` and looks up the chunks.
All four scripts have an `ORDR` entry table and a `DATA` word stream.
Follow the cartridge's chunk walk and `$FFFFFFFF` terminator. In these
files the size word equals the distance from FORM to that terminator.

| Script | ROM | Descriptor in RAM | Callback table | Candidate indices in script | Indices seen | Calls in 95,000 frames |
|---|---|---|---|---:|---:|---:|
| UNIT | `$04E180` | `$FFC1B0` | `$0FED20` | 53 | 44 | 163,575 |
| TEAM | `$04E022` | `$FFC1E0` | `$0FECE4` | 12 | 6 | 512 |
| BUILD | `$04DB28` | `$FFC1C8` | `$06B998` | 14 | 10 | 2,567 |
| PLAYER | `$04DF5A` | Unknown | Unknown | 3 | Unconfirmed | Unattributed |

### A calling convention the pseudocode misses

The decompiled loader shows calls to `$004A6C` and `$0046D8` with empty
argument lists. Both helpers actually read a 16-bit, one-based directory
index at `SP+4` followed immediately by a 32-bit chunk tag at `SP+6`.
Do not insert padding. A replay probe checked all 15 calls in 95,000
frames against the directory and chunk bytes. The block transitions and
execution counts matched the original run.

| Entry | Observed result | Test case for UNIT, directory index 4 |
|---|---|---|
| `$004A6C` | D0 gives the even-rounded payload size in bytes or zero when absent | TEXT 0, ORDR 54, DATA 5,352 |
| `$0046D8` | A0 and D0 both hold the payload address on success | ORDR `$04E194`, DATA `$04E1D2` |

For a first typed descriptor, use the loader stores at `$016D7E–$016E76`.
TEXT, DATA and ORDR pointers occupy offsets `+$00`, `+$04` and `+$08`.
ORDR and DATA **word** counts occupy `+$0C` and `+$0E`. Keep the callback
pointer at `+$10` and the flag word at `+$14`. Test an absent tag and an
odd-sized payload separately. All three loaded scripts had even sizes.

### Interpreter coverage

The interpreter at `$016EF0` fetches words and dispatches through
`$016F40`. Opcode 14 enters `$0171CC`, which indexes the callback table
with the low byte of D1, calls through A0 at `$0171E0` and stores the word
result at `A2+$08`. A linear scan using those operand rules put every
`ORDR` offset on an instruction boundary. Reachability still needs control
flow analysis. No PLAYER registration was identified in the three setup
calls at `$016C1E`, `$016C3C` and `$016C5A`.

The 95,000-frame run logged **166,654 calls through 60 table slots to 58
distinct targets**. A repeat with table and index probes reproduced the
original block transitions and counts. All observed indices appeared in the
static scan. The next tests should target the remaining candidate indices
(decimal), then determine whether any are unreachable.

| UNIT | TEAM | BUILD |
|---|---|---|
| 9, 11, 18, 19, 30, 33, 35, 48, 54 | 5, 6, 7, 9, 10, 13 | 6, 8, 9, 11 |

The same 95,000 frames give three concrete regression tests. I checked
each selector histogram against the recorded destinations.

| Dispatch | Executions | What to test |
|---|---:|---|
| Primary opcode at `$016F40` | 745,331 | 17 opcode values reached 16 arms. Opcodes 3 and 4 share `$017036`. Decode the 32 offset words at `$016F44` as data. |
| Opcode 17 at `$01729C` | 38,938 | Suboperations 0 through 10 ran. UNIT contains two candidates for suboperation 12, arithmetic right shift, at `$04EC12` and `$04EC38`. Check reachability. |
| UNIT[0] at `$04500C` | 80,310 | 13 of 20 selectors ran. Exercise 3, 8, 9, 12, 13, 16 and 17 and the out-of-range path. |

The second table has a boundary worth checking. The mask permits 32
values, yet only 31 offset words fit between `$0172A0` and the first
handler at `$0172DE`. Test index 31 explicitly before assigning it any
semantics. The handler bytes themselves must stay out of the offset table.

### A tested first replacement

UNIT[16], TEAM[0] and BUILD[0] share `$01108A`. This single block reads
a signed word from a script stack, divides by five and writes the quotient
two bytes before the context. Its game-level purpose still needs a name.
The caller also sees the remainder in D1, the changed A0, condition codes,
the popped return address and 246 modelled cycles.

I linked a C implementation into an isolated headless build as its only
override. The existing checker reported **14,461 calls and zero mismatches**
over 95,000 frames. With the replacement running directly, all 65,536 RAM
bytes and framebuffer files matched the unmodified generated path at frames
6,000, 9,000, 12,000, 15,000 and 18,000. The prototype is outside the
shipping build. This checks equivalence to db4a on those inputs. Independent
hardware fidelity remains a separate test.

## Work in dependency order

1. **Make the code map trustworthy.** In [trace.py](../tools/trace.py),
   classify calls by the base mnemonic. The exact `bsr` test misses
   `bsr.b` and `bsr.w`. Of 96 distinct aligned in-ROM BSR destinations,
   75 are missing from `starts` even though they have blocks, and 60 of
   those ran. Record the source and confidence of each seed, call, branch,
   return and data reference. Preserve legitimate fall-through boundaries.
   Review the 28 overlaps, starting with the offset words mistaken for code
   around `$0172A0`, `$049D50` and `$049E2A`.
2. **Check dispatch edges against execution.** Of 26 indirect sites, 19
   produced 94 distinct site/target pairs. The seven unseen sites were
   `$0006B4`, `$00076C`, `$000F4C`, `$012C92`, `$041900`, `$049B74`
   and `$049BB4`. Classify register returns separately from callbacks.
   Of 52 reported tables, 35 ran. Four transfers reached inline arms
   missing from both the recorded slots and targets. These already
   run via [seeds](../data/seeds.txt). Fix [jumptab.py](../tools/jumptab.py)
   and add regression cases before retiring any seeds. `$049C42` has an
   empty table record and looks like a computed branch to `$049B76`.

   | Dispatch instruction | Observed inline destination missing from its table |
   |---|---|
   | `$00852A` | `$008534` |
   | `$02E186` | `$02E190` |
   | `$02E206` | `$02E210` |
   | `$02E266` | `$02E270` |

3. **Separate code from data before expanding instruction support.** All
   operands parsed, yet [recomp.py](../tools/recomp.py) emitted six
   `MOVEP.W` stubs. None ran. `$054510` and `$05451A` fall inside
   REGION.INI text. Review `$06B66C`, `$06B6D2`, `$06B6D8` and
   `$06BA1C` as likely data near the BUILD table. Conversely, seven
   candidate entries in `$0C7D0E–$0C7E9E` ran. A single address cutoff
   would discard real code. Track every range as code, script, table, asset,
   padding or unknown, with references from its consumers.
4. **Recover typed game state and scripts.** Name the script descriptors,
   stack frames, callbacks, entity records, camera and map fields. Start
   with endian-safe accessors over existing RAM. Build an EMC disassembler
   and round-trip encoder, resolve PLAYER usage, and test each opcode and
   callback. Decode and test the six command streams at `$04190E` separately.
   Trace writes to `$FFE002` and the seven observed destinations
   of the VBlank call at `$00181A` to connect menus, gameplay and transitions.
5. **Convert routines in small groups.** Begin with script leaves, then
   units, teams, construction and mission logic. For camera work split
   `$0079CA` at its call into `$0078CC`, which updates camera RAM and
   invokes map drawing. Reuse [map observations](../src/mapview.c) and
   [sprite predictions](../src/objects.c). Preserve object mutations and
   timing when replacing the emitter at `$001088`. Keep optional controls
   separate. Retain the generated implementation for differential tests.
6. **Recover the Z80 program separately.** The copy loop at `$00153E`
   through `$00155C` loads 6,282 bytes from ROM `[$00294E,$0041D8)`
   into Z80 RAM at zero. The five runs reached 2,146 distinct Z80 PCs.
   [z80scan.py](../tools/z80scan.py) is a starting point. Map reset,
   interrupt `$0038`, bank switching, the `$1B20/$1B21` handshake and
   timed sound-chip accesses. Compare bus events against the existing core.
   Controller reads also occur directly on the 68000 through A0 at
   `$000F12` and `$000F22` after `$000ECA` selects port 1.

**First milestone.** Recover the two resource helpers and assign the 59
executed interpreter blocks to their paths through the two dispatch tables.
Regenerate a map that explains all four inline arms, separates offset data
from instructions and links the three observed EMC tables to their targets.
Reproduce the 15 helper results, the three selector histograms and the
baseline replays with zero new unknown PCs. Then move the shared callback
into a dedicated script module with a per-routine check count so a passing
cursor test cannot hide an untested callback.

## Verification and exit criteria

The clean build passed `make test check-operands`, `check-native` (9,093
cursor calls, zero mismatches), `check-state`, `check-objects` and
`check-houses`. The external CPU vectors, Z80 exerciser and Genesis Plus GX
reference were absent from `ref/`. The project's documented timing,
rendering and audio differences remain open.

- Extend [native_verify](../src/dispatch.c) before replacing hardware-facing
  code. It rewinds CPU and work RAM, checks D/A registers, XNZVC, cycles
  and exit PC, and stops after 512 reference blocks. Add checks for the
  remaining CPU state and isolate VDP, audio, Z80 and bus effects so they
  happen once. Preserve interrupt and scanline boundaries. Compare longer
  routines at checkpoints or in separate processes.
- Maintain a per-routine ledger of addresses, callers, state, I/O, test
  cases and status. Track reviewed code, executed blocks and verified
  replacements separately. Require no unexplained transfers, overlapping
  decodes, executable stubs or unclassified cartridge ranges at sign-off.
- Cover all 27 scenarios, optional screens, unusual orders, wins, losses,
  transitions and saves. Compare state, frames and timed I/O against both
  the generated baseline and an independent reference. Require a production
  build that runs without generated 68000 blocks or executing the original
  Z80 driver, with all shipped scripts accounted for in readable form.

## REA setup and verification

REA 7.2.0 with Ghidra 12.2 and OpenJDK 27.0.1.1 produced the same
pseudocode for `$01108A` through the CLI and a fresh Codex MCP server.
The installation uses `rea config` to store `GHIDRA_INSTALL_DIR` and
`JAVA_HOME` for REA. Restart an already running REA server to pick up
changes to these settings.

Run from the repository root with the verified European cartridge.

```bash
rea doctor --client codex --provider ghidra
rom="roms/Dune-The-Battle-for-Arrakis_Genesis_EN/Dune - The Battle for Arrakis (E).bin"
REA_GHIDRA_SEED_FILE="$PWD/data/rea-ghidra.tsv" \
  rea decompile "$rom" 0x1108A --provider ghidra \
    --target-format raw-binary --architecture m68k --entry-point 0x0
```

The raw loader maps file offset zero to the supplied entry point. Keep
that base at zero. The [seed file](../data/rea-ghidra.tsv) supplies the
reset, VBlank and callback addresses and our names for them. Scope it to
this ROM only. For MCP, pass the absolute seed path when starting a
dedicated server. Ghidra's local Unix socket must be available to REA.

To reproduce the larger inventory, use the replay profile by itself.
It already contains the three original seeds. Give each fresh export
its own output directory.

```bash
mkdir -p build/rea
out=$(mktemp -d "$PWD/build/rea/export.XXXXXXXX")
REA_GHIDRA_SEED_FILE="$PWD/data/rea-replay.tsv" \
  rea decompile-all "$rom" --provider ghidra --target-format raw-binary \
    --architecture m68k --entry-point 0x0 --output "$out/functions-export"
```

Read `decompile-index.json` in the output directory for procedure ranges,
status and diagnostics. REA uses the `.c` extension for pseudocode. Keep
these files separate from the build. For a failed function use REA's
`analyze_function` to inspect the listing, callers and control flow.
Use `inspect_native_instruction` for unassigned addresses. Compare 68000
bus addresses after masking to 24 bits.

The decompiler recovered the indexed signed word, division by five,
write at context minus two and return value. Check registers, flags and
cycles against the 68000 instructions. Ghidra's language also accepts
68040 instructions. The project tools and isolated probes supplied the
map and replay measurements. REA supplied the inventories, instruction
listings, pseudocode and failure diagnostics.

## Evidence

| REA observation | Evidence ID |
|---|---|
| ROM header and checksum | `ev_3b8b494807bf453bc2b4c6e33f36696679267fa64954bc3c6d93dc8ff022b733` |
| First 64 vector slots | `ev_6ca7e7b3769f9c0d6cfdbcbbb0b2de03263fc7d9388d0e538f4aab2b3c421bae` |
| Region text window | `ev_d867f39c12d7b30ea2da9e2e7abf485cd93ce36fb60cfae82c8a8ba61578787d` |
| Script identifiers and tags | `ev_276200a29274b4683fe0c8a773a89d92a722623063ce5c8d70cd38bd9984f43c` |
| Directory names | `ev_23d07de21b15798307977ede65336f7e54eabecf0a6d6b22ff9cba5b34855f65` |
| Ghidra callback via Codex MCP registration | `ev_f64fe3b3797da888395deb72ff60d25d9b40c45078396c6b50d278acf29a8a8a` |
| Three-seed inventory | `ev_41868595b0b4b4823be5aad407eac7dd3eef86c90fd91e683b2cdacce251e2d2` |
| Observed call inventory | `ev_4cc8ff27f2d09c487a0a1af72987420ba7282915236e964d4b0910e58602b358` |
| Replay inventory | `ev_cfa22dca804564e23b46d1d6ebda41f1027ff2b8bf52a4ba854ebe60b6422c6d` |
| Pseudocode export and failures | `ev_fbe2c259d7e5813e347da3e0c6e2622e41ab55f0c1dd8e24125a2efd41c39252` |
| Interpreter control flow | `ev_5be597a4d817bbda3cda9367962e6e539e54176fb85da3eb4a3b9f2165645731` |
| Callback instruction after code seeding | `ev_37133555e39f7e4db47088af7b0427a5b0f4a88087d397ee0b5bb550e3c0d4cb` |
| Chunk size helper | `ev_86f20d883fce5a351d722a8cdb014838cd63567e01aab842d83935493ac07a5a` |
| Chunk pointer helper | `ev_58b95f1ab5eae207130beaf48249c4dcce6710469242425b8887af0440813d3a` |
| Script descriptor loader | `ev_00fcc22ce0c8388cdc0965acee5b702af567129b82e67d8f214f600aa7fea6c5` |
| UNIT[0] selector | `ev_416951f3dc71f3185d7c05c272de5399174a0e976127f6709139aa4757c35275` |
| Incoming calls at `$029E3E` | `ev_954cb46f68720ca06e6558e8c32294f39cc978947ac136ec602554415c453ba3` |
