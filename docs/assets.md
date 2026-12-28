# Building from extracted assets

## Standalone executables

`make`, `make port` and `make port-assets` build the linked game.
The first build needs the European cartridge, Python 3.10+, Capstone
and Pillow. Refresh an older extraction once with `make assets`.
Run the following from the project root.

```sh
make port-assets
./build/db4a-port 600
./build/db4a-port-sdl 3
```

The command-line argument is a frame count for headless runs and a
window scale for SDL. Both are optional. Neither executable loads a
cartridge, external asset bundle or manifest. Keep SDL2 available for
the windowed program. Rebuild with `make port ART=art` after changing
PNG overrides. Leave out `ART` to relink the stock graphics.

[The resource compiler](../tools/link_assets.py) verifies the extracted
data and PC index. It emits one C array per resource and a sorted pointer
lookup table. The stock build links 1,598 resources totaling 884,230
bytes, plus the entry index and startup metadata. Build-time art edits
use a temporary workspace with holes for excluded files. The program
does not allocate or rebuild a cartridge. The original 24-bit pointers
still occur in scripts, display transfers, sound banks and save states.
[The lookup code](../src/game_data.c) resolves them into the separate
arrays and reports missing inputs with the address and reader PC.

The standalone build omits `code/`, both headers, the duplicate region,
and padding. Keep the remaining manifest parts, `index/native-pcs.bin`
and `runtime/`. The two sound uploads seed shared RAM and preserve save
compatibility. Native C implements both sound programs. The reference
build and exact image export still require the omitted files.

The startup delay keeps the original steps and interrupt timing.
`runtime/boot-sums.bin` supplies 82 intermediate sums for saves at PAL
frame boundaries. The resource compiler adjusts those values for art
edits, including appended streams. `runtime/message-tail.bin` and
`runtime/panel-mirror.bin` preserve two work RAM copies described below.

## Artwork catalog

Open `build/assets/index.html` locally. Pick a scene, then
select a spot on its plane to locate the 8×8 pattern, palette bank and
flip flags on the source sheet. The catalog lists other scenes that
share the same sheet. Plane previews include the off-screen columns.
Search by unit or building name to find pictures used in different places.
The current export has 203 editable sheets, 33 individual catalog pictures,
22 full palettes and seven shorter color tables. These counts describe the
identified formats. Some artwork may still lie in unclassified ranges.

Use **Browse all 29 source palettes** at the top of the catalog to
download the RGB swatches. Each preview also links its source files
where known. The displayed preview can combine several palettes.
Download the linked originals for editing. The PNGs under `preview/`
are reference images.

## Replace the house selection background

Use this picture to try a full screen redesign. The importer creates
the tilemap from the edited picture. The cursor remains a separate
sprite. Work in an independent directory so extraction and cleaning
leave your originals alone.

```sh
make assets
mkdir -p art/backgrounds
cp -n build/assets/backgrounds/house-select.png art/backgrounds/
# Edit the copy in indexed mode, keeping the palette entries in order.
make preview-art ART=art
# Review build/art-preview/index.html#house-select
make play-port ART=art
```

The window contains **512 × 224 pixels**, including columns outside
the 320-pixel viewport. Keep all four palette banks in the PNG. Within
each 8×8 tile use index zero for transparent pixels and select the
remaining indices from one range, 1–15, 17–31, 33–47 or 49–63.
Swatches use the same hardware color rounding as the separate palette
files. The importer reports the pixel position of an invalid tile.

The [background importer](../tools/background_art.py) preserves
priority bits, assigns palette banks, reuses exact and flipped copies
and reserves tile zero for a blank. Up to 768 distinct patterns fit
before the window at `$6000`. The compressed replacement has a private
descriptor list and a new map. An unedited copy round-trips exactly.
While using this file, omit `tiles/house-select.png` and
`colors/0a6a10.png` from the override directory.

## Edit the harvester

Open `build/assets/index.html#mission-ba00` for the body or
`#mission-7340` for the dust. The house selector previews the same
three phases for each faction. Columns run clockwise from north.
The game shows the effect during harvesting on spice or thick spice.

```sh
make assets
mkdir -p art/units
cp -n build/assets/units/harvester-*.png art/units/
# Edit one or both indexed PNGs in art/units.
make preview-art ART=art
# Open build/art-preview/index.html#mission-ba00
DB4A_UNIT_BARS=1 make play-port ART=art
```

- **harvester-body.png** is 96×32. Edit the north, northeast and east
  poses from left to right. The unit selector flips them for the other
  headings. The source uses the initial Atreides colors.
- **harvester-dust.png** is 48×16. Edit the three phases in order.
  The game positions each phase behind the body for the current heading.
- Keep indices 0–15 and transparency at index zero. The builder reads
  pixel indices. To change shared mission colors edit `colors/0a6c90.png`.
  The body and dust sheets are named views of `tiles/mission-ba00.png`
  and `tiles/mission-7340.png` respectively. Supply just one path per
  sheet. The builder rejects conflicting copies.

The optional bars use live unit health and the harvester's 100-unit
cargo scale. The renderer skips bars without room above the sprite,
including at the edge of the map, over fog or under a cursor.

## Try one self-contained picture

A construction picture has its own 16-color palette. This example
replaces the tank illustration in both menus while leaving its smaller
HUD icon and the unit on the battlefield intact.

```sh
make assets
mkdir -p art/cards
cp -n build/assets/cards/unit-09-tank.png art/cards/
# Edit the copy, preserving 96 × 56 pixels in indexed mode with 16 colors.
make preview-art ART=art
# Open build/art-preview/index.html#card-unit-09-tank in a browser.
make play-port ART=art
```

Use the generated catalog's **Used by** field to check aliases. The
PNG under `cards/` includes its palette. The importer allows new patterns,
removes the need to preserve tile sharing and updates every source pointer
for that picture. Palette-only changes leave the original map intact.
The separate `tiles/` images below use a different convention.

## Replace a sheet

For a first change use the house selection background. Its tiles are
exclusive to that scene. To set up an independent working copy once,
run the following from the project root.

```sh
make assets
mkdir -p art/tiles art/colors
cp -n build/assets/tiles/house-select.png art/tiles/
cp -n build/assets/colors/0a6a10.png art/colors/
```

Edit either copy and run `make preview-art ART=art` to check an offline
preview or `make play-assets ART=art` to play the regular build. Use
`make build-assets ART=art` to compile without launching the game.
Leave out `ART` to get the original appearance again. The normal
`make play` links the extracted stock artwork. No command here
writes to the original ROM. Keep your own art outside `build/` because
`make clean` removes that directory and extraction regenerates previews.

- Keep **indexed PNG** mode, dimensions, pattern order and pixel indices
  0–15. Each gray level represents one index. Index zero is transparent
  on a layer. Changing the PNG color table alone leaves the indices intact.
  Keep unused cells at the end zero. Disabling palette optimization in
  an editor helps avoid unintended reordering.
- Use **16×4 RGB PNG** files under `colors/` for full palettes. One pixel
  per swatch, one row per bank. Each component rounds to a multiple
  of 34 between 0 and 238. Previews of the title use the post-fade
  colors. Catalog and Starport use a mission palette with a separate
  16-color strip. Use the same dimensions as the exported strip,
  16×1 for `0a69d0` and 16×2 for the three portrait palettes. Other
  sources include the 8×1 confirmation colors at `08828c` and four
  10-color rows for the ending fades at `06c6f8`.
- A tile can appear in many places. Changing it changes all those uses.
  For a sprite the sheet arranges tiles in the VDP's column order. The
  importer applies the same order in reverse. Resolution and placement
  follow the existing tilemaps. Larger sprites or new layouts will need
  separate engine work.

### Startup image

The first four rows of tiles in `tiles/startup.png` form the complete
96×32 picture. The first 8×8 tile on the last row fills the rest of
the plane. Keep the other cells of this row empty. For a static color
change, edit `colors/001da4.png`. The animation replaces indices 2–12
using eleven consecutive colors from `colors/0018d6.png`, a 31×1 PNG.
The first step uses swatches 20–30, the last uses swatches 0–10.
The catalog shows the initial colors and all 21 steps. The game repeats
the cycle three times.

### Mission and campaign sheets

- Open **Mission** to inspect all 360 battlefield cells, 16 structure
  layouts and 27 terrain grids. Clicking a tile reports its source
  in `tiles/mission.png`, its reuse count and the cell's terrain class.
  Class 8 marks spice and 9 thick spice. The catalog shows the class
  of the cell itself. In play a class 13 overlay supersedes the ground.
  The source includes all 922 referenced patterns. The grid views
  omit live units and changes made by scenario scripts.
- Training scenes have separate frame and plane choices. Choose plane A
  or B to locate an individual tile. The combined image can contain
  pixels from two different sources. These are frame previews with
  their initial colors. Captions, the overlay, fades and dynamic palette
  changes are separate. Training 07 shares the patterns for 06 and
  training 10 shares those for 09.
- For a tank, `mission-b460` contains the turret and `mission-b100`
  the hull. For a siege tank they are `mission-ab00` and `mission-a7a0`.
  Edit each frame once. The direction preview uses the original flips,
  positions and firing variants for every pair of headings. Mission
  palette choices for other sprites are previews. The live caller can
  select a different bank or set attributes on individual pieces.
- Portraits divide into a base face and five frames each for eyes and
  mouth. Switch frames in the catalog to check placement. Territory
  previews show both planes with all ten regions enabled. The final
  row of `territory-09` stores two source tiles occluded by later pieces.
  Leave all empty cells at index zero.
- The manifest records 357 sprite entries, including 74 without a
  source. Each of the other 283 points to a sheet. For the 181 slots
  with preloaded art the link describes the **first piece**. Offsets
  count tiles from the start of the VRAM bank. Sprite descriptors can
  reference several pieces and may be selected dynamically.
  `record` and `piece` locate each populated slot within
  `sprite_records`, including pointers into a shared descriptor. The
  `objects`, `banks`, `buttons` and `frigate` entries give additional uses.
- The 27 raw terrain grids under `terrain/` are 32×32 or 64×64
  **tile IDs**. The scenario selectors use 24 distinct grids. The
  original files retain grids 9, 18 and 26 even though none of those
  selectors uses them. These are preserved game data, separate from the
  pictures in `tiles/`.

## Reproducible builds

| Command | Output |
|---|---|
| `make assets` | Regenerates a manifest, raw parts, PNG sheets, decoded maps and the local catalog under `build/assets/` |
| `make pack-assets` | Rebuilds `build/db4a-stock.bin` and `build/db4a-assets.bin` from the parts. Only the latter takes optional overrides |
| `make preview-art ART=art` | Reassembles the data image and writes a separate catalog under `build/art-preview/` |
| `make build-assets` | Verifies and compiles against the reconstructed stock image, with no dependency on the original file after extraction |
| `make play-assets ART=art` | Builds and runs the linked SDL frontend with overrides |
| `make port-assets` | Builds standalone headless and SDL binaries from parts and a verified PC list, leaving out the generated 68000 functions and Z80 decoder |
| `make play-port ART=art` | Launches the [standalone port](sound-driver.md) with optional custom artwork |
| `make check-assets` | Exercises unchanged and edited data against the supplied ROM, actual screen loads and headless boots |
| `make check-unit-bars` | Compares default frames, overlay pixels, RAM and saves with a stock replay at 320×224 and 400×224 |
| `make check-asset-build` | Builds without code parts, launches an isolated binary and compares four screenshot and RAM pairs and six saves against the reference |
| `make check-asset-reads` | Records first readers and visit counts by byte in `build/cartridge-reads.csv` and groups them in `build/cartridge-parts.csv` |

To keep the extracted source across clean builds, set `ASSET_DIR`
to the same local directory outside `build/` on extraction and on later
builds. A missing manifest triggers extraction. The original ROM is
needed again in that case. The normal compiler dependencies still apply.
Pillow is a build dependency. The executable uses no Python runtime.

The manifest partitions all 1,048,576 bytes into consecutive parts with
offset, size, type and SHA-256. The exact rebuild checks each part and
the whole image. The standalone build checks its data independently.
The [index reader](../tools/rom_code.py) verifies the 12,442 entry
addresses. Keep the extracted parts and generated C local.

## What the loader establishes

[The reader](../tools/rom_assets.py) uses the same tables as the C code.

| Source | Contents | Evidence |
|---|---|---|
| `build/codemap.json` | 209 consecutive code spans totaling 142,530 bytes, plus 39 signed offset tables | [Code partition](../tools/rom_code.py) and [selector tests](../tests/check_indirect.py) |
| `$0002C4`, `$00294E` | Z80 clear program and driver image | [Driver map](sound-driver.md) |
| `$0018CE`, `$0018D6`, `$001D2A`, `$001DA4` | Startup patterns, color cycle, map and initial colors | [Startup](../src/boot.c) and [64 palette uploads after reset](../tests/test_screen_assets.c) |
| `$02DCAC`, `$02DCF8` | Eight driver data ranges preserved verbatim | Table addresses passed to `$1624`. Ends at the next pointer or TEAM callback table are storage boundaries only |
| `$016C0E`, `$016C2C`, `$016C4A` | 104 callback pointers across UNIT, TEAM and BUILD | [Registered table bounds](../tools/emc.py) |
| `$087D74` | 111 consecutive campaign messages and three subarray pointers | [Campaign text lookup](../src/campaign_text.c) and NUL boundaries |
| `$087F3C`, `$087FD4`, `$08811C` | Menu labels, campaign entries and selectors | [Options](../src/options.c), [campaign resume](../src/campaign_resume.c) and [data tables](../tools/game_data.py) |
| `$06C752`, `$06CE4E`, `$06CE66`, `$06CEF2` | House, movement, team order and action records with 31 names | [Scenario reader](../src/scenario.c) and [action lookup](../src/action_names.c) |
| `$06C806`, `$06CC26`, `$06CCAA`, `$06CFA4`, `$06D0A4` | 33 footprints, 15 terrain classes and 256 signed displacement pairs | [Map updates](../src/map_update.c), [terrain](../src/map_legacy.c) and [positions](../src/position.c) |
| `$024B8A` | Ten territory zoom sequences, 21 records each | [Animation](../src/territory_motion.c) uses 17 per region. [Sampler checks](../tests/test_territory_draw.c) cover all 210 |
| `$052C2C` | Four EMC scripts, six text files and 27 binary scenarios | [Directory search](../src/resource.c), [scenario cursor](../src/scenario.c), end markers and script round trips |
| `$0C7C18` | 15 scene records, ten shared pattern banks, plane maps, palette sources and an extra strip | [Scene loader](../src/screen_assets.c) and [pattern queue](../src/unpack.c) |
| `$0C4FF2` and `$0C5DAA` | Four maps per result animation, including the initial frames | Window updates at `$0C7DEC` and `$0C7E22` |
| `$005818` | 360 signed terrain selectors | [Ground and overlay lookup](../src/unit_tiles.c) and [cell comparisons](../tests/test_screen_assets.c) |
| `$001164`, `$009584` | Eight position offsets and eight sprite palette selectors | [Sprite emission](../src/sprite_emit.c) and [sprite selection](../src/sprite.c) |
| `$064096`, `$0641E6`, `$06C660` | 24 harvesting descriptors, 24 pointers and eight body octants | [Harvester assembly](../tools/mission_art.py) and [2,304 selector checks](../tests/test_tutorial.c) |
| `$016B86` | Five mission resource names and alignment | [Mission initialization](../src/mission_start.c) |
| `$060E84` | 357 source and descriptor pairs. 39 use direct DMA with known dimensions | [Sprite upload](../src/sprite.c) and both size tables at `$0094EC` and `$00960C` |
| `$00A488`, `$00A6F4` | 36 mission banks and four frigate frames | [Paired transfers](../src/scenario_map.c), [unit sprite selection](../src/unit_sprite.c), [extractor](../tools/mission_art.py) |
| `$0067C6`, `$0098DC`, `$009942` | Cursor halves and two 384-byte HUD slots | [Cursor](../src/cursor_sprite.c), [DMA](../src/dma.c), [HUD](../src/hud_sprite.c) |
| `$01B276` | 27 terrain grid pointers with size flags | Scenario record `$0153`, reader `$016540` and loader `$01B1D4` |
| `$04ADE8`, `$06A9B4`, `$0C80A2` | 360 cells of 4×4 tiles, 64 tile sequences and 24 effect sequences | [Battlefield tables](../tools/battlefield.py) and guest checks of 129 construction frames |
| `$0416DA`, `$04190E` | Nine tutorial scenes, 17 delta streams and six command sequences | [Frame decoder](../tools/tutorial_art.py) and [319 plane uploads](../tests/test_tutorial.c) |
| `$013872`, `$017F2A` | Six tutorial overlay frames and 45 title selection sprites | [Sprite and VRAM comparisons](../tests/test_tutorial.c) |
| `$00690C`, `$008634`, `$042CFA`, `$049FBC`, `$04A514` | Gameplay pattern cycle, footprint icons, caption font, menu cursor and buttons | [Interface reader](../tools/interface_art.py) and guest DMA |
| `$0A2E78`, `$026C58` | Score patterns, three backdrops and two overlay maps | Score and [screen tests](../tests/test_screen_assets.c) |
| `$0257E8`, `$025930`, `$095F64` | Campaign sprites, portrait streams, territory and shadow pieces | [Campaign reader](../tools/campaign_art.py) and [loader tests](../tests/test_briefing.c) |
| `$08829C`, `$08F1C8` | Shared preview records with an embedded palette and 12×7 tile rectangle | [Construction and Starport loaders](../src/catalog.c), [picture importer](../tools/catalog_art.py) |
| `$001ED6`, `$04F6C0`, `$0506C2`, `$009DD8` | Diagnostic font, shared strip, ending typeface and result tiles | Boot, post-campaign and screen routines |

[LCW decoding](../tools/lcw.py) uses little-endian lengths inside the
big-endian cartridge. The terminator determines decoded size. The transfer
count determines how much scratch RAM reaches VRAM. Four final pattern
chunks are short and reuse bytes from the previous chunk. The animated
result maps decode 4,096 bytes and upload 3,584. The PNGs contain only
the actual source patterns. Plane previews show the transfer result.
An isolated load starts with empty VRAM and CRAM. The preview also
applies selected later palette changes. Live HUD, sprites and camera
motion require running the game.

The Infantry card transfers 2,920 bytes after decoding 1,920. The
Refinery card transfers 2,700 after decoding 2,720. The preview uses
zero for prior VRAM contents. Tests compare isolated loads through both
menu entry points, including the tile attributes and palette. An edited
picture with new indices uploads 85 patterns, including a blank tile.

The builder preserves the original compressed bytes for unchanged data.
Changed streams that fit are re-encoded in place. If necessary, an
even-aligned stream is appended and its known descriptor updated. The
builder updates the header length and checksum. The ending typeface,
choice graphics and campaign marker have hard-coded addresses and must
fit. Larger images are limited to
2 MiB. Changed compression and image length can alter cycle counts
and the time spent in the startup checksum. Stock parity checks apply
to an unchanged rebuild.

## Further extraction

The [read audit](../tests/check_asset_reads.py) runs the first 15,000
frames of the Atreides recording in a separate cartridge-backed audit binary. It
counts cartridge reads through the memory bus, excluding the initial
checksum at `$00293C`. It does not count instruction fetches or prove a
range unused on other routes. Of 264,585 distinct bytes read, 1,633
are still unclassified. Five overlap mapped 68000 instructions.

[Mission initialization](../src/mission_start.c) passes the name
`MESSAGE` at `$016B9B` to `$0126C8`. The fixed 14-byte copy reads
through `$016BA8`, including the first five bytes of the following
routine. The filename ends before those bytes. The linked build supplies these five bytes
from the extracted scratch data. A 105,000-frame run through the next
mission and retry also reached `$009D74`. It mirrors 32 bytes from
`$00A438` into palette RAM at `$FFE314`. Both result panels use this
same range. Those 37 bytes overlap original instructions and are
retained solely as data.

The manifest contains 1,810 parts. The 11,617 bytes under `retained/`
are the complement of the current partition. Some named parts also have
unknown fields or padding. In particular, the 224,224 bytes between
driver data pointers remain opaque. File size cannot establish how much
art is left. Next trace the remaining references, expand whole-picture
editing to shared patterns and separate runtime data from cartridge
addresses. Original code and data remain necessary for an exact rebuild.
