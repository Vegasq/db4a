# Replacing cartridge code with C

The recompiler turns 68000 basic blocks into C that operates on a CPU
state struct. These functions provide the reference for the handwritten
implementations. The default executables contain both.

A **native override** handles one block entry against the same RAM and
returns the next PC. The first override handled the cursor. All 8,182
distinct blocks in the fixed routes, recordings and campaign retry have
checked implementations. The [M9 plan](decompilation-plan.md) separates
that replay evidence from targeted tests and suspected data.

```
include/native.h    the interface
src/cursor.c        optional mouse and placement behaviour, native lookup
src/cursor_pan.c    faithful cursor motion for play and placement
src/frame_input.c   in-mission VBlank input, cadence and movement
src/cursor_sprite.c main and secondary cursor descriptors
src/boot.c          reset, checksum, region screen and logo
src/mission_input.c frame elapsed time and protected pad transfer
src/player_orders.c placement, commands and special actions
src/mission_command.c  object selection, deployment and panel updates
src/hud_sprite.c    portraits, icons and segmented bars
src/hud_status.c    selected object, timer, credits and power
src/order_feedback.c markers and placement feedback
src/building_menu.c production, repair, upgrades and cancellation
src/credits.c       credit animation, digits and transfers
src/format_text.c   numeric and string conversion
src/format_io.c     stream buffers, diagnostics and console output
src/action_names.c  action name search, byte comparisons and uppercase conversion
src/static_services.c helpers recovered from gaps in the code map
src/video_fragments.c edge scroll, redraw, radar and transfer callers
src/video_transform.c tile transforms, uploads and arithmetic
src/choice_panel.c   two-choice panel and selection motion
src/map_legacy.c     alternate map operations
src/resource.c      directory lookup, chunk search and script descriptors
src/video_setup.c   screen setup and switching VBlank handlers
src/palette.c       palette loading and fades
src/mission_start.c campaign and EMC setup
src/mission_loop.c  mission phases and return
src/mission_result.c win and loss conditions
src/mission_exit.c  clean up the world after the mission
src/mission_stats.c score, scaling, time and chart drawing
src/screen_assets.c plane loading, window and result sprites
src/result_screen.c result display and dismissal
src/territory_draw.c territory display and zoom
src/territory_motion.c piece movement and destination selection
src/territory_enter.c transfer queues and mission entry
src/briefing.c      briefing screens and choices
src/portrait.c      expression changes and timing
src/dialogue.c      wrapping, text speed and interaction
src/campaign_text.c messages for the active house
src/house_picker.c  house selection and confirmation
src/scenario.c      binary SCEN fields, records and arrivals
src/scenario_map.c  terrain decoding, centering and camera limits
src/scenario_roster.c teams and initial objects
src/scenario_enter.c load sequence and transition into play
src/campaign_end.c  end credits and reset
src/catalog.c       construction and purchase panel
src/catalog_sprites.c previews, sprite positioning and animation
src/catalog_detail.c prices and descriptions
src/catalog_input.c navigation and button handling
src/starport.c      order panel, availability and prices
src/starport_order.c purchase, cancellation and delivery
src/title.c         startup sequences and title menu dispatch
src/title_video.c   title display and transfers
src/title_menu.c    menu sprite layout and selection
src/tutorial.c      command interpreter and six streams
src/tutorial_sprite.c tutorial overlays and packet decoder
src/options.c       title and mission options
src/options_cursor.c menu and keyboard navigation
src/options_dialog.c choice, confirmation and palette animation
src/campaign_resume.c campaign selection and text entry
src/script_queries.c extra script routines and object queries
src/video_fragments.c mapped video continuations with partial entries
src/map_scroll.c    camera clamps and drawing newly exposed rows and columns
src/radar.c         power transitions, radar sprites and scan lines
src/selection.c     interaction modes and placement preview
src/script.c        script callback registry and nine native leaves
src/script_vm.c     EMC context, decoding and execution
src/native_step.h   common guest register, stack and return operations
src/native_bus.c    ordered device accesses for the differential checker
src/unit.c          unit query selectors, fixed-point ratio and turning
src/unit_targets.c  target inspection, assignment, body turns and ownership
src/unit_random.c   shared random stream, ranges and script delays
src/unit_select.c   choosing a target and requesting a turn
src/unit_candidates.c  list traversal, house checks and score arithmetic
src/unit_scan.c     range filters and candidate ranking
src/unit_score.c    target scores for buildings and units
src/unit_attack.c   firing, projectile selection and reload
src/unit_move.c     route cost, requests, recovery and direction consumption
src/unit_step.c     starting a tile step, speed and destination
src/division.c      signed and unsigned division and unsigned remainder
src/memory.c        fill, copy and overlapping moves on the guest bus
src/position.c      fixed-point displacement by heading
src/terrain.c       cell costs by movement class and occupant
src/path.c          tile bearing, obstacle tracing and direction compaction
src/map_update.c    occupancy, footprints and redraw requests
src/visibility.c    per-house sight, alerts and counters
src/landscape.c     fog overlays, spice growth and depletion
src/spice_search.c  perimeter scans and thick spice candidates
src/projectile.c    projectile launch, timing and targets
src/unit_pool.c     slot allocation, creation, removal and release
src/unit_control.c  owner changes, team iteration and reference cleanup
src/sprite.c        attaching, updating, facing and detaching sprites
src/unit_sprite.c   frame selection, turrets and special unit types
src/sprite_list.c   free lists and ordering by layer and Y
src/sprite_emit.c   clipping, band limits and sprite attributes
src/animation.c     shared map and sprite effect pool
src/map_draw.c      redraw one cell on both video planes
src/transfer.c      queue transfers and wait for VBlank
src/dma.c           consume queued transfers, publish scroll and sprites
src/vblank.c        level 6 handler, controller reads and screen callbacks
src/screen_effects.c  animated screen objects, palettes and sprite tables
src/unpack.c        literal runs, fills and overlapping stream copies
src/sound_bus.c     68000 driver upload, bus handshake and command ring
src/sound.c         requests, ID tables, playback and stop commands
src/alerts.c        team lookup, house alerts and wall removal
src/blast.c         area damage, reactions and animation selection
src/building_damage.c  building hits, destruction and reference cleanup
src/unit_damage.c   signed damage, unit loss and impact effects
src/impact.c        spice blooms and ground changes
src/unit_entry.c    occupants, repairs and capture
src/unit_motion.c   turns and fractional travel
src/unit_advance.c  movement, collision and projectile impact
src/unit_tick.c     active units, six deadlines and EMC budgets
src/building_economy.c power demand, generation and storage
src/building_remove.c  footprint, active array and target cleanup
src/building_site.c    site validity, adjacency and foundation checks
src/building_pool.c    allocate and release building records
src/building_create.c  initialise records and request placement
src/building_place.c   attach scripts, update terrain and occupy cells
src/wall.c             wall connections
src/upgrade.c          initial levels, upgrade availability and unlocks
src/production_choices.c  product lists and selection masks
src/production.c       production orders, cancellation and refunds
src/factory_check.c    dependencies of active orders
src/building_sprite.c  status icons and flags
src/building_update.c  per-building animation and status
src/building_tick.c    progress, repairs, AI and script scheduling
src/ai_orders.c     factory priorities and unit orders
src/map_point.c     random map positions and edge selection
src/palace.c        missiles, reinforcements and saboteurs
src/team_tick.c     group delays and script execution
src/reinforcement.c harvesters, delivery aircraft and linked cargo
src/house_tick.c    power penalties, maintenance and shipment clocks
src/unit_tiles.c    tile indices, occupants, distance and map bounds
src/handles.c       reference tags, validation and object pools
src/unit_geometry.c distance, bearing and heading updates
src/unit_origin.c   building search and origin selection
src/unit_activity.c cargo, harvesting and idle turns
src/unit_destination.c  movement targets and building acceptance
src/unit_links.c    reciprocal unit and building references
src/unit_orders.c   immediate and queued actions
src/unit_approach.c speed, steering and final approach
src/unit_effects.c  effects, score and resource search
src/unit_delivery.c building requests, exits and unloading
src/unit_pickup.c   picking up a unit from a building or the map
src/unit_placement.c carrier allocation and map placement
src/unit_transport.c drop tests and terrain occupancy
src/unit_support.c  reservations and transport requests
src/unit_deploy.c   deployment, spawning and random effects
src/building.c      building state, footprint, house records and refining
src/building_combat.c  turret targeting, turning and firing
src/building_loss.c destruction effects and survivors
src/sight.c         reveal cells within sight radius
src/team.c          membership, recruitment, group movement and orders
tests/test_unit.c   synthetic world states for the gameplay callbacks and helpers
tests/test_unit_actions.c  attack, turn and route scenarios and service arguments
tests/test_unit_search.c  random sequences, list scans, scoring and aim
tests/test_unit_activity.c  destinations, links, harvesting and iterators
tests/test_unit_orders.c    script restarts, steering and speed
tests/test_unit_services.c  transport, placement and service arguments
tests/test_building.c  turret, refinery, footprint and sight tests
tests/test_team.c      membership, regrouping and attack orders
tests/test_world.c     arithmetic, memory, map, terrain, paths and movement
tests/test_control.c   target lists, control, allocation, removal and sprites
tests/test_animation.c     pool exhaustion, frame changes and transfers
tests/test_sprite_list.c   list links, clipped sprites and crowded bands
tests/test_video.c         VDP planes, Z80 RAM, bus retries and commands
tests/test_blast.c         damage, retaliation, scoring and building loss
tests/test_motion.c        fractional travel, collision and missile impacts
tests/test_entry.c         friendly and hostile building entry
tests/test_unit_tick.c     unit deadlines, object traversal and scripts
tests/test_site.c          selection, walls and construction sites
tests/test_production.c    available products and orders
tests/test_construction.c  deployment, failed placement and slot recovery
tests/test_building_sprite.c   icon ownership and allocation
tests/test_building_update.c   animations and order dependencies
tests/test_building_tick.c     factory clocks, repairs and production
tests/test_special.c       AI choices, map positions and palace powers
tests/test_team_tick.c     scheduling, delay and early exits
tests/test_reinforcement.c carrier allocation and deliveries
tests/test_house_tick.c    shipments, storage and power ceilings
tests/test_radar.c         both zoom levels and power transitions
tests/test_unpack.c        stream formats and overlapping copies
tests/test_dma.c           transfers, interrupts and screen handlers
tests/test_scroll.c        plane wrap, drawing and camera motion
tests/test_frame_input.c   both input handlers and direction tables
tests/test_mission_command.c  staged input through the panel refresh
tests/test_mission_loop.c  schedule, mission results and rare continuations
tests/test_scenario.c      all 27 files, briefings, outcomes and reloads
tests/test_boot.c          reset through mission entry
tests/test_tutorial.c      streams, handlers and interrupts
tests/test_options.c       menu states and keyboard interaction
tests/decomp_routes.py     fixed routes and transition counts
tests/replay_corpus.py     compare every recorded input with stock
tests/check_decomp_report.py  schedule, migration reports and residual labels
tests/test_script_vm.c  per-block tests and ROM callback dispatch vectors
tests/test_native.c signed division, deadline, interrupt and fault tests
src/dispatch.c      the hook, and the differential checker
tests/native.sh     make check-native
```

## Picking a routine

`src/cursor.c` was chosen because it scored well on every axis that matters,
and those are the axes to score the next candidate on:

- **One entry, one exit.** Enter at `$706C`, leave at `$71E0`. No subroutine
  calls to reproduce, no second entry point sharing the tail.
- **Every boundary is already a block entry.** The dispatcher looks up whole
  blocks, so an override on a PC in the middle of one would silently never run.
- **State lives in named RAM**, not in registers threaded through from far away.
- **It runs every frame of every mission**, so the existing recorded-mission
  replay exercises it thousands of times without writing a new test.
- **There was a concrete reason to own it.** Both changes wanted from it — a
  cursor that can keep up with a mouse, and scrolling that starts at the screen
  edge — are governed by two thresholds per axis, a shift and two speed caps,
  all baked in as instruction immediates.

## Finding out what it does

The RAM watchpoint is the tool that made this tractable:

```bash
DB4A_WATCH=FFBF12 ./build/db4a "$ROM" 40      # who writes the cursor?
```

It prints every write to that address with the block that made it, which feeds
straight back into the disassembler. Two minutes of that beat an afternoon of
reading static analysis: the cursor turned out to be written from two places,
and the one that mattered was not the one recursive descent made obvious.

## The three rules

**1. Override only at a real block entry.** Enforced by looking the override up
*after* `find_block` succeeds, so registering a bad address fails loudly.

**2. Account for cycles.** The 68000 cycle count drives frame pacing and the
Z80 interleave. An override that does the same work in zero cycles changes the
game's timing. Each one adds the same counts the blocks it replaced would have,
taken from the `CPU.cycles +=` line at the top of each generated block.

**3. Be exactly equivalent by default.** New behaviour goes behind a flag.

## The checker

```bash
DB4A_NATIVE=check ./build/db4a "$ROM" 12000
make check-native
```

At every call it runs both implementations from the same CPU and RAM
state. Only the cartridge result survives. For ordinary blocks the C
implementation runs first. Work RAM has 64 pages of 1,024 bytes.
The checker saves each page on its first write. It saves the first
result and rewinds the changed pages before running the second pass.
A page first written in the second pass still holds the first result.
Compare the union of pages written in either pass. A mutable view
marks all pages. Use the memory API and never cache writable RAM
pointers across blocks.

`DB4A_NATIVE=check-full` copies RAM unconditionally. The two modes
must report the same differences for byte writes, words wrapping at
`$FFFFFF`, mutable views, resets and a missing store. The distinction
matters most at `$000FDA`, which polls the frame word 343,204,430
times during the extended replay. Both modes execute every poll.

**Compare everything, not just what you think the routine touches.** The first
version of this checker compared RAM, the cycle count and the exit PC. It
passed on all 9319 calls of a mission while the run visibly diverged, because
the override left `d0`-`d2` and the X flag holding the caller's values and the
code after the exit reads them. A whole-RAM diff plus every register plus the
flags is the minimum; anything less finds nothing and reads like success.

Getting the flags right is not a matter of re-reading the 68000 manual. Route
the arithmetic through the same `add16`/`sub16`/`cmp16` helpers the generated
code uses and they are correct by construction.

## Scheduling and hardware access

The [EMC interpreter](decompilation-plan.md#the-native-emc-interpreter)
returns to the dispatcher between blocks, even during an expression.
`make check-script-routes` compares its direct execution to the original
edge counts. `make check-script-vm` also covers unobserved handlers.

The [gameplay callbacks](decompilation-plan.md#orders-transport-buildings-and-teams)
use the same continuation mechanism. `unit_lookup` includes UNIT, TEAM,
BUILD, the world updates, screen handlers and their helpers.
`make check-unit` walks all 12,325 registered
gameplay blocks, including paths that a mission misses. Changing
orders exercises the VM reset and select helpers on the guest stack.
The report assigns those helpers to the VM once, even when a gameplay
fixture calls them. `make check-script-vm` checks that each of the
76 addresses referenced through known callback tables has one native
implementation and a matching cartridge block.

The reference build can still fall back to a generated block. Return addresses and arguments
live on the guest stack, and each block preserves the original flag
effects. For example, restoring D3 at `$011186` uses MOVE.L and sets
flags, while MOVEM at `$011438` leaves the flags intact.

For [firing and movement](decompilation-plan.md#firing-turning-and-movement),
some caller tests set `scripted_route` or `scripted_spawn` to exercise
particular results, including empty paths and failed allocations. Other
fixtures enter the real pathfinder and unit allocator. Blast tests
can capture damage requests before allowing a hit to change the unit.
Unexpected service calls fail the test. Each native step
compares the CPU, stack writes, RAM, cycles and next PC with its reference.
The route tests and `make check-native` run without those doubles.

For [random delays and target selection](decompilation-plan.md#random-delays-and-target-selection),
the tests seed the guest state and build real candidate lists. The two
pool scans and the final comparison have separate tie rules. Each list
is tested in both orders. Score caps and the alternate branch after
`$0474F0` are checked separately at their cartridge boundaries.

The checker runs one generated block for every faithful entry,
including the cursor. It compares the return PC against
that independent result and checks the entire CPU, including saved stack
pointers, control flags and interrupt mask. Speculative device accesses
fail unless the entry is explicitly listed in `src/native_bus.c`.

For a listed entry, run the cartridge block first. Capture each device
read or write with its bus width, 24-bit address, data, cycle and upper
status byte. Include RAM writes and status register updates in order,
so moving a store across a DMA command or interrupt mask change fails
even when final RAM agrees. Long accesses use two ordered words. Internal
device activity such as DMA is a consequence of a single CPU command.
The C pass consumes the recorded reads and suppresses device writes.
The checker compares the entire CPU, RAM and exit PC. The same page
tracking works with either execution order. At `$02474E` it matters
that both phase writes occur, even when the final value matches.
An overflowing trace fails.

Ten deliberate faults in `tests/native.sh` check time, interrupt mask,
address, width, value, missing and extra accesses, spurious RAM and SR
writes, and a wrong read port. Direct calls to device implementations
bypass the bus recorder. Keep those routines out of the table. The
cycle is the generated block's cycle, with instruction order within
the block. The diagnostic at `$004804` records an ILLEGAL event. The
reference emits the host diagnostic once. Skipping it or reporting the
wrong PC fails the check. Independent hardware timing remains open.

The old cursor routine crossed an internal scheduling boundary on
47,775 of 49,212 calls in the extended test. The faithful path now
returns to the scheduler at every original boundary. The compatibility
field `internal_deadlines=0` is fixed by that one-block contract.
The independent checks are the next PC, cycle count, control state
and replay observations. Direct and stock runs matched at five RAM
and framebuffer checkpoints in 95,000 frames.

Measured 2026-08-23 across the whole recorded
mission, `DB4A_NATIVE=0` against `=1`, at frames 2000/6000/10000/14000/18000:
**zero differing pixels and zero differing RAM bytes at every one**, with the
equivalence checker confirming the override really did execute (9093 calls, 0
mismatched). So they are on by default.

**This corrects an earlier claim in this file**, which said an override costs
0.62% of pixels because `m68k_run_until` checks the slice deadline BETWEEN
blocks, so collapsing an eight-block, ~1000-cycle routine into one indivisible
step moves where the 68000 yields to the Z80. Task #23 was raised to fix that
before migrating more routines, and the cursor override was gated behind mouse
control because of it.

The reasoning was plausible and the number was wrong. It was almost certainly
taken before the override's register and flag fixes landed, and then read as
still-diverging from stale output -- the same mistake as measuring a counter
that was never compiled in, which happened twice more in that session. Two
candidate explanations for why it "went away" were tested and both refuted
(the Z80 interrupt fix, and the removal of the eager `ym_run`), which is what
pointed at the measurement itself rather than at any change since.

The lesson is narrow and worth keeping: **re-measure a number before building
on it, not after.** A blocking task sat in the backlog for a day because of it.

## Where this lives

This used to be split across two branches -- the mechanism and the faithful
overrides on `master`, the deliberate departures on `remaster`. Since the two
merged on 2026-08-30 they live side by side in one tree, and the line between
them is drawn at run time instead.

The faithful cursor lives in [cursor_pan.c](../src/cursor_pan.c).
Ordinary play enters at `$706C` and placement at `$64D2`. The dispatcher
checks the script registry first, then the requested modern cursor
mode, then the gameplay registry. The gameplay registry includes the
faithful implementations of both entries.

## Overrides that deliberately differ

[Modern scrolling](../src/cursor.c) at `$706C` follows mouse mode.
The placement override at `$64D2` follows mouse mode by default.
`DB4A_PLACE_SCROLL=0` requests modern placement scrolling and
`DB4A_PLACE_SCROLL=1` restores the cartridge behaviour. The modern
path removes automatic recentring and uses the same edge scrolling
as ordinary mouse play. Its tail at `$66F4` applies the computed
delta. The twelve callers enter by branch or jump and supply no
separate subroutine return address.

`native_faithful_only` excludes the active modern overrides from
differential checking. A recorded mouse event can enable modern
scrolling after startup. The audit build therefore keeps the input
and selects the faithful implementation directly, so each visit to
a native PC can be compared with the corresponding stock block.
The regular build keeps the requested modern behaviour.

## Separate 68000 audit

Run `make check-native-only` in a clean tree with the original ROM.
`tools/recomp.py --index-only` writes sorted PC addresses and the count
to `build/native_index.c`. The [dispatcher](../src/dispatch.c) still
checks instruction boundaries and accounts for interrupts, but the
`DB4A_NATIVE_ONLY` build omits the checker and fallback calls. It fails
on a missing implementation or a request for reference execution.

This test needs no generated functions, prior fixture logs or REA
installation. It verifies all six fixed route hashes and the actual
native counts at each gameplay PC. `make check-native-recordings`
adds a normal reference build for the stock side of the RAM, picture,
edge, slot and Z80 comparisons. Both modes still use the original
sound program on the Z80. The regular SDL and headless builds keep
their existing reference and shadow modes.

For the [separate sound driver](sound-driver.md), `make port` builds
both frontends with the generated 68000 bodies and Z80 interpreter
omitted. `make check-port` also compares timed bus accesses, checksums
for both chips, recorded inputs and save compatibility against stock.

Use `make check-campaign` to test retries, advances and final victories.
The test loads a real scenario and then sets its outcome counters.
Its results stay in `build/test_campaign.log` so they cannot inflate
recorded coverage.

The [M9 work queue](decompilation-plan.md#generated-services-and-next-work)
lists the remaining map questions, unobserved indirect calls, scenario
coverage and independent timing checks.
