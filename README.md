# db4a

An unofficial native port of **Dune: The Battle for Arrakis** (Mega Drive, 1993).
Play the campaign or fight a **[skirmish](#skirmish) on 27 maps** as
Atreides, Harkonnen, or Ordos.

**[Download for Windows and Linux](https://github.com/Vegasq/db4a/releases/tag/remaster-latest)** ·
[Website and screenshots](https://vegasq.github.io/db4a/) ·
[Build from source](#requirements)

| In the game | What to do |
|---|---|
| [Start a battle](#skirmish) | Click through the intro, choose **Skirmish**, then pick a map and both houses. |
| [Command units](#mouse-control) | Drag to select, right-click to move or attack, and hold Shift to queue orders. |
| [Zoom the battlefield](#display-settings) | Use the mouse wheel to zoom around the pointer. The radar and HUD keep their size. **F9** opens display settings. |
| [Save and resume](#saved-games) | **F6** opens Save Game. Use **F7** or **Load Game** on the title screen to resume. |
| [Open the menu](#controls) | **Esc** opens Options. Choose **Exit Game** to quit. |

## Standalone build

**The game runs without a cartridge file.** The default build links the
native gameplay and sound code with the extracted game resources.
After building, the SDL executable needs SDL2. You can run it from a
directory containing just the executable.

```sh
make
make play
# Or launch directly with an optional window scale
./build/db4a-port-sdl 3
```

A fresh build extracts data from the supplied European cartridge once.
Keep `build/assets/` or set `ASSET_DIR` to reuse an extraction without the
ROM. The executable still contains original artwork, scripts and audio
data. See [Legal](#legal).

Open `build/assets/index.html` locally.
The catalog connects scenes, portraits, units, terrain, structures, tutorials
and construction pictures to their editable PNGs. The house-selection
background and 33 catalog pictures can each be edited as one indexed PNG.
[Building from extracted assets](docs/assets.md)
shows how to keep your own work separate, review it with
`make preview-art ART=art` and run it with `make play-port ART=art`.

The [harvester workflow](docs/assets.md#edit-the-harvester) gives you
separate body and dust sheets and previews all 24 poses in each house's
colors. To see health and spice cargo above visible friendly units, run
`DB4A_UNIT_BARS=1 make play-port` or set `unit_bars = 1` in `db4a.conf`.
The overlay defaults to off and leaves simulation and save data unchanged.

For a headless run, use `./build/db4a-port 600` for 600 frames.
`make play-reference` runs the original ROM-backed implementation for
comparison. [Standalone build details](docs/assets.md#standalone-executables)
explain which resources are linked and what still uses legacy pointers.

---

On start-up the game shows a short notice saying that this is an unofficial
native port, not a Sega release and not connected to the rights holders, and
where the source lives. Any key dismisses the notice. A mouse click during
the notice or intro takes you straight to the title menu. Enter or Start
also skips the intro. Set `skipintro = 0` to watch the whole sequence.
`splash = 0` hides the notice. Please leave it on in anything you hand to someone else.

## Status

All three houses are playable. Replays cover mission progression, victory,
and defeat. Skirmish tests cover all **162** combinations of terrain and
opposing houses. See [Testing](#testing) for the checks you can run locally.

| | |
|---|---|
| **CPU** | 19667/19667 SingleStepTests m68000 vectors |
| **Z80** | zexdoc, plus per-instruction T-state timing |
| **Rendering** | Reference comparison with Genesis Plus GX, pixel-exact menus and 99.2% gameplay agreement in the recorded tests |
| **Audio** | YM2612 and PSG at 44.1 kHz |
| **Pacing** | 49.7015 Hz PAL simulation target, with adaptive display timing |

The [reference build](#how-it-works) lets us compare native routines with
the original game. The standalone player adds group orders, skirmish, and
mouse-driven menus. Those changes can affect how a battle plays out.

### Known limitations

- **Sound fidelity.** The mix and some FM envelopes still differ from
  the reference. See the [audio notes](docs/audio-plan.md).
- **Rendering.** Some unit positions differ from the reference by a pixel
  or two. The comparison above covers the original game screens, excluding
  new controls and overlays.
- **Not every mission has been played.** The campaign's structure is verified
  (all houses, mission progression, win and lose), but the later missions of
  each house have not been played through.

---

## Download

Windows and Linux packages include the game resources in the executable.
You can start playing without extracting any assets.

### [db4a remaster (latest)](https://github.com/Vegasq/db4a/releases/tag/remaster-latest)

| | |
|---|---|
| `...-windows.zip` | Unzip anywhere and run `play.bat`. SDL2.dll is in the folder; there is nothing to install. |
| `...-linux.tar.gz` | Needs SDL2 from your distribution; `./play.sh` says so and names the package if it is missing. |

Each archive carries a `BUILD.txt` that identifies the build exactly -- quote
it in a bug report -- and a `report/` directory for anything worth sending
back. `play.sh --record` / `play.bat --record` writes your inputs to it, and a
recording replays deterministically, so a bug caught in one can be reproduced
rather than hunted for.

The release updates after successful packaging on `master`. Check the
commit listed on the release page against `BUILD.txt` to identify a build.
When upgrading, copy your `saves/` folder and `db4a.conf` to the new folder.

---

## Requirements

Linux, macOS and Windows; CI builds and tests all three.

### Linux

Developed on Fedora 44; any distribution with these packages should work:

```bash
sudo dnf install -y python3-capstone python3-pillow binutils-m68k-linux-gnu asl SDL2-devel
```

| Package | Used for |
|---|---|
| `python3-pillow` | Extracting artwork and linking game data |
| `python3-capstone` | 68000 disassembly during code discovery |
| `binutils-m68k-linux-gnu` | cross-checking capstone's output |
| `asl` | 68k assembler, for round-tripping experiments |
| `SDL2-devel` | video, input and audio |

### macOS

```bash
brew install sdl2
python3 -m pip install capstone pillow
```

### Windows

Through [MSYS2](https://www.msys2.org/), from its **MINGW64** shell -- not the
MSYS or the UCRT64 one. `gcc` there produces a native Windows binary linked
against the MSYS2 SDL2.

```bash
pacman -S --needed make diffutils coreutils \
    mingw-w64-x86_64-gcc mingw-w64-x86_64-pkg-config mingw-w64-x86_64-SDL2 \
    mingw-w64-x86_64-python mingw-w64-x86_64-python-capstone \
    mingw-w64-x86_64-python-pillow
```

capstone and Pillow come from `pacman`, never `pip`: pip has no wheel for
MSYS2's Python, so it falls back to building capstone from source, wants
cmake, and then fails looking for a DLL it never produced. Pillow is required for the asset tools. Some test
targets also use `cmp` from `diffutils`.

The MSYS2 build produces `build/db4a-port.exe` and
`build/db4a-port-sdl.exe`. The graphical program links against the
Windows GUI subsystem. Redirect its diagnostics to a file or run it
from the MINGW64 shell to see the startup banner.

### The ROM

**Already present**, at the path below. `make verify-rom` checks it against the
known-good SHA-1, and every analysis target depends on that check passing:

```
roms/Dune-The-Battle-for-Arrakis_Genesis_EN/Dune - The Battle for Arrakis (E).bin
```

```
size  1048576
sha1  133cc86b43afe133fc9c9142b448340c17fa668e
```

First extraction, reference builds and comparisons use this file.
The standalone executables run without it. An extraction from before
the linked build needs a one-time refresh with `make assets`.

Everything *derived* from the cartridge is still gitignored: framebuffers, RAM
dumps, save states, audio captures and packaged builds, every one of them
regenerable from a `make` target.

---

## Building and playing

```bash
make            # generate, build, and run the unit tests  (~35 s)
make play       # play
```

### Controls

| | |
|---|---|
| Arrow keys | D-pad |
| Left click | Select a unit or building, or clear the selection on empty ground |
| Left drag | Select friendly units inside the box |
| Shift + left click / drag | Toggle one unit / add a box to the selection |
| Double-click or Ctrl + click | Select all units of that type on screen. Hold Shift to add them |
| F2 | Select all controllable combat units on the map |
| Ctrl + 0–9 / Shift + 0–9 | Set a control group / add selected units to it |
| 0–9 | Recall a group. Double-tap to center the camera |
| Right click | Move the selection to ground or attack an enemy |
| Right click an idle yard or factory | Repeat its last product when no units are selected |
| Click a selection portrait | Keep one unit. Shift removes it, Ctrl keeps its type |
| A then left click | Attack-move to ground or focus fire on an enemy |
| Shift + right click | Queue a waypoint. Hold Shift to see the lead unit’s route |
| S | Stop and clear queued orders |
| Mouse wheel | Zoom the map or cycle a music or sound preview in Options |
| Menu above the minimap | Open mission Options |
| Right click in a panel | Go back or decline a confirmation |
| **Q / W / E** | Controller A / B / C (Z/X/C, Space and Alt also work) |
| Enter | Start (Tab also works) |
| **F5 / F8** | Quicksave / quickload |
| **F6 / F7** | Open Save Game / Load Game |
| **F9** | open or dismiss display settings |
| **F11** | toggle desktop fullscreen |
| **P** | pause |
| **`** or **F** | fast-forward while held |
| Esc | Open Options from play or the title screen. Press again to go back. Cancels targeting or a drag first |

Choose **Exit Game** in Options to close the game. Save first if you want
to keep your progress. During the intro, pause or replay, Esc opens a
short menu with **Back** and **Exit Game**.

### Skirmish

Click **Skirmish** on the title screen. Pick one of 27 maps, your house
and a different enemy house. Use the arrows or mouse wheel to cycle choices.
Click the terrain preview or press Space to **Browse** nine maps at a time.
The wheel and Page Up / Page Down change pages. Click a map or use the
arrow keys and Enter to select it. Colored squares mark the two construction
yards. Click **Start Battle** or press Enter. Esc or right click goes back.

Destroy the enemy base before you lose yours. You start with a construction
yard, troops and 3,000 credits. The computer has a working base and 2,000
credits. The six compact maps are 32×32 and the other 21 are 64×64.
The last three maps use terrain absent from the campaign. On Split Crag
the enemy trains infantry instead of building vehicles.
Use **Menu → Restart Battle**
to try again or **End Skirmish** to return to the title. Skirmishes can
be saved and loaded like missions. Results do not advance the campaign.

### Saved games

Click **Load Game** on the title screen to resume a save. During a mission,
click **Menu → Save Game → New Save**. Type a name up to 16 characters or
keep the suggested name, then click **Save**. Select an existing entry
and confirm **Overwrite** to replace it.

**Menu → Load Game** asks before leaving the current mission. The list
shows the newest saves first, with the house, mission or skirmish map
and local save time.
Use the wheel or left and right arrows to turn pages. Up and down move the
selection, Enter confirms, and Esc or right click goes back.

Named saves live in `saves/` by default and survive `make clean`. Set
`saves` in `db4a.conf` to use a different folder. The load list also
includes your F5 quicksave and compatible `.state` or `.db4a` files in
that folder. Keep saves local as they contain game data.

### Display settings

Press **F9** to pause the game and open Display Settings. The screen fits
the window like Options and stays the same size as you zoom the map.
Use **↑ / ↓** to choose a row and **← / →** to change it, or click
the arrows. **Enter** applies your choices immediately. **Esc** or
**F9** discards pending changes.
A game paused with **P** stays paused when you close Display Settings.

- **Resolution** changes the window size. The list includes presets that
  fit the current display and the current window size.
- **Display mode** switches between windowed and desktop fullscreen.
  Fullscreen uses the monitor's current resolution.
- **Map zoom** shows magnification as a percentage. Use the arrows or
  scroll with this row selected to adjust it.

During live play, **scroll up to zoom in** and **down to zoom out**.
Six wheel clicks double or halve magnification. The camera keeps the
point under the cursor in place as far as the map edges allow. The window
size stays the same. Press **F9** then **Enter** to save the current zoom
for next time. Recording and replay use a fixed zoom.

Zoom leaves the credits, portraits, status bars and radar at a fixed
size along the right edge of the window. Optional health and cargo
bars keep their size as they follow units. Selection brackets scale
with the map.

Menus and cutscenes keep their 320×224 composition. During live mouse play
the battlefield follows the window aspect ratio. At maximum zoom-out on
a 16:9 display, large maps show 1820×1024 map pixels. Compact maps show
1024×576, so you can scroll north and south across the remaining terrain.
Unexplored ground remains black.

At wide zoom levels, repeated terrain tiles share drawing work. If drawing
falls behind, the game can skip a picture while continuing to run the
simulation and mix music. This keeps zoom from changing playback speed.
See [zoom and playback timing](docs/widescreen.md#zoom-and-playback-timing)
for diagnostics.

Apply saves changes in `db4a.conf` or the file selected by `DB4A_CONF`.
Environment overrides still take priority at startup. Passing a scale
on the command line overrides the saved window size for that launch.

### Mouse control

**On by default.** Drag with the left button in either direction.
Green brackets mark selected units. The sidebar shows the lead unit.
Right-click ground to move the group to nearby open tiles, or right-click
an enemy to focus fire. Harvesters can still gather spice. The selection
stays active for the next order. Saved games retain the selection, numbered
groups and queued orders. A new mission starts with empty groups.

**Selection panel.** Select two or more units to see their portraits and
health bars at the bottom of the screen. Hover over a portrait to identify
the unit on the map. Click to select it alone, Shift-click to remove it,
or Ctrl-click to keep only that type within the group. Use the arrows or
wheel over the panel to browse groups larger than 12.

**Repeat production.** With no units selected, right-click your idle
construction yard, factory or barracks to build its current product again.
You can also right-click the selected producer's sidebar picture or product
preview. The usual production and credit checks apply. Starports keep
their order screen.

**Attack-move.** Press **A** for red targeting brackets. Left-click ground
to advance, engage visible enemy units in weapon range and continue toward
the destination. Right-click or press Esc to cancel targeting. Hold Shift
when clicking to queue the attack-move. Each unit can queue up to 16 orders.
An ordinary right click replaces the queue. Deselecting leaves orders running.

Left-click empty ground to clear the selection. Left-click an enemy to
inspect it or click a selected building
again to open its controls. During building placement, left click places
the building and right click cancels. Middle click still sends C on the map.
The outer 24 pixels of the screen scroll the map.

**Menus.** Click **Menu** above the minimap to open mission Options.
**Display** opens the F9 settings. Click a setting to toggle it. Use the
arrows or wheel on Music Test and Sound Test to change the preview, then
click its name to play it. **Back** or right click returns to the previous
screen. Right click cancels a confirmation or discards pending Display changes.

Hover over a Construction Yard or Starport item to see its name, price and
preview. Click the item to order it. Right click exits the panel. Empty slots
and disabled commands do nothing when clicked. You can also click the title
menu, house shields, Mentat answers and on-screen password keys directly.

The cartridge cannot do this itself: it moves its cursor at three pixels a
frame and starts scrolling a quarter of the way in from each edge, which suits
a d-pad and cannot be made to follow a pointer. So the cursor position is
written directly instead, and the scroll band replaces the centre box.

```bash
DB4A_MOUSE=0 make play        # or `mouse = 0` in db4a.conf
```

| | |
|---|---|
| `DB4A_MOUSE_EDGE=24` | how deep the scroll band is |
| `DB4A_SCROLL_MAX=6` | top scroll speed, px/frame (the cartridge's is 3) |
| `DB4A_SYSCURSOR=1` | keep the system pointer visible over the window |
| `DB4A_MENU_MOUSE=0` | disable direct menu clicks and keep mouse control of the map |

Gamepads are supported. Any button can be remapped without rebuilding:

```bash
DB4A_KEYS="a=q,b=w,c=r" make play
DB4A_GAIN=8 make play          # louder
```

### Widescreen

New mouse sessions start at **100% zoom (600×336)** in a 1200×672 window.
Saved `wide` and `tall` values set the initial view. Live mouse play fits
the width to the display at the saved zoom, including when loading an older
square view. Fixed views support 320–1984 pixels wide and 224–1024 pixels high.

In gameplay extra map space opens to the left and below the original view.
The SDL player draws the HUD separately, anchored to the window.
Menus, the mentat and the cutscenes are 320-wide compositions with nothing to
anchor a wider one, so they are centred with black bars — the widened strip is
gated on the gameplay scene handlers rather than drawn everywhere.

The extra picture comes from the game's own **map data**, read straight out of
work RAM, rather than from whatever the tilemap happens to still hold: the
cartridge only ever writes tiles for the 320 pixels it believes are visible, so
reading those back gives you leftovers that depend on which way you last
scrolled. Map data has no such dependence. It cannot invent map, so ground you
have never explored stays dark exactly as the cartridge would leave it.

```bash
DB4A_MOUSE=0 DB4A_TALL=224 make play WIDE=320   # original view, keyboard or gamepad
```

`make check-res` compares the original composition at nine view sizes.
`make check-mission` checks the simulation against a recorded mission.
See [widescreen notes](docs/widescreen.md) for the measurements.

### Recording and replaying

Input can be recorded and replayed deterministically, which is how the
regression tests are made:

```bash
make record REC=data/recordings/mine.txt
make replay REC=data/recordings/mine.txt SHOTS=6000,12000
```

### Handing a build to someone else

```bash
make dist              # -> build/dist/db4a-<branch>-<sha>/
make dist DIST=-t      # ... and the same folder as a .tar.gz
```

The folder contains the linked game, a launcher, settings and a
`BUILD.txt` identifying the binary. Run `./play.sh` on Linux or
`play.bat` on Windows. The launcher accepts `--record` and
`--replay FILE`. The package includes game data inside the executable.
Keep the output under an ignored directory such as `build/dist/`.

---

## How it works

**Standalone game.** The native C implementations use the verified
entry index and [linked data](src/game_data.c). A missing resource
reports its address and the calling routine. The game has no fallback
to a generated CPU implementation or external image.

**Reference build.** 68000 basic blocks are translated to generated C
functions, each returning the next PC, driven by a flat dispatch loop in
`src/dispatch.c`. Indirect transfers are computed return values rather than
nested calls, so the C stack never grows.

This was chosen over a manual matching decompilation — realistically
person-years for a 1 MiB ROM — and over extracting assets into a new engine.
The deciding factor was that the main state machine dispatches through a
function pointer read from `$FFFFE002`, so purely static analysis cannot reach
most of the ROM. Static recompilation degrades gracefully where analysis is
incomplete.

**Instruction semantics are defined exactly once**, as data, in
`tools/semantics.py`. That is the load-bearing decision in the project: the
recompiler and every generated test come from the same definition, so an
instruction cannot behave one way in one place and differently in another.

**Code discovery** starts from the exception vectors and follows branches and
calls, then iterates jump-table recovery to a fixpoint. Several passes recover
entry points that nothing branches to — handlers whose address is a long
immediate, script-interpreter tables reached through an address register,
anchored tables of absolute pointers. Run `make analyse` to regenerate the discovery report.

**Some game logic is ours.** `src/cursor.c` reimplements the cartridge's
cursor edge-scrolling in C, so its thresholds are variables rather than
instruction immediates. A *native override* replaces one basic block with a C
function that does the same job and returns the same next PC; `make
check-native` runs both implementations on every call and diffs RAM, registers,
flags, cycles and the exit PC. `docs/natives.md` covers the method, how to pick
the next routine, and what an override costs.

**Verification** runs at four levels, described in `docs/verification.md`:
instruction vectors, machine invariants, frame and memory comparison against
Genesis-Plus-GX, and the Z80 exercisers.

---

## Testing

```bash
make                  # unit tests: flags, addressing, semantics, PSG, YM2612, Z80 timing
make check-cpu        # 19667 m68000 instruction vectors
make check-z80        # zexdoc
make check-operands   # every discovered instruction parses
make check-settings   # display, zoom, slow rendering and audio pacing
make check-battle     # selection panel, control groups and orders
make check-skirmish   # all 27 maps and six house pairings per map
make check-save-menu  # named saves, overwrites and campaign/skirmish loads
make check-state      # save a state, resume from it, require an identical frame
make check-houses     # all three houses load
make check-native     # C overrides match the cartridge code they replace
make check-menu       # menu clicks, previews, purchases and confirmations
make check-menus      # pointing at a house shield or mentat answer selects it
make analyse          # regenerate code discovery from the ROM

# against the reference emulator (needs ref/gpgx, see docs/verification.md)
make compare-screen SCENARIO=houseselect FRAME=2800

# the deepest test in the tree: a recorded mission played to Victory
make replay REC=data/recordings/level1atredis.txt SHOTS=18000
./tests/defeat.sh     # win mission 1, then lose mission 2
```

---

## Layout

```
tools/semantics.py   single source of truth for 68000 instruction semantics
tools/trace.py       code discovery
tools/recomp.py      68000 -> C translation
tools/refhost.c      drives Genesis-Plus-GX headlessly as an oracle
src/gen/             generated code (not committed; reproducible)
src/                 dispatch loop, HAL, VDP, Z80, PSG, YM2612, frontends
tests/               unit tests and scripted playthroughs
docs/roadmap.md      goals, acceptance criteria, milestones
docs/natives.md      replacing cartridge code with C
docs/buildmenu.md    the build console: grid, RAM layout, how to drive it
docs/menus.md        survey of every screen: which can take mouse input
docs/verification.md how correctness is established
docs/journal.md      chronological record, including what went wrong
CLAUDE.md            working notes and hard-won gotchas
```

`docs/journal.md` is worth reading if you are doing anything similar. It records
the bugs that were hard to find and, more usefully, the several occasions where
a measurement pointed confidently in the wrong direction.

---

## Legal

*Dune: The Battle for Arrakis* is **© Virgin Interactive / Westwood Studios**.
Westwood was acquired by Electronic Arts in 1998, so the rights are EA's today.
This project is unaffiliated with any of them, and is a technical exercise in
binary translation.

**The repository includes a copy of the cartridge**, at
`roms/Dune-The-Battle-for-Arrakis_Genesis_EN/`. Initial resource extraction,
disassembly and reference tests use it. The standalone game contains
derived data and runs without a separate copy of the ROM. Nothing about the
game's age changes who owns it, and no claim is made here that including it is
permitted.

**If a rights holder asks for it to be removed, it will be removed** — promptly,
and from the history rather than just the tip, so clones stop carrying it. Open
an issue or contact the repository owner. The rest of the project stands without
it: every tool, every test and every line of hand-written C here is original
work, and the build falls back to requiring a user-supplied dump exactly as it
did before.

The source branch excludes local framebuffers, RAM dumps, save states,
audio captures and packaged builds. The project website shows selected
screenshots captured from the game.

### Licence

This project's own work is **MIT licensed** — see [LICENSE](LICENSE). That
covers everything written here: the analysis tools, the semantics table and the
code generated from it, the C runtime, the SDL2 hardware layer, the tests and
the documentation.

**It does not cover the cartridge**, at
`roms/Dune-The-Battle-for-Arrakis_Genesis_EN/`, or anything derived from it.
That is not ours to license, and the MIT grant above should not be read as
purporting to give you any rights in it. The generated C under `src/gen/` is a
translation of the cartridge's code and inherits that same status, which is why
it is a build output rather than a tracked source file.
