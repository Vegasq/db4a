# Native mouse input in menus

Each menu claims the pointer when its controls appear. A native input
poll consumes clicks in order, including quick clicks between game frames.
Screen changes clear the queue. The SDL frontend only accepts a left click
if press and release hit the same control. Empty space has no action.
Hover updates the selection when the pointer moves, so a stationary
pointer leaves keyboard and gamepad navigation alone.

`src/menus.c` defines targets in original 320×224 coordinates. SDL fits
this composition to the window independently of map zoom. The Menu button
above the radar uses the sidebar transform instead, including when it sits
in the margin of a square map. The [build console and Starport](buildmenu.md)
use their live offer tables for hit testing.

The Display screen uses the same 320×224 grid as Options, including when
opened with F9 from the battlefield. `tools/menu_art.py` compiles the
dialog font, cursor, palette and desert scene from the extracted parts and
any `ART` overrides. Both screens use the same lettering for mouse controls.
The SDL frontend restores the terrain under the original Start prompt
before drawing the new links. These changes leave the game planes intact.

## Skirmish

The Skirmish link on the title screen opens a paused SDL dialog. The
arrow keys select a row and cycle its values. Left click or scroll over a
row to change it. Choosing the opponent's house as your own swaps sides.
Click the preview or press Space to open the three-page browser. The
wheel and Page Up / Page Down change pages. Arrow keys move the highlight.
Click or press Enter to select, or go back to keep the original choice.

`src/skirmish.c` uses each of the 27 extracted terrain grids once. Map
IDs 0–5 preserve the original skirmish scenarios from missions 3 and 5,
including their forces and team orders. IDs 6–26 use separate layouts
with the chosen owners already assigned. The scenario reader uses A2 as
a byte offset into the layout records. The map and houses in the save
are sufficient to reconstruct them. Positions use a 64-tile stride.
Compact grids store their terrain with a 32-tile stride and the game
adds (16,16) to their local positions. The preview uses local coordinates.

The final page includes Lost Basin, Silent Erg and Far Ridge, from grids
9, 18 and 26 respectively. No campaign scenario uses these grids.
Split Crag uses barracks on a narrow shelf and South Spur wraps its
production buildings around a mountain. The other new maps share a
six-by-four base layout. Sandworms remain neutral. All maps use the seventh
tech level and base destruction as the win and loss condition. Skirmishes
skip the campaign briefing, password award and progression.

The computer starts with the scenario's base. Its construction yard
chooses from five sites recorded on building loss (`building_remove.c`
at `$F804`, `ai_orders.c` at `$234FC`). Placement checks the old sites in
`building_tick.c` at `$C2E2`. There is no general plan for expanding from
a lone yard. Skirmish enables factory orders on the computer house from
the start, so it can produce units before first contact.

Input logs record the choice as `frame skirmish map player enemy`.
Maps are numbered 0–26 in menu order. Houses are 0 Harkonnen, 1 Atreides
and 2 Ordos. Run `make check-skirmish` for all 162 starts, AI production,
save/resume, restart, exit and both outcomes.

## Mission and title Options

The SDL frontend adds Load Game to the title and Save Game and Load
Game to mission Options. These targets bypass the original row index
and input log. The browser pauses simulation and uses the Display
screen's viewport, lettering, selector and terrain. Loading is disabled
in the browser while recording.

Campaign saves use version 2. Skirmish saves use version 3 with an extra
block for the map, both houses and match status. The browser appends a
24-byte `D4SG` trailer with the name, house, mission and an Options flag.
For skirmishes the mission byte holds the map index with its high bit set.
The flag tells the frontend to return through the normal mission Options
exit after loading. Older state readers can still load campaign saves. The
browser offers unlabelled states and the configured quicksave for
loading only. Run `make check-save-menu` to test the SDL browser in
an isolated folder.

Esc opens Options from the title or battlefield. It uses the recorded
title click or HUD Menu action. Esc in Options sends Back. Exit Game is
local to SDL, so replaying the recording never quits the application.
During the intro, pause or replay, Esc opens a local Back / Exit Game
menu without advancing the simulation.

Click Menu or press Start during a mission. The options poll at `$20F20`
uses A4 to expose Restart Mission and Pick Another House only during a
mission. The row number and cursor Y must agree, including the gap above
Enter Password. A click sets both and clears any remaining slide distance.
The preview arrows and wheel select a track or effect. Clicking the row
plays it. Back exits, Display opens the F9 settings. Right click backs out
and picks No in the confirmation dialog.

The confirmation poll at `$21AE2` reads the selection at X 112 or 180.
The password keyboard at `$2165C` has three rows of ten 16-pixel cells
starting at (84, 52). END spans both of the last two cells.

`DB4A_MENU_MOUSE=0` disables direct menu input. `DB4A_LOG_MENUS=1` logs
screen transitions. `make check-menu` replays the screens and purchases,
`make check-menus` tests hover and centering, and `make check-settings`
covers the SDL viewport, zoom, save and reload.

## Screen survey

Logged with `DB4A_LOG_SCENE=1`, which prints the function pointer at
`$FFFFE002` whenever it changes.

| scene | screen | interactive? |
|---|---|---|
| `00017C32` | Virgin / Westwood intro | no |
| (none) | DUNE title, then the START GAME menu at frame 2164 | yes |
| `00013144` | attract-mode terrain tutorial, after ~4000 idle frames | no |
| `00004500` | house selection and build panels | yes |
| `00024724` | mentat: house description, then the join question | **yes**, at the question |
| `00024812` | region map | not investigated |
| `00006D0C` | gameplay | done |
| `0000608E` | placing a building | done |

**The title menu has no scene of its own.** `$FFFFE002` holds `00017C32` from
frame 351 to 1404 and then goes back to zero, because the planet zoom, the DUNE
title and the START GAME / OPTIONS / TUTORIAL menu are one routine that waits
for vblank itself rather than returning to the dispatcher -- the same shape as
the mentat's YES/NO. So it is identified by its input loop `$178C8` running,
which the intro skip watches. The native input poll accepts pointer choices
at `$178CE`. The three eight-pixel rows start at Y 160, 168 and 176.
Hovering moves the arrow at `$FFD70E`, which `$17A9A` reads to choose an
action. A short click is queued until the poll sees it.

`make check-settings` checks the logical coordinates on a 4K window and
compares the title and Options screens to a 320×224 run. The latter
comparison also checks that a fresh process can select Options after
loading a title save.

The flow is intro, title menu, house selection, mentat, region map, mission.

```bash
DB4A_LOG_SCENE=1 ./build/db4a "$ROM" 6000        # unattended boot
```

## House selection — clickable

Three shields, left/right to move, any button to confirm.

There is no index variable. The game stores the highlight's X position and
derives the house from it at the moment you confirm:

```
004948  cmpi.w #$20, $ffbef8.l    ; left guard, x=32
004952  move.w #$ffa8, $ffbf02.l  ; LEFT  -> slide -88
00496E  cmpi.w #$c8, $ffbef8.l    ; right guard, x=200
004978  move.w #$58,  $ffbf02.l   ; RIGHT -> slide +88
004986  andi.w #$70, d0           ; A, B or C confirms
00498C  cmpi.w #$20, $ffbef8.l    ->  Atreides
00499C  cmpi.w #$78, $ffbef8.l    ->  Ordos
0049AC  cmpi.w #$d0, $ffbef8.l    ->  Harkonnen
```

| | |
|---|---|
| `$FFBEF8` | highlight X: 32 Atreides, 120 Ordos, 208 Harkonnen |
| `$FFBF02` | pixels left to slide; **must be 0** or a direction is ignored |
| block `$4808` | the per-frame handler; slides 4 px and plays a click on arrival |

The shields and their labels occupy exactly `x 32..111`, `120..199`, `208..287`
over `y 64..151` — the highlight X values are the left edges, 88 apart.

The house poll at `$4934` sets the highlight X directly and clears
the slide distance for a pointer choice. The original four-pixel steps
remain available to the d-pad.

## The mentat — clickable at the question only

The sequence is: two or three screens describing the house, then
"DO YOU WISH TO JOIN HOUSE ATREIDES?" with **YES/NO buttons**, then the mission
briefing.

The buttons are easy to miss. They appear only after the question has been on
screen for a while — sampling at 25-frame intervals across the question showed
no buttons at all, and the first conclusion drawn from that was that the whole
mentat sequence had nothing selectable. It was wrong. They are visible by frame
1700 of `data/recordings/level1atredis.txt`.

| | |
|---|---|
| YES | `x 192..271`, `y 168..183` |
| NO | `x 192..271`, `y 192..207` |
| selector | three sprites at `$FFA62D`/`$35`/`$3D`, Y `$28` = YES, `$40` = NO |
| block `$25CF4` | writes the selector every frame while it is up |

Up/down moves between them, A confirms. Same shape as house selection: the
game stores the selector's position, not an index.

The description and briefing screens on either side have nothing to select —
any button pages them, and left click already does that, so they need no work.

The pointer updates all three sprite words at `$25CAE` before the
handler checks for confirmation. The Y words include the sprite offset
of 128, giving `$128` for Yes and `$140` for No.

## Replays

The input log stores hover in game pixels and a separate
`frame menu action x y` line for a completed click. Actions 1 through 4
are click, back, previous and next. Opening mission Options uses
`frame options 0 0 0 0` in the battlefield queue. Display settings are
local to the frontend. See `tests/check_menu_pointer.py` for examples.

## Not investigated

The region map (`00024812`) between the briefing and the mission. It shows the
territory being fought over and may be purely presentational, but that has not
been checked.
