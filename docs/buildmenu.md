# The build console (and the Starport)

Both catalogs use the same three-column grid. The native input loop calls
`buildmenu_input()` after reading the controller. It can accept a pointer
choice at that point, before any command has been confirmed. Other menu
handlers are described in [menus.md](menus.md).

The scene pointer alone is ambiguous. The console uses `$004500` during
a mission, and that handler also runs during loading and house selection.
The native loop claims the pointer on entry and releases it on exit.
Loading a state inside the loop restores pointer input on the next poll.

## Getting one on screen

```bash
DB4A_REPLAY=data/recordings/power.txt \
  DB4A_SAVE_AT=2645:data/states/buildmenu.state ./build/db4a "$ROM" 2700
```

Frame 2645 of the power-station recording sits in the console with the
highlight on EXIT and nothing pending. Frame 2660 is *not* usable: the
recording presses A there, so a state saved at 2660 dismisses the console a few
frames after it loads. Save states are gitignored — they contain cartridge
VRAM — so this is a command to re-run, not a file to commit.

## The grid

The handler is at `$8462`, called from `$288E4`, and it is a jump table on the
low four pad bits:

```
008472  movem.w  $ffbf8a.l, d0-d1     ; d0 = column, d1 = row
00847A  jmp      $847e(pc, a0.w)      ; dispatch on the direction bits
0084AC  cmpi.w   #$3, d0              ; columns 0..2
0084C0  cmpi.w   #$6, d1              ; rows 0..5
0084C8  ...      d2 = d1*3 + d0       ; linear cell index
0084D6  lea      $ffbf8e.l, a0
0084DC  move.b   (a0, d2.w), d3       ; the item in that cell
0084E0  cmpi.b   #$80, d3
0084E4  beq      $856e                ; empty -> refuse the move
0084E8  movem.w  d0-d1, $ffbf8a.l     ; commit
```

So:

| | |
|---|---|
| `$FFBF8A` | column, word, 0..2 |
| `$FFBF8C` | row, word, 0..5 |
| `$FFBF8E + row*3 + col` | item code in that cell, byte |
| `$80` | empty cell — the game refuses to move onto it |

Dumped from the state above, the table reads exactly what is on screen:

```
row 0: FF FC FB      EXIT, FIX, STOP
row 1: 01 09 80      concrete, a building, empty
row 2: 80 80 80      ...and the rest empty
```

That last point matters: **the game already tells us which cells are
clickable.** A hit test does not have to guess.

## Where the cells are

Measured by driving the highlight to a known cell and finding the red outline:

```bash
DB4A_LOAD=data/states/buildmenu.state DB4A_PRESS="2660:right" DB4A_HOLD=6 \
  DB4A_SHOTS=2700 DB4A_PPM=/tmp/x ./build/db4a "$ROM" 100
```

| cell | rectangle |
|---|---|
| row 0, col 0 (EXIT) | x 32..63, y 48..71 |
| row 0, col 1 (FIX) | x 64..95, y 48..71 |
| row 1, col 0 (icon) | x 32..63, y 72..95 |

A regular grid: **32 x 24 pixel cells, origin (32, 48)**, so

```
col = (x - 32) / 32        row = (y - 48) / 24
```

covering x 32..127 and y 48..191.

## Direct selection

`src/buildmenu.c` reads the occupied slots from the live table. On a new
hover it passes the column in D0 and row in D1 straight to the normal
offer lookup at `$84C8` or `$91D2`. This also handles disconnected slots.
The preview routines at `$8302` and `$905A` update the picture, name and
price. The four directional offsets are 0, 2, 4 and 6. For a pointer choice,
offset 8 sends the highlight straight to its final position at `$8568` or
`$925C`.

A click carries its own cell. After any necessary preview update it resumes
at `$28894` or `$28AD6` to validate the selected command, availability and
cost. Disabled FIX and STOP still show their previews. Empty areas have
no target. Right click selects EXIT.

`make check-menu` checks the build grid at two widths and exercises actual
orders in the standalone game. The Starport test gives a yard in a temporary
copy of mission one a Starport inventory. It checks that hovering a Trike
and clicking a Tank decrements only Tank stock. An optional real Starport
save also works with `tests/buildmenu.sh`.

## The Starport

Same console, vehicles instead of buildings. Two of its four differences would
be easy to assume and wrong, so all four are listed:

| | build console | Starport |
|---|---|---|
| d-pad handler | `$8462` | `$916C` |
| column / row | `$FFBF8A` / `$FFBF8C` | `$FFBFC8` / `$FFBFCA` |
| cell table | `$FFBF8E` | `$FFBFCC` |
| grid rows | 6 (`cmpi.w #$6,d1` at `$84C0`) | **4** (`cmpi.w #$4,d1` at `$91CA`) |
| empty marker | `$80` (`$84E0`) | **`$FF`** (`$91EA`) |

Cell geometry is shared -- 32x24 from origin (32,48) -- and was measured rather
than assumed: driving the highlight one cell right moves the changed pixels
from x 32..63 to 64..95, and one cell down from y 48..71 to 72..95, on both
screens. A live cell table reads `1C 1D 20 / 01 07 09 / 0A 0D 0F / 10 11 FF`,
which is EXIT/FIX/STOP and then eight purchasable vehicles.

The Starport may skip an input poll on alternating frames. The active
screen stays registered between polls, and the click queue holds each
target until consumed. `DB4A_LOG_CONSOLE=1` logs screen changes.

## The crash this came with

Pressing a direction in the Starport used to stop with `BAD PC 00009228`.
`$921E` is `jmp $9222(pc,d4.w)` indexed by byte offset, so d4 is 0/2/4/6. Three
slots hold `bra.b` entries; the fourth case's body is inlined at `$9228` and the
jump lands straight on it. The table walker stops at the first implausible
entry and `56 41` is not a `bra.b`, so the fourth handler was never decoded.
Fixed on `master` by seeding `$9228`.
