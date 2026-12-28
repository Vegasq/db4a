# M9 · Full decompilation implementation plan

**All 12,442 mapped 68000 block starts have checked C implementations.**
The latest review added 548 implementations and separately removed 57
speculative labels using [ROM evidence](../tools/decomp_data.py).
The map can still miss real entry points. Its size measures neither
complete playthrough coverage nor the amount of readable game logic.

All 8,182 distinct blocks reached by six fixed routes, fourteen
recordings and a [campaign retry](#main-loop-evidence) have native
implementations. The retry wins the first mission, loses the second
and starts it again using only recorded and scripted controller input.
The remaining 4,260 checked blocks have fixture coverage only.

The EMC interpreter, all 79 resolved callback slots, the title command
interpreter, the main loop and the campaign screens run in C. Three
PLAYER indices still lack a known table. The scenario tests load all 27
missions and exercise both outcomes with controlled counters. Full
playthroughs and independent timing checks remain open.
The [standalone port](sound-driver.md) also runs both sound programs
in C. It builds without the generated 68000 functions and Z80 decoder.
The default build links [extracted resources](assets.md#standalone-executables)
and runs without an external image. The reference still loads the ROM.
Scripts, transfers and saves continue to use the original address values.

The generated code remains available for comparison. The smaller-model
trial is paused with no accepted answers. Keep local inference off. Builds,
replay tests and packet generation require no model server.

The goal is a readable, buildable port with the original behaviour. Keep
the ROM as an asset source and retain the generated implementation as a
test reference. Rebuilding a byte-identical cartridge and distributing a
ROM-free port are separate goals. See the [REA assessment](decompilation.md)
for addresses, replay evidence, tool settings and unresolved questions.

## Work queue

Each row has an independent deliverable. Take one at a time on a given
subsystem. Record progress in the [journal](journal.md) with the PC range,
evidence, exact test, counts and remaining gaps.

| ID | Starts after | Work and files | Completion test |
|---|---|---|---|
| D0 | Done for `1e8b557` | Baseline and [REA entry seeds](../data/rea-replay.tsv) | Five replay routes, 586 observed call targets listed, 123 executed blocks outside Ghidra bodies enumerated |
| D1 | Paused | Benchmark the six leaves below in temporary builds | Record independent results for both models, including rejected attempts and review time. Decide where to use the cheaper one |
| D2 | Verified | Fix sized BSR recognition in `tools/trace.py`, inline arms and offset data handling in `tools/jumptab.py`. Add tests for the four observed gaps and 28 overlapping decodes | Regenerate in a clean build. Explain every lost or added block. All five routes finish with no unknown PCs. Retain before/after edge and coverage probes as reproducible tests |
| D3 | Verified | Recover the stack arguments and return registers at `$0046D8` and `$004A6C`. Type the resource descriptor. Decode the two dispatches in `$016EF0` | Reproduce all 15 helper results. Assign the 59 executed interpreter blocks, explain the 31-word table limit and match the opcode and selector histograms |
| D4 | Single blocks and selected bus operations verified against generated code | Compare per-PC counts, CPU, RAM, budget and interrupt boundaries. Capture ordered bus operations in `src/native_bus.c` | Reject a zero-hit replacement, wrong exit, changed flag, missed write, cycle error or mismatched bus access. Check independent device timing before combining blocks |
| D5 | VM and all 76 resolved callback entries verified, PLAYER open | Port the shared `$01108A` callback into a script module. Write a decoder and encoder for all four EMC files. Migrate verified leaves, then their callers | Match 14,461 calls in 95,000 frames. Round-trip all four files. Account for PLAYER, all observed slots, and the unexercised indices. Demonstrate the direct path and the checked path |
| D6 | Six command streams ported, all 333 mapped blocks in the 12 failed REA exports checked | Trace the [second command interpreter](decompilation.md#an-untested-command-interpreter). Map its six streams, trace the nine missing targets and classify the 63 Ghidra-only entries | Exercise the D3=2 and D3=3 paths at `$009472` or document why unreachable. Resolve every executed block still outside a body, every remaining decompiler failure and every suspected data range |
| D7 | All observed 68000 blocks checked, full mission coverage open | Convert scripts, unit and team logic, construction, map, cursor, menus, mission progression and hardware integration in separately tested groups | Track callers, named state, effects, tests and replacement status per entry. Exercise all 27 scenarios, transitions, wins, losses and saves. No unexplained executable stubs or transfers |
| D8 | C driver verified against current core, independent timing open | [Sound driver](sound-driver.md), command handshake, bank mapping and chip access times | Match timed bus events and audio checks against the current core and an independent reference. No execution of the original driver in the production build |
| Assets | Lossless build, 203 editable sheets, 33 cards, 29 color tables and a whole background | [Asset extraction](assets.md), then more composed pictures and independent asset loading | Byte-identical stock image, guest upload comparisons, custom art boots, clean compile from parts |
| D9 | Default builds use linked resources and native C, full D7 and D8 validation remains open | Remove the production dependency on generated CPU blocks. Keep a reference build for comparison | Build from clean checkout, classify remaining cartridge ranges, run the full suite on supported platforms and compare state, frames and timed I/O to an independent reference. Report known baseline differences separately |

## Reproduce the completed work

Run from the project root with the European ROM in place.

```sh
make all check-operands check-codemap check-emc
make check-decomp-routes check-decomp-report
make check-decomp-shadow
make check-campaign
make check-native-only check-native-recordings check-native-state
make check-native FRAMES=95000
make check-port check-retry
make assets check-assets check-asset-build check-unit-bars
make check-asset-reads
```

- `check-codemap` checks 108 aligned, in-ROM BSR destinations and 52
  resolved dispatch sites. The map has 42,838 instructions, 12,442 blocks,
  zero overlapping decodes and 30 remaining indirect sites. At D2 the
  earlier map had 11,951 blocks. Compared with
  `1e8b557`, all retained C block bodies were byte-identical. No blocks
  were added. The 26 removed starts were 7 offset words in the table at
  `$0172A0`, 8 each at `$049D50` and `$049E2A`, two pointers into
  instructions at `$009000` and `$00FF00`, and the two-word decode at
  `$00E000` inside the table at `$00DFEE`. The latest
  [boundary review](#generated-services-and-next-work) resolves the
  masked menu slots and removes all six false MOVEP decodes.
- `check-emc` writes script listings to `build/emc/` and checks every
  possible first word, truncated operands, branches and exact file bytes.
  `check-decomp-routes` checks the original five routes plus the menu
  replay below. It writes per-route counts and three CSVs to
  `build/routes/`. `interpreter.csv` assigns all 59 observed handler blocks
  to possible opcode paths, retaining shared tails. At `$0172A0`, index 31
  would read the first handler instruction as offset `$7000` and branch
  to `$01E2A0`. No script or replay uses it. The test reserves 31 words.
- `callbacks.csv` links script operands to table entries and extended
  replay counts. The 15 helper returns, three live descriptors and all
  166,654 calls across 60 slots agree with the script bytes. Of the 79
  statically referenced slots with a known table, 19 were unused in that
  replay. PLAYER references 0, 6 and 11. Their targets and counts stay
  blank until the descriptor or another registration path is found.
- `check-native` checks each replacement independently. It exercises the
  shared callback on 54 signed, aliasing and interrupt cases, injects
  errors, and compares direct execution against stock RAM and pixels.
  In 95,000 frames the callback matched 14,461 times and the cursor
  entry 49,212 times. Each faithful cursor step now yields at the
  original boundary. Five RAM and pixel pairs matched through frame 94,000.
  The [bus checker](natives.md#scheduling-and-hardware-access) executes
  each device operation once. The reference supplies the read values.
  Ordered writes and reads must agree on address, width, block cycle
  and control state. Independent device timing remains open.
- `check-decomp-recordings` uses all recorded inputs at 400×224, runs
  600 frames past each last input and compares stock and native RAM
  and framebuffers at three checkpoints each. The test also compares
  machine reports, block transitions, Z80 counts and EMC observations.
  `build/recording-routes/coverage.csv` lists visits by recording.
  `check-decomp-shadow` repeats both runs and adds per-step checks
  in a third run. Its output goes to `build/recording-shadow/`.
  Both tests retain recorded mouse input and force faithful cursor
  code, including when an event enables mouse mode during playback.
- `check-decomp-report` includes the unit and VM fixtures and
  `check-script-routes`. It checks the mission schedule, 863 entry
  counts and the VBlank destinations. A temporary registry with
  three entries removed tests that the reports detect direct,
  indirect and ordinary branch destinations still using generated code.
  The [residual checks](../tests/check_decomp_report.py) verify the 57
  labels and expose a hidden frame clock as an observed unknown.
- `make check-campaign` runs the [scenario fixtures](../tests/test_scenario.c)
  for each house and mission twice. After loading the world it sets the
  object counts, displayed balance and deadline inputs to trigger a win
  or loss. It retains the scenario masks and real screen calls, then
  re-enters the request check at `$0125CA` for 27 retries and 24 advances.
  Three final wins run through credits and reset. The 135,301,233
  checked steps are separate from replay coverage.
- `make check-native-only` builds `build/native-audit` directly from
  the address index and native modules. It needs the ROM and neither
  generates nor links `src/gen/blocks.c`. A missing native PC fails
  immediately. It compares all six routes with the original edge and
  Z80 count hashes. See `build/native-routes/`.
- `make check-native-recordings` compares that same binary with the
  stock reference across the recording corpus. It builds the reference
  separately and writes `build/recording-native/`.
- `make check-native-state` compares the serialized machine state at
  frame 5,000, then exchanges the saves between the two audit builds.
  Both must reproduce the uninterrupted RAM and picture at frames 5,001
  and 5,600 and agree on the resumed transitions and Z80 counts.

### The native EMC interpreter

[The implementation](../src/script_vm.c) replaces 108 blocks from
`$016E78` through `$0173E8`. It sets up the context, starts a script
from its ORDR entry, checks for a live instruction pointer, decodes
operands and executes each opcode. Each C step yields at its original
68000 block boundary. The guest CPU and RAM hold all continuation state.
This preserves the opportunity for a scanline latch or interrupt between
parts of a single script operation. The cartridge still supplies script
bytes, dispatch offsets and callback pointers.

[The callback module](../src/script.c) implements nine entries. Field
offsets below refer to the current object pointed to by a RAM global.

| Entry | Users | Operation | Calls in 95,000 frames |
|---|---|---|---:|
| `01108A` | UNIT[16], TEAM[0], BUILD[0] | Divide signed argument by five | 14,461 |
| `00C652` | BUILD[13] | Read word at +5C | 851 |
| `02E520`, `02E52C`, `02E538` | TEAM[2], [12], [13] | Read words at +04, +06, +1A | 104, 104, 0 |
| `045F82`, `0446C4`, `0112EE` | UNIT[11], [14], [38] | Clear D0 and set MOVE flags | 0, 2, 26 |
| `045A88` | UNIT[39] | Return with D0 and flags unchanged | 1 |

`make check-script-vm` compares 46,910 synthetic steps with the generated
code. It exercises all 108 VM blocks and all nine leaves, including the
two missing from gameplay. It checks 673 callback instructions across all
79 known slots using their ROM bytes. It verifies that each of the 76
distinct destinations starts a cartridge block and has exactly one
native implementation in the script or gameplay registry. It runs the nine leaves and
supplies a controlled return value for other targets. The UNIT tests
below exercise the multi-block callbacks separately.

`make check-script-routes` runs those native entries directly, including
the faithful cursor implementation. All six routes match the original
counts for each 68000 edge and each Z80 PC. The extended replay exercised
81 VM blocks and seven leaves. In the separate full check, 6,075,422
interpreter steps, 15,549 script callback calls and 49,212 cursor calls
matched. The checker compared CPU state, exit PC, cycles and all work RAM.

**PLAYER remains unresolved.** Only `$016C1E`, `$016C3C` and `$016C5A`
call the known filename builder. Its only downstream loader call is at
`$016D5E`. The setup trace confirms UNIT, TEAM and BUILD. The only
case-insensitive occurrence of PLAYER in this ROM is its directory string
at `$052D62`. The only absolute long pointers to that string and the
file occur in directory entry 2. This leaves indirect or computed access
open. Keep the 18 PLAYER callback instructions out of target counts.

### Native unit queries and object helpers

The first 18 multi-block UNIT callbacks below account for 144,986
dispatches in 95,000 frames. The [other 49 entries](#orders-transport-buildings-and-teams)
add 6,119. Together with the nine leaves, they cover all 166,654
dispatches from the EMC instruction at `$0171CC`. Helpers and
nested calls have separate counts. For example, UNIT[17] calls UNIT[13]
four times, bringing the latter to 9,442 total entries.

| UNIT slot | Entry | Operation | EMC calls |
|---:|---|---|---:|
| 0 | `04500C` | Query one of 20 unit properties | 80,310 |
| 3 | `01110C` | Distance to a target centre | 2,639 |
| 7 | `044C44` | Request a body turn and return the current direction | 38 |
| 8 | `0447E2` | Check aim and range, fire and update reload delay | 14,127 |
| 12 | `0452C2` | Request, follow or recover a movement route | 4,051 |
| 13 | `0113AC` | Test whether the target belongs to another house | 9,438 |
| 17 | `011358` | Filter objects by flag bits 0 and 2, then check ownership | 20 |
| 23 | `0110D8` | Derive a value from two bounds and one random draw | 4 |
| 28 | `043D60` | Search for a unit or building to target | 2,283 |
| 37 | `045A16` | Find a building of the requested type with an empty link and two clear state words | 3,779 |
| 44 | `0112C4` | Type of a linked unit, or −1 | 23 |
| 45 | `011292` | Tag of a valid handle, or −1 | 8 |
| 56 | `0111E6` | Body direction of a referenced unit, default 128 | 3 |
| 58 | `044E04` | Set the attack target and request a turn | 2,325 |
| 59 | `01118A` | Test for a missing object, including the signed building comparison below | 8 |
| 60 | `0110A6` | Set a random delay, shared with TEAM[10] | 2,949 |
| 61 | `044C78` | Turn body or turret toward the attack target, reporting whether to wait | 10,776 |
| 62 | `011152` | Distance to a target, measuring to a facing tile for buildings | 12,205 |

[Unit queries](../src/unit.c) and [target inspection](../src/unit_targets.c)
read the stack argument using a signed byte index. The [record field
names](../src/unit_fields.h) are inferred from the REA export and their
accesses in the cartridge. The firing callback identifies type word
+52 as range and unit byte +56 as the delay until another shot. Unit
byte +71 stores the requested speed. Several flag bits still need confirmation.

- [Handles](../src/handles.c) encode units, buildings and tiles in a word.
  The high two bits choose the kind. Unit and building tables hold 102
  and 73 pointers. A lookup, an active-flag check and a position query
  have distinct semantics. UNIT[59] compares a zero-extended encoding
  with a sign-extended building handle at `$0111BA`. Bit 15 is set in a
  building handle, so a normal lookup cannot reach the equality arm.
  The test enters `$0111C8` directly for a single checked step.
- [Geometry](../src/unit_geometry.c) uses packed 8.8 coordinates, a
  distance of max + floor(min / 2), and 256 headings per turn. Building
  distances use a footprint and an octant. Bearing uses the native
  [signed division routine](../src/division.c) at `$049B42`. The two half-turn ties both
  select a positive rate. The direction difference in UNIT[0] is an
  absolute subtraction and can be as large as 255.
- [Origin selection](../src/unit_origin.c) normally stores a tile. Type
  16 searches the current house for a type 12 building, preferring
  candidates with word +5C equal to 1. It searches again without that
  filter if needed, and retains the prior origin when both searches fail.
  The iterator also serves UNIT[37] and other callers.

`make check-unit` runs 37,229,048 checked steps across all 12,325 gameplay
blocks plus 22,802 nested script steps. The historical name UNIT in test output
and the report includes TEAM, BUILD and the shared services in this registry.
The synthetic cases cover every selector, invalid indices, both search
passes, empty object pools, flag checks, wraparound and both turning
modes. The extended recording reaches 7,118 of these blocks and 13 of
the 20 selectors. Selectors 3, 8, 9, 12, 13, 16 and 17 and invalid inputs
have synthetic coverage. The six routes together reach 7,497 gameplay blocks.

`make check-script-routes` verifies the actual number of native steps at
each gameplay block against the original outgoing edge counts. The extended
route makes 504,180,409 gameplay steps. The VM adds 6,075,422 steps
and the leaves add 15,549, bringing the combined shadow check to
510,271,380 comparisons. This is a measurement against the in-tree
cartridge translation. Independent hardware timing remains open.

### Firing, turning and movement

UNIT[7], UNIT[8] and UNIT[12] add 18,216 callback dispatches in the
extended recording. They share the existing object and geometry code.
The 275 additional native blocks include the callbacks and the helpers
below. The counts distinguish reached entries from execution frequency.

| Routine | Entry or range | Native blocks | Reached in 95,000 frames | Steps |
|---|---|---:|---:|---:|
| Fire and turn body | `0447E2–044C66` | 104 | 64 | 258,437 |
| Route cost and movement | `04526C–0456B2` | 95 | 44 | 57,529 |
| Set attack target | `047BCC–047D10` | 30 | 21 | 976 |
| Resolve tile or raw index | `02E1F6`, `02E3B2` | 13 | 10 | 18,986 |
| Tile occupants | `01A8D8–01A9A4` | 19 | 19 | 4,548,585 |
| Integral tile distance | `0114EC–011526` | 8 | 8 | 2,034 |
| Scenario bounds | `005798–0057DE` | 6 | 6 | 102,754 |
| **Added** | | **275** | **172** | **4,989,301** |

[Target assignment](../src/unit_targets.c) resolves a tile to its
occupant. It converts a self reference to the unit's own tile. A unit
without a turret copies the new attack target to the move target and
invalidates its route. The [tile helpers](../src/unit_tiles.c) follow
the pointer at `$04AA1C`. Each four-byte cell stores unit and building
flags in byte 2 and a one-based object index in byte 3. Lookup at
`$01A8D8` prefers units when both bits are set. That entry alone ran
877,661 times across all callers.

[`UNIT[8]`](../src/unit_attack.c) checks the handle, heading, fire delay
and range. There were 623 successful shots in 14,127 attempts. The
REA export groups projectiles 19 through 24 together. The signed offsets
at `$044A22` resolve a further distinction. Projectile 22 enters
`$044ADE`, which subtracts an arithmetic right shift of damage by two
before joining the common launch code at `$044AE4`. The tests check
101 becoming 76, and 404 becoming 303 after a house modifier.
Projectile 25 follows a separate target removal and script delay path.
Neither special case ran on the six routes.

[`UNIT[12]`](../src/unit_move.c) requests a path at `$012AAE`, passing
`$04526C` as its cost callback. It requests up to 40 directions and
copies at most 16 bytes into the unit at +7C. A direction represents
one eighth of a turn. A successful step shifts the route left by one
byte. The extended recording made 221 path requests and 3,639 cost
calls. Of 794 attempts to advance, 709 consumed a direction and 85
cleared the route after a failed step. An empty search result at
`$045444` is a separate recovery path with synthetic coverage only.

[Action fixtures](../tests/test_unit_actions.c) check stack arguments and
inject specific search and creation results to force both failed-route
request sequences, truncated directions and allocation failures. They
also exercise the type 25 delay. [World tests](../tests/test_world.c)
run the search and its consumer together. [Control tests](../tests/test_control.c)
launch a projectile through actual unit creation. The replay runs without
injected outcomes. Rare branches still need live mission coverage.

### Random delays and target selection

This group adds 236 blocks across 24 REA entries. It accounts for 7,561
EMC dispatches in the extended recording. The table includes internal
calls and calls made by other cartridge code.

| Native group | Blocks | Reached in 95,000 frames | Steps |
|---|---:|---:|---:|
| [Random bytes, ranges, fixed-point multiply and delay](../src/unit_random.c) | 16 | 15 | 71,538 |
| [Choose and aim at a target](../src/unit_select.c) | 58 | 35 | 42,176 |
| [Unit and building scores](../src/unit_score.c) | 51 | 33 | 2,067 |
| [Unit and building scans](../src/unit_scan.c) | 78 | 66 | 295,001 |
| [List traversal, house and tile tests](../src/unit_candidates.c) | 27 | 27 | 297,289 |
| Rounded distance and score division | 6 | 3 | 3,739 |
| **Added** | **236** | **179** | **711,810** |

**Timing and random numbers.** The routine at `$000E42` updates the
three bytes at `$FFE017–$FFE019` and returns the XOR of the last two.
Of 14,605 draws, 12,716 came through `$004396`. The firing test now
seeds the same generator. UNIT[60] and TEAM[10] share `$0110A6`. It
multiplies the argument by a draw, adds 80, shifts right eight bits,
then divides by five and writes the delay at context −2. The TEAM slot
had no calls in this recording. UNIT[23] narrows a mask over one draw.
Its inclusive span is a byte, so the range 0 through 255 wraps to a
zero span and returns zero.

**Target selection.** UNIT[28] at `$043D60` delegates to `$048F00`.
The building and unit searches return pointers in A0. REA pseudocode
alone misses that return channel. The 68000 instructions and the two
callers identify the saved candidate and the comparison direction.

- The list heads at `$FFDBD8–$FFDBE8` are long pointers. Each following
  link is a sign-extended word. The house check picks a side. Mode 1
  uses distance from the attacker, mode 2 uses twice its range from
  the origin and mode 4 looks for a building first.
- On equal scores the unit scan keeps its first candidate, the building
  scan keeps its last, and the final comparison chooses the building.
  The extended route returned 48 unit handles, 40 building handles and
  2,195 zero results. All 40 calls with both candidates chose a building.
- At `$0474E8` the cartridge sends a boolean to the map-bounds routine
  as a tile number. Both 0 and 1 are outside the observed scenarios.
  All 277 visits continued to a score of one. The alternate scoring path
  at `$0474F8` has an isolated test with a positive bounds result.
- UNIT[58] installed a target 88 times and cleared it 2,237 times. It
  ignores requests for type 16. For type 25, a tile shared by the attack
  and move targets stays locked until the tile matches and the low seven
  bits of both position words are zero.

The [fixtures](../tests/test_unit_search.c) use linked guest records,
known random sequences, 256 delay inputs, both list orders and both
sides of range and visibility checks. They enter the score caps and
the unused ranking branch directly. Those tests establish block
equivalence only. A normal mission has yet to reach those branches.
See [shared services](#shared-services) for pathfinding and division.

### Orders, transport, buildings and teams

The next 49 callback entries and their helpers add 1,255 verified
blocks across 84 REA bodies. The extended recording visits 696 of those
blocks for 12,625,992 steps. The common unit iterator alone accounts for
9,711,984 of these steps, including callers outside the scripts.

| File | Resolved slots | Slots dispatched in the extended replay | Dispatches |
|---|---:|---:|---:|
| UNIT | 53 | 44 | 163,575 |
| BUILD | 14 | 10 | 2,567 |
| TEAM | 12 | 6 | 512 |
| **Total** | **79** | **60** | **166,654** |

The nine leaves and the first 18 multi-block callbacks are listed above.
The table below adds the remaining entries. A zero means the script
references the slot but the replay did not dispatch it. All 19 dormant
slots have targeted coverage, including the two leaves and TEAM[10]
which shares an implementation with UNIT[60]. PLAYER is excluded.

| Slot | Entry | Operation | EMC calls |
|---|---|---|---:|
| UNIT[1] | `044F2E` | Request an action | 7 |
| UNIT[4] | `045808` | Select an effect and sound | 26 |
| UNIT[5] | `044D7E` | Set a move target | 1,276 |
| UNIT[6] | `044D2E` | Bearing to a reference | 1 |
| UNIT[9] | `045E2C` | Deploy a type 8 building | 0 |
| UNIT[10] | `044F78` | Request the default action | 8 |
| UNIT[15] | `0445EE` | Score a loss and remove the unit | 28 |
| UNIT[18] | `0446C8` | Create a central effect and seven bursts | 0 |
| UNIT[19] | `0443F8` | Set the negated animation byte and refresh | 0 |
| UNIT[20] | `043D80` | Unload carried units | 3 |
| UNIT[22] | `04442A` | Approach the destination and retry if necessary | 57 |
| UNIT[25] | `044F92` | Steer toward a destination | 6 |
| UNIT[26] | `044358` | Stop and refresh | 28 |
| UNIT[27] | `044380` | Clamp the requested speed | 60 |
| UNIT[30] | `0456B8` | Reserve the origin or a free building | 0 |
| UNIT[32] | `0457C2` | Read signed cargo amount | 1,244 |
| UNIT[33] | `04587C` | Attempt a type 4 spawn | 0 |
| UNIT[34] | `043FE0` | Pick up a unit from a building or the map | 1 |
| UNIT[35] | `045912` | Reuse a link or request an idle carrier | 0 |
| UNIT[36] | `0459D8` | Cancel a type 0 transport | 37 |
| UNIT[40] | `045A8A` | Reveal cells around a unit | 221 |
| UNIT[41] | `0112F2` | Search for spice | 49 |
| UNIT[42] | `045A9C` | Harvest and deplete a tile | 1,125 |
| UNIT[47] | `045B6A` | Test a drop location | 1 |
| UNIT[48] | `045C48` | Choose a random tile | 0 |
| UNIT[49] | `045CD8` | Apply an idle turn or animation change | 1,072 |
| UNIT[50] | `011212` | Count matching units | 5 |
| UNIT[51] | `045D6E` | Find the nearest eligible building | 5 |
| UNIT[54] | `045EC6` | Return a candidate handle | 0 |
| UNIT[55] | `045EF2` | Validate the partner link | 32 |
| BUILD[2] | `00C65E` | Check for a reciprocal unit link | 385 |
| BUILD[3] | `00C6C0` | Request a carrier | 7 |
| BUILD[4] | `00C7CC` | Set or derive building state | 23 |
| BUILD[6] | `00CD6E` | Release a unit and clear its move target | 0 |
| BUILD[7] | `00C818` | Release the first occupant | 30 |
| BUILD[8] | `00CA0C` | Find a turret target | 0 |
| BUILD[9] | `00CB92` | Turn a turret one step | 0 |
| BUILD[11] | `00CDD0` | Fire and return the reload delay | 0 |
| BUILD[15] | `00D012` | Reveal the surrounding cells | 11 |
| BUILD[21] | `00D068` | Refine spice and credit the house | 163 |
| BUILD[22] | `00D1EA` | Schedule destruction effects | 2 |
| BUILD[23] | `00D4C8` | Remove the building and spawn survivors | 2 |
| TEAM[3] | `02E544` | Recruit one member | 100 |
| TEAM[4] | `02E67C` | Update the centre and mean distance | 100 |
| TEAM[5] | `02E7C0` | Regroup scattered members | 0 |
| TEAM[6] | `02E906` | Select a target using a private iterator | 0 |
| TEAM[7] | `02E9C4` | Send members toward the attack target | 0 |
| TEAM[8] | `02EB66` | Change the team order | 4 |
| TEAM[9] | `02EBB2` | Restore the default order | 0 |

#### Movement and cargo

- [UNIT[5]](../src/unit_destination.c) keeps a non-building handle
  unchanged for a harvester. The general setter at `$047D18` keeps
  an existing route on an unchanged request. For a new tile it prefers
  another unit, then a building. `$00556A` tests building acceptance.
  The 1,276 script entries result in far fewer setter calls. In total
  the setter ran 69 times across all callers.
- [UNIT[32], [42] and [49]](../src/unit_activity.c) share state with
  the existing random stream. Byte +5E is signed. A carrier reads it
  from its cargo. Harvesting checks terrain 8 and 9 and uses separate
  draws for loading and depletion. Idle behaviour consumes the initial
  0–10 draw even for a class that cannot turn.
- [Orders](../src/unit_orders.c) can be immediate or queued. Changing
  an action at `$0436A0` can reset and start an EMC context. The
  [approach code](../src/unit_approach.c) switches to bounded coordinate
  changes inside half a tile and snaps within a quarter tile. When it
  needs another step, the script rewinds. The [tests](../tests/test_unit_orders.c)
  verify the actual script pointer and queued action.

#### Shared objects and economy

- A [reciprocal handle](../src/unit_links.c) at +2A and the one-byte
  occupant chain at +03 have different lifetimes. [Pickup](../src/unit_pickup.c)
  from a map cell can succeed with a zero return value. It hides the
  unit and preserves its pool slot. A harvester takes the first available
  type 12 building. Other cargo searches for the nearest type 13.
- [Delivery](../src/unit_delivery.c) coordinates building requests,
  exits and unloading. [Placement](../src/unit_placement.c),
  [terrain checks](../src/unit_transport.c) and [support](../src/unit_support.c)
  handle free carriers, occupied tiles and reservations. The
  [effect](../src/unit_effects.c) and [deployment](../src/unit_deploy.c)
  paths include failed searches, spawn failure and random draws.
- [Building state](../src/building.c) includes footprint updates,
  house lookup and refining at most three units of spice per call.
  [Sight](../src/sight.c) clips the reveal area to the map. Building
  [destruction](../src/building_loss.c) schedules two waves of effects
  before the survivor tests. The [service fixtures](../tests/test_unit_services.c)
  check guest arguments and supply controlled outcomes for selected
  spawn, placement and effect calls.

#### Coverage beyond the recordings

[Team code](../src/team.c) stores a one-based membership byte at unit
offset +75. Recruitment prefers the nearest free candidate. A second
pass over the roster measures distance from the new centre. When
regrouping, a member closer to its destination than the centre gets two
extra tiles of leeway. The [team fixtures](../tests/test_team.c) and
[search fixtures](../tests/test_unit_search.c) exercise regrouping,
nested target scans, attack orders and the fallback for an occupied tile.

[Turret code](../src/building_combat.c) retains a class 4 target at
up to triple range. A fresh search also considers unseen type 1 units.
The map icon determines the initial facing. The turret advances by
at most one eighth-turn. Type 16 switches to projectile 20 at three
tiles. The [building fixtures](../tests/test_building.c) cover both turn
directions, wraparound, projectile parameters, origin and reload.

A checked block can have untested branches. Some rare continuations
are entered directly with prepared registers. The TEAM and BUILD cases
without replay hits still need mission coverage with live services.

### The second interpreter

The sixth replay presses Down at frames 2,400 and 2,460 and Start at
2,560, holding each for eight frames. Leave it idle for the remainder of
50,000 frames. This reaches D3=2 at `$009472` through the menu and D3=3
through the 900-tick timeout. Both call `$030674`. The route adds 213
observed block starts, bringing the six-route union to 7,585 of 12,442.

`commands.csv` lists every command boundary, handler, loop destination
and observed count. Stream IDs 0, 1, 3, 5, 6 and 7 have 15, 20, 132,
134, 205 and 6 commands. The replay verified all 512 positions and
1,004 returns, including the A2 changes on both kinds of loop and the
aligned, null-terminated strings. The branch table uses byte offsets.

Seven of the nine missing direct targets were observed. REA exported all
seven after adding [the menu seeds](../data/rea-menu.tsv) to the replay
profile. In particular, `$013144` was called through A0 at
`$00181A` during VBlank. No stream uses opcode `$24`, the handler at
`$041A50` that calls `$0131C0`. That routine and its callee `$013134`
remain unobserved in the replay. The [tutorial tests](../tests/test_tutorial.c)
call `$041A50` directly and reach both routines. They also check
interruption and the packet decoder. None of the 63 Ghidra-only entries ran on the new
route. Keep them out of the live map pending evidence.

### Reconcile the six routes with REA

After the tests above, generate a fresh export with the combined profile
and join it to the replay and callback checks. Use the [local REA
settings](decompilation.md#rea-setup-and-verification).

```sh
mkdir -p build/rea
out=$(mktemp -d "$PWD/build/rea/menu.XXXXXXXX")
rom="roms/Dune-The-Battle-for-Arrakis_Genesis_EN/Dune - The Battle for Arrakis (E).bin"
cat data/rea-replay.tsv data/rea-menu.tsv data/rea-static.tsv > "$out/seeds.tsv"
REA_GHIDRA_SEED_FILE="$out/seeds.tsv" rea decompile-all "$rom" \
  --provider ghidra --target-format raw-binary --architecture m68k \
  --entry-point 0x0 --output "$out/export"
python3 tools/decomp_report.py "$rom" "$out/export/decompile-index.json"
make check-retry
python3 tools/decomp_report.py "$rom" "$out/export/decompile-index.json" \
  --recordings build/recording-shadow --retry
```

The [report](../tools/decomp_report.py) checks the ROM and pseudocode
hashes and writes `build/script-routes/blocks.csv`. Each block has a
provider body, export status, possible paths when outside a body,
separate VM/leaf and UNIT test counts and hit counts for each route.
The adjacent `callback-status.csv` lists each slot, its current
implementation, REA status, EMC dispatches and total entry hits across
all callers during the extended route. PLAYER targets stay blank. The combined
export with the static seeds has 874 entries, 862 pseudocode files and 12 failures.
Its REA evidence ID is `ev_c9c01ea429383774b204283f22c6d2d1920f90c55973538e3a50831591d367ff`.

All 159 executed blocks outside provider bodies have a possible incoming
path. Of these, 59 belong to the EMC dispatches, 36 to the title
commands, 42 to the two dispatches at `$01F76C` and `$01FA70`, 12 to
`$009786`, seven to `$02E186` and three to division continuations via
A0 and the stack. Several paths can reach a shared tail. These labels
do not establish unique procedure ownership. Three executed blocks
also fall inside Ghidra's `$049C1C` body even though its entry never ran.

The second command adds the recorded inputs and writes a separate
`combined/` directory below the supplied recording directory. It checks
recording names, per-PC totals and slot counts against the stock audits.
The fixed routes and the shorter recordings overlap. Count unique PCs
across the union and keep step totals separate.

| Coverage | Six fixed routes | Fourteen recordings | Campaign retry | Union |
|---|---:|---:|---:|---:|
| Distinct blocks reached | 7,585 | 7,625 | 7,256 | 8,182 |
| With checked C implementations | 7,585 | 7,625 | 7,256 | 8,182 |
| Requiring generated code in native mode | 0 | 0 | 0 | 0 |
| Resolved callback slots reached | 60 | 53 | 60 | 63 |

The recordings span 118,745 frames. Shadow mode checked 624,612,340
steps. All 42 paired RAM and picture samples matched. In `slot-visits.csv`
the tour adds BUILD[8] (1,969 calls), UNIT[30] (2) and UNIT[54] (230).
The other 16 known slots still need live dispatches. The retry adds 26
blocks to the earlier union of 8,156. The combined runs leave 4,232
gameplay blocks and 28 script blocks with fixture coverage alone.
All 161 live blocks outside REA bodies have possible paths.
The tour reached `$017368` via EMC suboperation 12 twice. The wide1
recording reached `$01FB7E` once. The latter has two candidate paths
through `$01FA70` and now runs in [dialogue.c](../src/dialogue.c).

Use these gaps to choose future recordings. Require a CALL row for
the table and slot, because a shared routine may run for another reason.

| Script | Slots still missing live calls | Situations to exercise |
|---|---|---|
| BUILD | 6, 9, 11 | Release a unit, turn a turret and fire |
| TEAM | 5, 6, 7, 9, 10, 13 | Regroup, acquire a target, attack and restore orders |
| UNIT | 9, 11, 18, 19, 33, 35, 48 | Deploy a yard, trigger effects, spawn a unit and request a carrier |

### Shared services

The next 1,096 verified blocks bring the gameplay registry from 2,073
to 3,169. Of these additions, 887 ran in the extended recording for
6,472,447 steps. The other 209 have only synthetic coverage. The ROM,
branch destinations and call sites establish control
flow where the export lacks pseudocode. Of the new blocks, 200 fall in
five bodies that REA marked failed. These are 52 at `$012AAE`, 23 at
`$012D5A`, 35 at `$019B48`, 32 at `$019E0C` and 58 at `$0468B2`.
The export keeps its original status. The [world](../tests/test_world.c)
and [control](../tests/test_control.c) fixtures compare a single guest
block per step so an interrupt can still intervene at each boundary.

#### Arithmetic and movement

- [Division](../src/division.c) implements the signed quotient, unsigned
  quotient and unsigned remainder. The tests compare all three with
  independent arithmetic on 381 operand pairs. They cover the DIVU
  overflow paths at `$049B62` and `$049C4A` and the wrapped trial product
  for `$FFFFFFFF / $10002`. The zero-divisor cases stop at the HAL's
  logged trap. They establish only the behaviour of this reference.
- [Memory](../src/memory.c) implements fill at `$049CD4`, copy at
  `$049DB0` and overlapping move at `$049EE0`. The unrolled transfers
  keep alignment, partial groups, DBRA low-word wrap and the high
  counter in guest state. A move shifts each successfully consumed route.
- [Terrain](../src/terrain.c) prices all 15 terrain types for six
  movement classes. A blocked cell costs 256. Buildings can return
  −1 or −2, which callers must distinguish. The extended trace enters
  `$005624` 4,130 times, including 3,336 calls from the cost callback
  and 794 from [step execution](../src/unit_step.c). Below half health
  the speed drops by a quarter except for movement class 4.
- [Position](../src/position.c) uses all 256 headings. The packed
  displacement rounds in words, the component helpers in longs.
  SNE changes only the low byte of a distance over 255.
  [Team movement](../src/team.c) at `$01B03A` tries up to four offsets
  beyond ten tiles, caps distance at twenty and computes X and Y separately.
- [Pathfinding](../src/path.c) compares the cost of tracing both sides
  of a barrier, choosing the right route on a tie. Each side has space
  for 128 directions on the guest stack. Compaction marks removed turns
  with `$FE`. The caller's buffer gets a final `$FF` only if space remains.
  The 221 requests reached the obstacle tracer 208 times.

#### Map and objects

- [Map updates](../src/map_update.c) use the current position for
  visibility even when `$FFC610` overrides occupancy. Small footprints
  sample up to nine positions and skip consecutive duplicate tiles.
  The extended route made 153,686 callback visits at `$019FDA`, comprising
  53,205 removals, 59,810 reveal calls and 40,671 no-ops. Large footprints
  bypass this table, clear a clipped 5×5 square and restore its centre.
- [Visibility](../src/visibility.c) updates house counters, orders and
  alerts. House 1 shares sight with house 3 except for the worm.
  [Landscape updates](../src/landscape.c) use separate fog and spice
  tables, each tested across all 16 neighbour masks. After depletion a
  cached tile of 176 can display as 191. [Resource search](../src/spice_search.c)
  scans a clipped perimeter and checks 24 offsets for thick spice.
  [Building exits](../src/unit_delivery.c) prefer a route toward spice
  for harvesters that have a destination.
- [Control](../src/unit_control.c) scans teams, clears unit references
  and handles expiry of a temporary owner. All 16,918 recorded entries
  at `$047A5A` took the early exit. The tests force expiry. The separate
  [target lists](../src/unit_candidates.c) use 200 nodes linked by
  sign-extended words.
- [Projectile launch](../src/projectile.c) covers weapon types 18–24,
  including two displacements before spawning types 23 and 24.
  [Unit storage](../src/unit_pool.c) separates the fixed ID table, active
  list and house counts. Creation releases the slot on failed placement.
  Tests cover exhaustion, removal of the selected unit and the neighbour
  loop body skipped by the initial unsigned branch at `$047114`.
- [Sprite descriptors](../src/sprite.c) attach, detach and orient sprites.
  The 446,793 calls at `$009594` update attributes, preserving bit 15 and
  the low eleven bits. Kind 11 skips palette selection. At `$009678`,
  MOVEM.W preserves the caller's Z flag, which determines whether the
  descriptor changes.

### Sprites, effects and the hardware boundary

- [Unit frames](../src/unit_sprite.c) handle the six selector values at
  `$01220C`, both turret helpers and the special descriptors. The direct
  selector 5 path is covered synthetically. The frame at `$012494`
  is an absolute ID. [Sprite lists](../src/sprite_list.c) maintain
  the free and active links in short pointers. [Emission](../src/sprite_emit.c)
  handles clipping, signed band counters, flip flags and the 80-entry
  limit. The recording enters `$001088` 50,913 times.
- [Animation](../src/animation.c) uses a single pool of 163 nodes for
  both tile and sprite effects. The tests exhaust the pool, update and
  remove animations, and check first insertion and later insertions.
  The eight blocks starting at `$00AEDA` use instruction evidence
  because REA could not decompile that function.
- [Transfers](../src/transfer.c) reserve 10-byte records in a 640-byte
  ring. The tail is published after the record. Thirteen requests split
  on a 64 KiB boundary. Full queues wait on the frame word, whereas
  `$000FE4` waits until the head reaches a saved tail. The frame poll
  alone accounts for 343,204,430 steps. Report distinct coverage
  separately from dynamic counts.
- [Cell drawing](../src/map_draw.c) tests horizontal and vertical
  bounds and writes two or four rows per plane. In the extended
  recording 1,549 redraws reached the VDP and 1,165 were clipped.
  The fixture checks both sides of the VRAM wrap, overlay suppression,
  interrupt masks and actual tile data after a turret turns.
- [The 68000 bus routines](../src/sound_bus.c) upload 6,282 bytes
  and clear the rest of the 8 KiB Z80 RAM. REA shows an endless loop
  at `$0014B0`. The instruction stream and the live bus trace show
  the missing handshake. There are 153,563 entries and 3,407 busy
  retries, each executing 69 DBRA steps. [Requests](../src/sound.c)
  use signed ID maps, a one-entry deferred slot, and a 64-byte Z80
  ring that wraps between individual command bytes.
- [Blasts](../src/blast.c) use signed distance comparisons and halve
  damage every quarter tile. Kind 11 doubles the radius. Kind 6 can
  suppress damage while still using the input strength as a delay.
  [Alerts](../src/alerts.c) and [building damage](../src/building_damage.c)
  cover the warning cooldown, scoring, the death script, linked contents
  and house credits. At `$010D22` and `$010D70` one reference is extended
  as signed, the other as unsigned. In the tagged building fixture,
  movement and attack targets clear while the team target and unit
  link remain. Separate continuation tests exercise the skipped bodies.

### World updates and VBlank

The following counts are entries in the 95,000-frame replay. A pass
can visit many objects, skip a deadline or run several EMC instructions.
The per-block expectations in [native.sh](../tests/native.sh) include
all callers.

| Entry | Visits | Native behaviour and test evidence |
|---|---:|---|
| [Units](../src/unit_tick.c) `$043784` | 48,378 | Six deadlines, 877,209 object visits. [Tests](../tests/test_unit_tick.c) cover signed clock wrap, delay, budget and a real script callback. |
| [Buildings](../src/building_tick.c) `$00BCD8` | 24,364 | Status and animation at `$00D656` run 156,888 times. [Tests](../tests/test_building_tick.c) exercise production, decay, repairs, AI placement and up to three EMC steps. |
| [Teams](../src/team_tick.c) `$02E444` | 12,002 | One draw sets a delay of 5–12 ticks for the list. Each eligible team decrements its delay or runs at most one instruction. [Tests](../tests/test_team_tick.c) check early exits and iteration. |
| [Houses](../src/house_tick.c) `$02375C` | 12,002 | Seven clocks, 16 scheduled deliveries, storage, maintenance and starport arrivals. [Tests](../tests/test_house_tick.c) include retries, restocking, damage and repeated shipments. |
| [VBlank](../src/vblank.c) `$0017F4` | 94,778 | Save registers, drain transfers, call the screen handler, advance timers, submit queued sounds and restore the interrupt frame. [Tests](../tests/test_dma.c) check device state and return. |

- **Motion and hits.** Movement, turning and aim compare the clock
  unsigned at intervals of 3, 2 and 20 ticks. Script, animation and
  ownership timers use signed comparisons at 5, 5 and 60. The
  [unit tests](../tests/test_unit_tick.c) check the old budget value
  before decrement. A starting value of 16 or 48 permits 17 or 49
  instructions and can finish at −2. [Movement](../src/unit_advance.c)
  handles projectiles, aircraft, collision, the 17-point warhead and
  [building entry](../src/unit_entry.c). [Impact](../src/impact.c)
  restores ground under a bloom and disperses spice.
- **Construction.** The [site check](../src/building_site.c) returns
  zero, one or the negative number of missing foundation cells.
  [Placement](../src/building_place.c) turns walls and slabs into
  terrain and frees the temporary building. Other structures keep
  their record and attach a script. The production menu and
  [AI](../src/ai_orders.c) share [availability](../src/production_choices.c).
  [Dependency checks](../src/factory_check.c) can cancel and refund an
  order. Production advances in 8.8 fixed point every 30 ticks. The
  separate foundation, EMC and palace intervals are 10,800, 5 and 60.
- **Power and deliveries.** At `$010594` the power ratio limits building
  health to between half and full base HP. Above that ceiling a hit
  removes one plus the excess shifted right three bits. Tests cover
  [new and reused transports](../src/reinforcement.c), cargo links,
  [palace attacks](../src/palace.c) and a blocked saboteur exit.
  The schedule forces strategy 7 at `$023942`. The alternate ground
  delivery test enters `$023968` directly with prepared registers.
- **Video.** The [unpacker](../src/unpack.c) handles overlapping byte
  copies and little-endian lengths. [DMA](../src/dma.c) keeps the
  partially consumed head of the queue when the display budget of
  `$1188` bytes runs out. The test uses the existing VDP model, which
  doubles the programmed copy source to obtain a byte address. REA
  shows a loop at `$006712`. The live status poll exits and transfers
  the sprite table, scroll words and requested cursor tiles.
- **Input.** The VBlank call at `$00181A` reached eight handlers across
  the six routes. The extended run called [placement and play](../src/frame_input.c)
  504 and 49,534 times. The menu alone reached `$013144` through this
  call. [Direction tests](../tests/test_frame_input.c) exercise all 16
  pad combinations on both screens. [Scrolling](../src/map_scroll.c)
  handles the row wrap at 64 and the two-column draw when moving left.
  The faithful [cursor](../src/cursor_pan.c) yields after every block.

### Generated services and next work

`generated-callees.csv` lists the direct JSR and BSR instructions in
tested VM, callback and gameplay blocks whose destinations still run
generated code. Counts exclude indirect dispatch, returns and
generated callers. As more callers move into C, their outgoing
calls enter this report. It measures the current boundary of the port.

Use `extended_entry_hits` for the total per-PC count in `tests/native.sh`.
For example, before the sprite work, unit sprite selection at `$01220C`
had 652 direct calls from the verified sites and 447,109 total visits.

| Measurement | Before shared services | After shared services | After world updates |
|---|---:|---:|---:|
| Direct call sites | 83 | 44 | 0 |
| Generated targets | 38 | 21 | 0 |
| Targets reached in 95,000 frames | 24 | 11 | 0 |
| Calls to those targets from these sites | 26,417 | 6,173 | 0 |

`native-transfers.csv` adds the indirect calls, indexed jumps and any
observed non-return edges from tested code to generated code. It counts
the next PC before interrupt delivery. For tables it includes dormant
destinations and keeps distinct branch slots. A blank target means
there was no observed register destination. Of 30 register sites and
52 table sites, the six routes miss 27. The recordings exercise seven
more. All observed non-return destinations and all enumerated slots
are native. Returns and unobserved register values still need review.

The ten register instructions without replay targets are `$000612`, `$0006B4`,
`$00076C`, `$000F4C`, `$002728`, `$00275C`, `$00278E`, `$012C92`,
`$049B74` and `$049BB4`. Ten table
jumps never ran at `$009184`, `$00921E`, `$00E2F8`, `$010DD2`, `$0274B2`,
`$027640`, `$028AFC`, `$0293F0`, `$0489EE` and `$049C42`.

**Indirect destinations.** `make check-indirect` steps all 537 indexed
selectors at 52 sites, keeping duplicate choices. It also steps 138
register-based selectors, covering DMA, footprint, title and EMC tables.
The [test](../tests/check_indirect.py) stops at the destination and
checks the full outgoing block against stock. The separate
[source review](../tools/indirect.py) identifies writes, callback
arguments and continuation registers for the 30 register sites.
Four calls through RAM remain open. Three read `$FFE012` and one reads
`$FFE422`. No direct assignment to either word pair has been found.

`dispatch-evidence.csv` keeps per-destination counts for three kinds of
evidence. Of 507 candidate edges, 452 have selector checks, 486 occur
in the regular fixtures and 300 occur in gameplay. All have a fixture
or selector check. Counts overlap. Fixture-only hooks, a synthetic
return PC and the VM's invalid selector 31 are labeled separately.
New targets outside the reviewed candidates get a review row.
These tables never restrict dispatch in the game.

`emc-tables.csv` keeps the identity of every slot. The registration
operands and the next independent references bound 25 BUILD, 15 TEAM
and 64 UNIT entries. These 104 pointers name 88 distinct C entries.
The scripts request 79 slots at 76 distinct PCs. The other 25 slots
and PLAYER's three unregistered indices do not count towards gameplay.

**ROM evidence.** [The data audit](../tools/decomp_data.py) checks ROM
operands and layouts. Only speculative seeds are filtered. A direct
transfer or replay to an excluded PC triggers review. `excluded.csv`
lists the 57 labels and evidence separately. `untranslated.csv` and
`remaining.csv` now contain headers only.

| Proposed use | Labels | Evidence |
|---|---:|---|
| Text | 27 | PEA string arguments, building animation names and the campaign text around GROUP2 |
| Tiles | 13 | Boot font length, result sprite sources, map and radar transfers |
| Sprites | 6 | Catalog pointer array at `$007E52` and two radar descriptors |
| Records | 5 | Two HUD positions, two building records and the footprint offsets |
| Pointers | 3 | Icon, sprite and unit tables |
| Palettes | 2 | Boot colours and title palette loads |
| Instruction operand | 1 | `$005000` is the immediate word of BTST at `$004FFE` |

The two apparent MOVEP instructions at `$054510` and `$05451A` start
on CRLF. Three more at `$06B66C`, `$06B6D2` and `$06B6D8` start inside
building records addressed by `$06B94C`. The sixth at `$06BA1C` is in
a tile row referenced by the LEA at `$00D89E`. All six remain outside
the native test count.

**Implemented since the world updates.** The following 5,352 blocks
bring the gameplay registry to 12,325. The [journal](journal.md)
records the ROM call sites, tests and intermediate replay counts.

| New blocks | Scope | Checks |
|---:|---|---|
| 841 | [Frame and input](../src/mission_input.c), player orders, HUD, building menu and [command dispatch](../src/mission_command.c) | All 256 input bytes, staged movement, placement, targeting and panel refresh |
| 720 | [Main loop](../src/mission_loop.c), results, credits, formatting, resources, display setup | Four phases, a six-frame exit, condition masks, all 37 directory entries and transfer timing |
| 532 | Reset, screen assets, results, territory selection and briefing | Checksum, regional warning, zoom and VBlank retries |
| 414 | [Portraits](../src/portrait.c), dialogue, campaign text, house selection and mission exit | Selector tables, timers, acceptance and refusal, final object scans |
| 471 | [Scenario loading](../src/scenario.c), maps, rosters and ending | All 27 files loaded with briefing and advice, both outcomes per mission |
| 730 | Construction catalog, mission statistics and title | Navigation, score arithmetic, Start Game and idle path |
| 465 | Tutorial and Starport | Command streams, expiry, stock and purchase |
| 547 | [Options](../src/options.c), confirmation, [resume](../src/campaign_resume.c) and controller input | Menu layouts, toggles, 24 campaign entries, accept and cancel |
| 84 | [Script queries](../src/script_queries.c) and [video continuations](../src/video_fragments.c) | Direct tests with prepared registers and stack |
| 20 | Radar, sprite, paired redraw and row-fill prologues, sound and menu slots | Full calls, 4,096 cells and masked inputs |
| 132 | [Services](../src/static_services.c), signed remainder and sound commands | Arithmetic limits, 64 ring positions and 256 status bytes |
| 252 | Video transforms, legacy map, [choice panel](../src/choice_panel.c), diagnostics, fades and DMA | Map edges, 256 angles, six-frame input and guest transfers |
| 144 | [Action names](../src/action_names.c), exception monitor, alternate edge scroll, sprite and sound adapters | Both comparisons on 65,536 byte pairs, name table, clipped and wrapped scroll |

The combined replay, menu and [static seeds](../data/rea-static.tsv)
give 874 REA starts. `rea-entries.csv` separates 845 primary C entries
(including all 12 failures to export pseudocode), the initial vectors
and 28 starts inside duplicate bytes. `[$000200,$0041DC)` equals
`[$029CB0,$02DC8C)` byte for byte. There are no mapped references or
observed entries in the copy. It has no runtime redirection. The two
headers differ at 16 bytes. Keep the generated reference available.

The first unit artwork pass covers the harvester body and dust.
The [asset tests](../tests/check_assets.py) compare 512 sprite records,
2,304 harvester selections and all 360 terrain classes with guest results.
The optional [unit bars](../tests/check_unit_bars.py) use visible sprites
and the health and cargo fields shared with the original HUD.

**Next work**

1. Extend [whole-picture replacement](assets.md) beyond the house
   background and catalog cards. Prioritize shared terrain patterns,
   structures and the next unit poses, starting with tracked vehicles. Check sprite and palette aliases, then
   compare edited screens with guest loads. Keep unedited builds exact.
   The [clean-build test](../tests/check_asset_build.py) excludes code
   and runs the executable in isolation. Preserve the four RAM and
   picture pairs and six saves. Keep checking new routes for reads
   outside linked assets. The 105,000-frame retry exposed a 32-byte
   result-panel mirror in addition to the five filename scratch bytes.
   Trace the remaining 11,617 unclassified bytes and the eight driver
   ranges separately. Migrate individual consumers to named data
   structures while preserving pointer values in save files.
2. Extend live coverage past mission two. Target Starport input,
   later missions, save exchange and the 16 missing slot calls. Keep the indirect site list
   separate from the callback slot list. Resolve PLAYER registration
   before assigning its three callback indices.
3. Check timed I/O against an independent reference. Review indexed Z80
   instruction timing and repeated reads independently of stock parity.
   Keep the separate 68000 audit and `make check-port` for regression tests.

### Main loop evidence

REA and the ROM agree on the four phases at `$012642`. The
[schedule test](../tests/check_decomp_report.py) checks call sites
against the extended trace. Use the following counts to separate
the loop from scenario setup.

| Call site | Destination | Calls |
|---|---|---:|
| `$01255E`, `$012564` | Frame clock and input | 48,019 each |
| `$0125DE` | Scenario setup at `$0264F4` | 1 |
| `$026A38`, `$026A3E`, `$026A44` | Frame clock, units and buildings during setup | 360 each |
| `$012634` | Units | 48,018 |
| `$01265A`, `$012662`, `$01266A`, `$012672` | Team, building, house and second building phase | 12,002 each |
| `$01267C`, `$012682`, `$012692`, `$01269A` | Radar, credits and the two animation passes | 48,018 each |

The word at `$FFC02C` suppressed ten phase updates after the unit
pass. The branch at `$01263A` skips the D3 increment too. Phase 3
sets D3 to −1 and increments the low byte to zero. The loop checks
`$FFC19C` after drawing. None of the 21 runs reached the return at
`$0126BE`. The [loop fixture](../tests/test_mission_loop.c) exercises
that exit with controlled screen returns.

`make check-retry` runs 105,000 frames. It continues the extended input
with 34 short B presses starting at frame 95,040. The first win passes
through `$022B8C`, the loss through `$022C84`. Both set a new scenario
request at `$022C88`. The loop loads it via `$0125DE` while `$FFC19C`
stays set. At frame 95,000 there are no player buildings. At 96,700
the reload is pending and by 99,000 the player owns buildings again on
the same stage. These transitions occur within the loop.

The [retry test](../tests/check_retry.py) compares stock, shadow
checking on both processors and the standalone port. All 556,127,247
68000 steps, 757,805,577 driver steps, 675,058,780 timed driver accesses,
ten paired picture and RAM samples and the save at defeat matched.
The first 95,000 frames share the existing route's input. Do not add
those frames to the distinct gameplay total a second time.

At `$004664`, equal frame words cause the wait at `$000FD4` (35,066
times). The instruction sequence at `$004672` subtracts words, then
adds `$10000` to the long result on the negative path. That branch
ran once. The implementation preserves D0, the arithmetic flags and
the word stored at `$FFFFFE`. At `$004C96`, it masks interrupts while copying the
byte at `$FFBF2A` to `$FFBF2B` and clearing the source. REA's
pseudocode omits the two status-register writes.

### Evidence for the completed service calls

These eleven targets received calls from tested blocks at the end of
the shared services pass. All eleven now have checked implementations.

| Entry | Direct calls in 95,000 frames | Scope of the check |
|---|---:|---|
| `005EDE` | 1,920 | Trace clipped redraws, saved SR and interrupt delivery at `005EE2` and `006084` |
| `001000`, `001360` | 1,469, 1,429 | Compare sprite free and active links, empty lists, SR writes and ordering |
| `01220C` | 652 | Follow unit flags and sprite selection into the descriptor update |
| `00A7D8`, `00A8DE` | 651, 5 | Check signed lookup bytes, enabled flag and command calls to `02DD1E` and `02DDC4` |
| `00AEDA` | 26 | Implement the effect allocation cases below, including empty lists |
| `00A934` | 16 | Compare effect type, packed position, owner and target inputs |
| `00F71A`, `048802` | 2, 2 | Exercise footprint changes, selection clearing and building interactions |
| `00038E` | 1 | Trace the 64-entry transfer ring, wrap and full conditions before device integration |

**Sprite selection at `$01220C`.** The extended replay rejected 316
units at the active flag test in `$01221A`. The remaining 446,793
calls reached the jump table at `$0122F4` and then `$009594`. Decode
each signed word offset from the table base. Unit type data at +4C
selects one of the following six cases.

| Selector | First PC | Direct table visits | Test |
|---|---|---:|---|
| 0 | `01248A` | 2,763 | Default flags and the type 24 heading table |
| 1 | `012334` | 20,664 | Harvester secondary sprite on terrain 8 or 9, type 25 early return |
| 2 | `012300` | 169,278 | Round to one of 16 directions and index `06C680` |
| 3, 4 | `012436` | 254,088 combined | Eight directions, three frames per direction and phase table `06C6C0` |
| 5 | `0123BC` | 0 | Direct entry skips the type 25 test. Check the special type 1 and 26 callees |

The 20,664 visits to `$0123BC` came from `$0123B0`, so they give
no evidence for selector 5. The harvester paths called `$009678`
14,319 times and `$004362` 5,033 times. The fixtures include zero handles,
negative animation phases, invalid selectors, and types 9 and 10
which bypass the table and use `$02EBF4` and `$02EBFA`.

**Effect allocation at `$00AEDA`.** REA failed on this eight-block
routine. The extended trace has 686 calls. The return PCs are
`$00AD3C` (626), `$00AD10` (16), `$046DDC` (18) and `$045868` (26).
At the end of the shared services pass, only the last came from a verified caller. The other native call site
at `$045834` was dormant. Ignore the extra interrupt return from
`$001856` when counting calls.

The inputs at SP+4, +6 and +10 are a word index, packed position and
palette word. A free node comes from the signed pointer at `$FFD2F8`.
The table at `$0C80A2` supplies a sprite ID and a signed count.
All 686 attempts reached `$00950C` and linked the node into the list
at `$FFD2FC`. The 395 cases with a prior head executed `$00AF56` and
returned the node in A0. The 291 first insertions skipped that block,
leaving A0 zero despite successful insertion. The tests cover both outcomes,
an exhausted free list, nonpositive counts and failed sprite attachment.

**Division boundaries.** All 16,840 calls from `$019994` to `$049B42`
returned through A0 at `$049B5A` to `$01999A`. The shared block
`$049B4C` also ran 13,456 times from `$049B18`, which sets A0 to
`$049B1E`. Testing the bearing caller alone would miss that exit.

The extended replay enters `$049C2C` 13,456 times from `$049BFC`.
That entry saves A2, stacks `$049C14` and sets A0 to `$049B1E`.
The ROM bytes at REA's unobserved `$049C1C` describe another entry
into the same calculation. It saves A2, normalises D0 and selects an
A0 continuation by the sign of D1. For negative D1, `$049C60` negates
it and selects `$049C68`. Otherwise the continuation is `$049C14`.
These exits restore A2 and return D2 or its negation in D1 respectively.

The static review added `$049C1C` to the map. The [remainder paths](../src/division.c)
at `$049BFC` and `$049C1C` share the tail at `$049C2C`. The signed
entry has [targeted tests](../tests/test_world.c) only.

Find a PLAYER registration path, record the unobserved script slots
and compare timed bus events and IRQ boundaries against an independent
reference before combining blocks.

## Where smaller models fit

The ROM is 1 MiB. The amount of context needed depends on what crosses a
routine boundary. The job at `$00433C` has two instructions. The interpreter
has an indirect call with 58 observed destinations.

I joined the five-route JSR/BSR targets to REA's inclusive body ranges and
the generated blocks. Of 586 observed targets, 575 exported pseudocode.
**59** had one contiguous range matching one complete block ending in RTS.
Nine were bare returns, 14 mentioned a hardware address in the Axxxxx or
Cxxxxx ranges, and four touched the status register. The **32 remaining
candidates contain 163 instructions**. This is a first screening rule.
Pointers may still reach devices. Check actual address ranges before
trying a replacement. The screen says little about the cost of larger
routines.

| Assign to | Suitable work | Escalate when |
|---|---|---|
| Deterministic tools | Extraction, table parsing, edge counts, test vectors, builds, byte comparisons | A range overlaps or sources disagree |
| Smaller model | One reviewed leaf, one known field layout, test cases for a specified opcode, a documented decoder or encoder | Missing inputs, uncertain calling convention, indirect control flow, hardware accesses or a failed repair |
| Stronger model or experienced reviewer | Code/data decisions, shared tails, calling conventions, interpreter semantics, Z80 timing, cross-routine design and final review | Require new traces or a reference comparison if evidence is missing |

No model is needed to mechanically translate the instructions again.
The existing generator already does that. Each accepted replacement should
explain the operation and preserve its externally visible effects.

## D1 · Paired trial

The **partial trial is inconclusive**. The only shared case was `$00433C`.
Both first attempts failed review. No model output was compiled, installed
or retried. The local service is off. The following record is for audit.

| Model | PC | Input / output tokens | Local request seconds | Review decision |
|---|---|---:|---:|---|
| Qwen3 14B | `00433C` | 613 / 239 | 129.9 | Incorrect short addressing, stack, register and flag effects |
| Qwen3 14B | `00C652` | 632 / 324 | 119.8 | Used USP for RTS and omitted A0, D0 and flags |
| Qwen3 4B | `00433C` | 607 / 680 | 76.5 | Reached the output limit without a C implementation |

The completed responses used the same task text and a compact extract of
the CPU declarations, seed 42, temperature 0 and a 680-token output cap.
A prior full-header run timed out. Interrupted requests produced no answer
and are excluded from these timings. Local CPU inference incurred no API
charges. Review time and electricity were not metered. Neither model had
a successful yield, so cost per acceptance is undefined. These results
give no basis to expand the trial or forecast savings. The hand-written
callback is a separate control.

### Trial protocol

Run each case independently with a cheaper model and a stronger baseline.
Use the same task file and the same [CPU interface](../include/m68k.h),
with no prior solution, cost figures or other model's output in context.
The six generated task files are 546–752 bytes each before the header.
The previously tested `$01108A` is a control and is excluded from the score.

| PC | Instructions | Calls in 19,000 frames | What the reviewer should check |
|---|---:|---:|---|
| `00433C` | 2 | 70,845 | Absolute short addressing and MOVE flags |
| `00C652` | 3 | 140 | BUILD[13], pointer read, preservation of the high D0 word |
| `004DA8` | 6 | 13,540 | Two stack arguments, two RAM writes, final address register |
| `0049D0` | 8 | 41 | Indexed byte read and clear, including a nonzero initial value |
| `01179A` | 7 | 1,002 | Independent 16-bit sums, carry, masking and X |
| `0076FC` | 10 | 9,556 | Word shifts and the final long addition with D2 |

From the repository root, for example, generate the first task.

```sh
make decomp-packet PC=00433C
```

The task is in `build/decomp/00433C.txt`. Put the reviewed C answer in
`build/decomp/00433C.c`. It must define `uint32_t candidate(void)`.
Inspect code **before running it**. This test executes native C. Reject
external I/O, calls into generated code, test-specific shortcuts and
edits outside the candidate. Save each attempt separately before replacing
the working file.

```sh
make check-decomp-pilot PC=00433C
```

The [runner](../tests/decomp_pilot.py) links a temporary dispatcher with
only the selected candidate. It checks the stacked return, CPU control
fields, expected call count and zero mismatches for registers, flags,
cycles and all work RAM. Then it runs the candidate directly and compares
RAM and framebuffers against the stock binary at frames 6,000, 9,000,
12,000, 15,000 and 18,000. No trial is automatically registered in the
game. Generated tasks and answers under `build/` disappear on `make clean`.

### Scoring and expansion

- Allow one initial attempt and at most one repair using the same failure
  diagnostics. Keep test inputs fixed. Record model/version, PC, attempt,
  usage, actual inference cost, review minutes, calls, first mismatch,
  direct comparison and readability decision. Include failed attempts.
- Require every automated check and independent review for a pass.
  Compute **total spend divided by accepted routines** for each model.
  Also compare review minutes per acceptance and cost including fallback
  for rejected jobs. With zero acceptances report no successful yield.
- I propose expanding to the next ten reviewed leaves if the cheaper
  model passes at least five of six within the retry budget and lowers cost
  per acceptance without increasing review time per acceptance. Otherwise
  narrow its role to the classes it handled reliably. Six trials are a
  feasibility test, with no project-wide savings estimate implied.
- Before merging, add boundary cases for sign, overflow, partial register
  writes and aliasing, then test a held-out route. A repeated input may
  cause thousands of identical calls. A passing trial alone cannot establish
  equivalence on unseen inputs. Benchmark short multi-block routines
  separately after D4. Escalate any unexplained mismatch.
