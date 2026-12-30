# db4a - native rebuild of the Mega Drive "Dune: The Battle for Arrakis"
#
# Analysis targets regenerate everything under build/ from the base ROM.
# Nothing in build/ is tracked in git; it is all reproducible from `make`.

ROM     := roms/Dune-The-Battle-for-Arrakis_Genesis_EN/Dune - The Battle for Arrakis (E).bin
ROM_SHA := 133cc86b43afe133fc9c9142b448340c17fa668e
ASSET_DIR ?= build/assets
ART ?=

CFLAGS  := -O1 -Wall -Wextra -Iinclude

.PHONY: check-margins all verify-rom analyse test check-operands check-cpu check-z80 check-skipintro recomp run dist play record replay playthrough compare-screen vectors clean
## all - build the standalone port and run the unit tests (the default target)
##       `make clean && make` must leave a playable build behind, which is
##       v1 acceptance criterion 8; running only the tests did not.
all: port test

## verify-rom - confirm the base ROM is the known-good dump
## sha1sum is GNU; macOS ships shasum instead. Both accept the same
## "<sha>  <path>" line on stdin, so only the program name differs.
SHA1C := $(shell command -v sha1sum >/dev/null 2>&1 && echo sha1sum || echo "shasum -a 1")

verify-rom:
	@echo "$(ROM_SHA)  $(ROM)" | $(SHA1C) -c -

## assets - extract the local cartridge. Keep original work outside build/.
.PHONY: assets pack-assets build-assets play-assets preview-art check-assets check-asset-build
assets: verify-rom build/codemap.json
	python3 tools/assets.py extract "$(ROM)" "$(ASSET_DIR)"

## pack-assets - assemble from parts alone after the initial extraction
pack-assets:
	@test -f "$(ASSET_DIR)/manifest.json" || $(MAKE) assets
	python3 tools/assets.py build "$(ASSET_DIR)" build/db4a-stock.bin
	python3 tools/assets.py build "$(ASSET_DIR)" build/db4a-assets.bin $(if $(ART),--art "$(ART)",)

## build-assets - compile against stock and use custom art only at runtime
build-assets: pack-assets
	$(MAKE) ROM=build/db4a-stock.bin verify-rom build/db4a build/db4a-sdl

play-assets: play-port

preview-art:
	@test -f "$(ASSET_DIR)/manifest.json" || $(MAKE) assets
	python3 tools/assets.py build "$(ASSET_DIR)" build/db4a-assets.bin $(if $(ART),--art "$(ART)",) --preview build/art-preview

check-assets: verify-rom build/test_unit build/db4a build/db4a-port build/native_index.c
	python3 tests/check_assets.py "$(ROM)"

## check-asset-build - boot clean copies of both builds using only the parts
check-asset-build:
	@test -f "$(ASSET_DIR)/manifest.json" || $(MAKE) assets
	python3 tests/check_asset_build.py "$(ASSET_DIR)"

## analyse - regenerate build/codemap.json from the ROM
analyse: verify-rom
	@mkdir -p build
	python3 tools/trace.py "$(ROM)"

## check-cpu - run the recompiler against the SingleStepTests m68000 vectors
##             (needs ref/m68k-tests; see docs/verification.md)
VECDIR ?= ref/m68k-tests/v1
VECN   ?= 250
check-cpu: build/test_vec
	./build/test_vec

build/test_vec.c: tests/gen_vector_test.py tools/m68ktest.py tools/semantics.py tools/ea.py
	@test -d $(VECDIR) || { echo "missing $(VECDIR) -- see docs/verification.md"; exit 1; }
	python3 tests/gen_vector_test.py $@ $(VECDIR) $(VECN)

build/test_vec: build/test_vec.c include/m68k.h
	$(CC) $(CFLAGS) $< -o $@

## check-z80 - run the Z80 core against the CP/M exerciser suite
##             (needs ref/z80-tests; see docs/verification.md)
Z80ROMS ?= ref/z80-tests/roms
check-z80: build/z80_zex
	./build/z80_zex $(Z80ROMS)/prelim.com 200

build/z80_zex: tests/z80_zex.c build/z80.o build/z80_clock.o include/z80.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(filter-out %.h,$^) -o $@

.PHONY: check-driver driver-map
driver-map: verify-rom
	python3 tools/driver_map.py "$(ROM)"

build/test_driver: tests/test_driver.c build/sound_driver.o build/z80.o build/z80_clock.o src/sound_driver.h include/z80.h
	$(CC) $(CFLAGS) -Isrc $(filter-out %.h,$^) -o $@

check-driver: driver-map build/test_driver build/db4a build/db4a-port
	./build/test_driver build/driver/sites.csv "$(ROM)"
	python3 tests/check_driver.py "$(ROM)"

## record - play the game and save your inputs to a file
##          usage: make record REC=data/recordings/slab.txt
##                 make record REC=... WIDE=400   (record in widescreen)
REC ?= data/recordings/session.txt
record: build/db4a-port-sdl
	@mkdir -p $(dir $(REC))
	DB4A_RECORD=$(REC) $(if $(WIDE),DB4A_WIDE=$(WIDE),) ./build/db4a-port-sdl

## replay - replay a recording headlessly, capturing screenshots
##          usage: make replay REC=data/recordings/slab.txt SHOTS=6000,9000
SHOTS ?=
replay: build/db4a-port
	DB4A_REPLAY=$(REC) DB4A_SHOTS=$(SHOTS) DB4A_PPM=build/replay \
	    $(if $(WIDE),DB4A_WIDE=$(WIDE),) ./build/db4a-port

## playthrough - drive the game through a scripted route, capturing each screen
##               usage: make playthrough SCENARIO=house
SCENARIO ?= house
playthrough: build/db4a-port
	python3 tests/playthrough.py $(SCENARIO)

## compare-screen - capture one scripted moment from db4a and the reference,
##                  then diff them.  usage: make compare-screen SCENARIO=houseselect FRAME=2800
SCENARIO ?= house
FRAME    ?= 2800
compare-screen: build/db4a build/refhost
	./tools/compare_screen.sh $(SCENARIO) $(FRAME)

build/refhost: tools/refhost.c
	@test -d ref/gpgx || { echo "missing ref/gpgx -- see docs/verification.md"; exit 1; }
	$(CC) -O2 -Wall -I ref/gpgx/libretro/libretro-common/include $< -o $@ -ldl

## check-operands - assert every operand in the corpus parses (needs analyse)
check-operands: build/codemap.json
	python3 tests/check_operands.py

build/codemap.json: tools/trace.py tools/jumptab.py tools/decomp_data.py data/seeds.txt data/rea-static.tsv
	$(MAKE) analyse

## recomp - regenerate src/gen/blocks.c from the code map and compile it
recomp: build/blocks.o

src/gen/blocks.c: build/codemap.json tools/recomp.py tools/semantics.py tools/ea.py
	python3 tools/recomp.py --rom "$(ROM)"

build/blocks.o: src/gen/blocks.c include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Wno-unused-parameter -c $< -o $@

build/native_bus.o: src/native_bus.c src/native_bus.h include/hal.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/hal_stub.o: src/hal_stub.c include/hal.h include/m68k.h include/vdp.h src/native_bus.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

## run - run the linked game headlessly
run: build/db4a-port
	./build/db4a-port 200000

UNIT_OBJS := build/unit.o build/unit_random.o build/unit_select.o build/unit_candidates.o \
             build/unit_score.o build/unit_scan.o build/unit_targets.o build/unit_attack.o \
             build/unit_move.o build/unit_tiles.o build/unit_geometry.o build/unit_origin.o \
             build/unit_activity.o build/unit_destination.o build/unit_links.o build/handles.o \
             build/building.o build/sight.o build/team.o build/unit_orders.o build/unit_approach.o \
             build/unit_effects.o build/unit_transport.o build/unit_placement.o build/unit_delivery.o \
             build/building_loss.o build/unit_pickup.o build/unit_support.o build/unit_deploy.o \
             build/building_combat.o build/division.o build/terrain.o build/memory.o \
             build/position.o build/unit_step.o build/map_update.o build/path.o build/visibility.o \
             build/unit_control.o build/landscape.o build/spice_search.o build/projectile.o build/unit_pool.o \
             build/sprite.o build/unit_sprite.o build/animation.o build/sprite_list.o build/transfer.o \
             build/sprite_emit.o build/sound_bus.o build/sound.o build/map_draw.o build/alerts.o build/blast.o \
             build/building_damage.o build/unit_damage.o build/cursor_sprite.o build/building_economy.o \
             build/building_remove.o build/radar.o build/unit_entry.o build/impact.o \
             build/selection.o build/building_site.o build/building_pool.o build/upgrade.o build/wall.o \
             build/production_choices.o build/production.o build/building_create.o build/building_place.o \
             build/unit_motion.o build/unit_advance.o build/unit_tick.o build/unpack.o build/dma.o \
             build/vblank.o build/building_sprite.o build/factory_check.o build/building_update.o \
             build/ai_orders.o build/map_point.o build/palace.o build/building_tick.o \
             build/screen_effects.o build/map_scroll.o build/frame_input.o build/cursor_pan.o \
             build/team_tick.o build/reinforcement.o build/house_tick.o build/mission_input.o \
             build/player_orders.o build/hud_sprite.o build/hud_status.o build/order_feedback.o \
             build/building_menu.o build/mission_command.o build/format_io.o build/format_text.o \
             build/credits.o build/resource.o build/video_setup.o build/palette.o build/mission_start.o \
             build/mission_result.o build/mission_loop.o build/boot.o build/screen_assets.o \
             build/result_screen.o build/territory_draw.o build/territory_motion.o build/briefing.o \
             build/territory_enter.o build/portrait.o build/dialogue.o build/campaign_text.o \
             build/house_picker.o build/mission_exit.o build/scenario_map.o build/scenario_roster.o \
             build/scenario.o build/scenario_enter.o build/campaign_end.o build/catalog_sprites.o \
             build/catalog_detail.o build/catalog.o build/catalog_input.o build/mission_stats.o \
             build/title_video.o build/title_menu.o build/title.o build/tutorial_sprite.o \
             build/tutorial.o build/starport.o build/starport_order.o build/options_cursor.o \
             build/options_dialog.o build/campaign_resume.o build/options.o build/script_queries.o \
             build/video_fragments.o build/static_services.o build/video_transform.o \
             build/map_legacy.o build/choice_panel.o build/action_names.o
COMMON_OBJS := build/blocks.o build/hal_stub.o build/native_bus.o build/hal_vdp.o build/hal_input.o \
               build/cursor.o build/script.o build/config.o build/splash.o build/psg.o build/ym2612.o \
               build/savestate.o build/battle.o build/skirmish.o build/mouse.o build/buildmenu.o build/menus.o build/probe.o \
               build/skipintro.o build/hal_z80.o build/z80.o build/z80_clock.o build/sound_driver.o \
               build/render.o build/widescreen.o build/mapview.o \
               build/objects.o build/dispatch.o build/system.o build/invariant.o build/inputlog.o \
               build/script_vm.o $(UNIT_OBJS)

build/db4a: $(COMMON_OBJS) build/main.o
	$(CC) $^ -o $@ -lm

.PHONY: check-codemap check-decomp-routes check-script-routes check-emc
check-codemap: verify-rom src/gen/blocks.c
	python3 tests/check_codemap.py

build/decomp-audit: $(filter-out build/dispatch.o,$(COMMON_OBJS)) build/main.o src/dispatch.c tests/decomp_audit.c
	$(CC) $(CFLAGS) -DDB4A_AUDIT $^ -o $@ -lm

# Link the PC index alone. No generated 68000 implementation or fallback.
build/native_index.c: build/codemap.json tools/recomp.py tools/semantics.py
	python3 tools/recomp.py --index-only

build/native-audit: $(filter-out build/blocks.o build/dispatch.o,$(COMMON_OBJS)) build/main.o \
                    build/native_index.c src/dispatch.c tests/decomp_audit.c
	$(CC) $(CFLAGS) -DDB4A_AUDIT -DDB4A_NATIVE_ONLY $^ -o $@ -lm

# Both processors run in C without generated 68000 bodies or the Z80 decoder.
PORT_INDEX ?= build/native_index.o
PORT_OBJS := $(filter-out build/blocks.o build/dispatch.o build/z80.o build/sound_driver.o,$(COMMON_OBJS)) \
             build/port_driver.o $(PORT_INDEX)
build/native_index.o build/asset_index.o: build/%.o: build/%.c
	$(CC) $(CFLAGS) -c $< -o $@

build/port_driver.o: src/sound_driver.c src/sound_driver.h $(wildcard src/driver/*.h) include/z80.h
	@mkdir -p build
	$(CC) $(CFLAGS) -DDB4A_DRIVER_ONLY -c $< -o $@

build/port_dispatch.o: src/dispatch.c include/m68k.h include/native.h include/probe.h
	@mkdir -p build
	$(CC) $(CFLAGS) -DDB4A_NATIVE_ONLY -c $< -o $@

# Native executables contain named resources and the checked PC index.
# Regenerate on every request so deleting an override also takes effect.
# The generator preserves the timestamp when nothing changed.
.PHONY: force-linked-assets
force-linked-assets:
	@test -f "$(ASSET_DIR)/manifest.json" || $(MAKE) assets

build/menu_art.c: force-linked-assets
	python3 tools/menu_art.py "$(ASSET_DIR)" $(if $(ART),--art "$(ART)",)

build/menu_art.o: build/menu_art.c include/menu_art.h
	$(CC) $(CFLAGS) -c $< -o $@

build/linked_assets.c: force-linked-assets
	python3 tools/link_assets.py "$(ASSET_DIR)" $(if $(ART),--art "$(ART)",)

build/linked_assets.o: build/linked_assets.c include/game_data.h
	$(CC) $(CFLAGS) -c $< -o $@

LINKED_MODULES := hal_stub system boot main sdl_main game_data
LINKED_CORE := $(filter-out build/hal_stub.o build/system.o build/boot.o $(PORT_INDEX),$(PORT_OBJS)) \
               build/linked_hal_stub.o build/linked_system.o build/linked_boot.o \
               build/linked_game_data.o build/linked_assets.o

build/settings.o: src/settings.c include/settings.h include/menu_mouse.h include/cursor.h include/menu_art.h include/render.h include/config.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(shell pkg-config --cflags sdl2) -c $< -o $@

build/skirmish_menu.o: src/skirmish_menu.c include/menu_mouse.h include/menu_art.h include/settings.h include/skirmish.h include/m68k.h include/inputlog.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(shell pkg-config --cflags sdl2) -c $< -o $@

build/save_menu.o: src/save_menu.c include/menus.h include/save_menu.h include/savestate.h include/menu_art.h include/menu_mouse.h include/config.h include/settings.h src/unit_fields.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(shell pkg-config --cflags sdl2) -c $< -o $@

build/menu_mouse.o: src/menu_mouse.c include/menu_mouse.h include/menus.h include/settings.h include/battle.h include/inputlog.h include/render.h include/menu_art.h include/battle_mouse.h include/m68k.h src/unit_fields.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(shell pkg-config --cflags sdl2) -c $< -o $@

build/battle_mouse.o: src/battle_mouse.c include/battle_mouse.h include/battle.h include/inputlog.h include/render.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(shell pkg-config --cflags sdl2) -c $< -o $@

.PHONY: check-settings
check-settings: build/test_settings build/db4a-port
	python3 tests/check_settings.py $<
	python3 tests/check_large_view.py

build/test_settings: tests/test_settings.c build/settings.o build/menu_art.o build/config.o
	$(CC) $(CFLAGS) $(shell pkg-config --cflags sdl2) $(filter %.c %.o,$^) -o $@ $(shell pkg-config --libs sdl2) -lm

build/linked_sdl_main.o build/linked_main.o build/main.o: include/render.h
build/linked_sdl_main.o build/sdl_main.o build/test_settings: include/frame_clock.h include/hal.h include/psg.h
build/linked_sdl_main.o build/sdl_main.o: include/save_menu.h include/savestate.h include/settings.h include/input.h include/battle_mouse.h include/menu_mouse.h
build/linked_sdl_main.o: CFLAGS += $(shell pkg-config --cflags sdl2)
$(addprefix build/linked_,$(addsuffix .o,$(LINKED_MODULES))): build/linked_%.o: src/%.c include/game_data.h \
        include/hal.h include/system.h include/m68k.h src/native_step.h src/unit_internal.h src/unit_fields.h
	@mkdir -p build
	$(CC) $(CFLAGS) -DDB4A_LINKED -c $< -o $@

build/linked_dispatch.o: src/dispatch.c include/m68k.h include/native.h include/probe.h
	@mkdir -p build
	$(CC) $(CFLAGS) -DDB4A_LINKED -DDB4A_NATIVE_ONLY -c $< -o $@

build/port-audit: $(LINKED_CORE) build/linked_main.o src/dispatch.c tests/decomp_audit.c
	$(CC) $(CFLAGS) -DDB4A_AUDIT -DDB4A_LINKED -DDB4A_NATIVE_ONLY $^ -o $@ -lm

build/db4a-port: $(LINKED_CORE) build/linked_dispatch.o build/linked_main.o
	$(CC) $^ -o $@ -lm

# Relink a temporary artwork fixture without replacing the user's game.
.PHONY: link-art-fixture
link-art-fixture: $(filter-out build/linked_assets.o,$(LINKED_CORE)) build/linked_dispatch.o build/linked_main.o
	$(CC) $(CFLAGS) $^ "$(FIXTURE)/assets.c" -o "$(FIXTURE)/game" -lm

SDL_UI := build/skirmish_menu.o build/settings.o build/menu_art.o build/menu_mouse.o build/save_menu.o build/battle_mouse.o

.PHONY: check-save-menu
check-save-menu: build/test_save_menu
	python3 tests/check_save_menu.py $<

build/test_save_menu: tests/test_save_menu.c $(SDL_UI) $(LINKED_CORE) build/linked_dispatch.o
	$(CC) $(CFLAGS) -DDB4A_LINKED $(shell pkg-config --cflags sdl2) $^ -o $@ $(shell pkg-config --libs sdl2) -lm

build/db4a-port-sdl: $(SDL_UI) $(LINKED_CORE) build/linked_dispatch.o build/linked_sdl_main.o
	$(CC) $^ -o $@ $(shell pkg-config --libs sdl2) -lm

.PHONY: port port-assets play-port
port port-assets: build/db4a-port build/db4a-port-sdl

# Count data reads through the shared cartridge bus in a standalone run.
build/asset-audit: $(filter-out build/hal_stub.o,$(PORT_OBJS)) build/port_dispatch.o build/main.o src/hal_stub.c tests/asset_reads.c
	$(CC) $(CFLAGS) -DDB4A_ASSET_AUDIT $^ -o $@ -lm

.PHONY: check-asset-reads
check-asset-reads: pack-assets
	python3 tools/assets.py index "$(ASSET_DIR)"
	$(MAKE) PORT_INDEX=build/asset_index.o build/asset-audit
	python3 tests/check_asset_reads.py "$(ASSET_DIR)"

play-port: build/db4a-port-sdl
	$(if $(WIDE),DB4A_WIDE=$(WIDE),) ./build/db4a-port-sdl

## check-native-only - replay without linking the generated 68000 functions
.PHONY: check-native-only
check-native-only: verify-rom build/native-audit
	python3 tests/decomp_routes.py "$(ROM)" --native-only
	python3 tests/check_emc.py "$(ROM)" build/native-routes

check-decomp-routes: check-codemap build/decomp-audit
	python3 tests/decomp_routes.py "$(ROM)"
	python3 tests/check_emc.py "$(ROM)" build/routes

check-script-routes: check-codemap build/decomp-audit check-unit
	python3 tests/decomp_routes.py "$(ROM)" --scripts
	python3 tests/check_emc.py "$(ROM)" build/script-routes

## check-decomp-report - verify the migration reports and the main loop's update schedule
.PHONY: check-decomp-report check-indirect
check-indirect: check-codemap check-unit check-script-vm
	python3 tests/check_indirect.py "$(ROM)"

check-decomp-report: check-script-routes check-indirect
	python3 tests/check_decomp_report.py build/script-routes "$(ROM)"

## check-decomp-recordings - compare stock and native runs across all recorded inputs
.PHONY: check-decomp-recordings check-decomp-shadow
check-decomp-recordings check-decomp-shadow: check-codemap build/decomp-audit check-unit check-script-vm
check-decomp-recordings:
	python3 tests/replay_corpus.py "$(ROM)"

## check-decomp-shadow - add per-block CPU, RAM and device checks for every recording
check-decomp-shadow:
	python3 tests/replay_corpus.py "$(ROM)" --shadow

## check-native-recordings - compare the separate native-only binary with stock
.PHONY: check-native-recordings
check-native-recordings: build/native-audit build/decomp-audit check-unit check-script-vm
	python3 tests/replay_corpus.py "$(ROM)" --native-only

## check-native-state - exchange mid-mission states between both audit builds
.PHONY: check-native-state
check-native-state: verify-rom build/native-audit build/decomp-audit
	python3 tests/check_native_state.py "$(ROM)"

## check-retry - win the first mission, lose the second, then play its retry
.PHONY: check-retry
check-retry: verify-rom build/decomp-audit build/port-audit
	python3 tests/check_retry.py "$(ROM)"

## check-port - compare the standalone build against both reference processors
.PHONY: check-port check-driver-routes check-port-recordings check-port-state
check-port: check-driver check-driver-routes check-port-recordings check-port-state port

check-driver-routes: driver-map build/native-audit build/port-audit
	python3 tests/decomp_routes.py "$(ROM)" --native-only --driver check
	python3 tests/decomp_routes.py "$(ROM)" --native-only --driver native
	python3 tests/check_driver.py "$(ROM)" --routes

check-port-recordings: build/port-audit build/decomp-audit check-unit check-script-vm
	python3 tests/replay_corpus.py "$(ROM)" --port

check-port-state: verify-rom build/port-audit build/decomp-audit
	python3 tests/check_native_state.py "$(ROM)" --port

check-emc: verify-rom
	python3 tools/emc.py "$(ROM)"
	python3 tests/check_emc.py "$(ROM)"

## explore - resume mid-mission and play live
##           usage: make explore              (from frame 6000, defaults)
##                  make explore WIDE=320     (the cartridge's own view)
##                  make explore STATE=<file>
STATE ?= data/states/mission1-f6000.state
WIDE  ?=
explore: build/db4a-port-sdl
	@test -f "$(STATE)" || $(MAKE) --no-print-directory $(STATE)
	DB4A_LOAD="$(STATE)" $(if $(WIDE),DB4A_WIDE=$(WIDE),) ./build/db4a-port-sdl

## the state itself is reproducible from the recorded playthrough
data/states/mission1-f6000.state: build/db4a-port data/recordings/level1atredis.txt
	@mkdir -p data/states
	DB4A_REPLAY=data/recordings/level1atredis.txt \
	    DB4A_SAVE_AT="6000:$@" ./build/db4a-port 6010 >/dev/null

## dist - package the linked executable, launchers and
##        settings in one folder.  DIST=-t also writes a .tar.gz
##        usage: make dist   /   make dist DIST=-t
DIST ?=
dist:
	./tools/package.sh $(DIST)

## play - build and run the interactive SDL build
##        usage: make play          (mouse control and wheel zoom)
##               make play WIDE=320 (the cartridge's own view)
play: play-port

.PHONY: play-reference
play-reference: build/db4a-sdl
	$(if $(WIDE),DB4A_WIDE=$(WIDE),) ./build/db4a-sdl "$(ROM)"

build/db4a-sdl: $(SDL_UI) $(COMMON_OBJS) build/sdl_main.o
	$(CC) $^ -o $@ $(shell pkg-config --libs sdl2) -lm

build/sdl_main.o: src/sdl_main.c include/render.h include/input.h include/hal.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(shell pkg-config --cflags sdl2) -c $< -o $@

build/mission_command.o build/mission_input.o build/mission_exit.o build/savestate.o build/inputlog.o build/linked_sdl_main.o build/sdl_main.o: include/battle.h
build/options.o build/mission_command.o: include/skirmish.h
build/skirmish.o: src/skirmish.c include/skirmish.h include/menus.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/title.o build/boot.o build/linked_boot.o build/scenario.o build/scenario_enter.o build/mission_start.o build/mission_loop.o build/mission_result.o build/mission_stats.o build/savestate.o build/save_menu.o build/inputlog.o build/menu_mouse.o build/sdl_main.o build/linked_sdl_main.o: include/skirmish.h

build/unit_pool.o build/scenario.o: include/battle.h
build/battle.o: src/battle.c include/battle.h include/buildmenu.h include/mouse.h include/m68k.h include/cursor.h include/render.h src/unit_fields.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/inputlog.o: src/inputlog.c include/inputlog.h include/input.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/invariant.o: src/invariant.c include/invariant.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/system.o: src/system.c include/system.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/z80.o: src/z80.c src/z80_exec.h include/z80.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/z80_clock.o: src/z80_clock.c include/z80.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/sound_driver.o: src/sound_driver.c src/sound_driver.h $(wildcard src/driver/*.h) include/z80.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/hal_z80.o: src/hal_z80.c src/sound_driver.h include/z80.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/test_z80_timing: tests/test_z80_timing.c src/z80.c src/z80_clock.c src/z80_exec.h include/z80.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc $(filter %.c,$^) -o $@

build/test_ym: tests/test_ym.c src/ym2612.c include/ym2612.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Iinclude $(filter %.c,$^) -o $@ -lm   # .c only: a .h in $^ makes clang try to precompile it

build/test_psg: tests/test_psg.c src/psg.c include/psg.h
	@mkdir -p build
	$(CC) $(CFLAGS) -Iinclude $(filter %.c,$^) -o $@ -lm   # .c only: a .h in $^ makes clang try to precompile it

build/ym2612.o: src/ym2612.c include/ym2612.h include/psg.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/savestate.o: src/savestate.c include/savestate.h include/input.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/splash.o: src/splash.c src/pixel_font.h include/splash.h include/render.h include/config.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/config.o: src/config.c include/config.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/script.o: src/script.c src/native_step.h include/script.h include/m68k.h include/native.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/script_vm.o: src/script_vm.c src/native_step.h include/script.h include/m68k.h include/hal.h include/native.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

$(UNIT_OBJS): build/%.o: src/%.c src/native_step.h src/unit_internal.h src/unit_fields.h include/unit.h include/native.h include/hal.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/cursor.o: src/cursor.c include/unit.h include/script.h include/native.h include/m68k.h include/cursor.h include/render.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/mouse.o: src/mouse.c include/mouse.h include/input.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/linked_main.o build/main.o build/sdl_main.o build/linked_sdl_main.o build/inputlog.o \
build/title.o build/house_picker.o build/briefing.o build/options.o build/options_dialog.o \
build/campaign_resume.o build/catalog_input.o build/starport_order.o build/buildmenu.o: include/menus.h
build/catalog_input.o build/starport_order.o: include/buildmenu.h
build/buildmenu.o: src/buildmenu.c include/buildmenu.h src/unit_internal.h src/native_step.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/menus.o: src/menus.c include/menus.h include/buildmenu.h include/config.h include/native.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/probe.o: src/probe.c include/probe.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/skipintro.o: src/skipintro.c include/skipintro.h include/probe.h include/config.h include/system.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/psg.o: src/psg.c include/psg.h include/hal.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/hal_input.o: src/hal_input.c include/input.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/hal_vdp.o: src/hal_vdp.c include/vdp.h include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/objects.o: src/objects.c include/objects.h include/vdp.h src/unit_fields.h
	$(CC) $(CFLAGS) -c $< -o $@

build/mapview.o: src/mapview.c include/mapview.h include/mouse.h include/render.h include/vdp.h
	$(CC) $(CFLAGS) -c $< -o $@

build/widescreen.o: src/widescreen.c include/widescreen.h include/render.h include/vdp.h
	$(CC) $(CFLAGS) -c $< -o $@

build/render.o: src/render.c include/render.h include/mapview.h include/mouse.h include/vdp.h include/objects.h include/config.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/dispatch.o: src/dispatch.c src/native_bus.h include/m68k.h include/hal.h include/probe.h include/native.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/main.o: src/main.c include/m68k.h include/hal.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

## vectors - print the 68000 exception vector table
vectors: verify-rom
	python3 tools/vectors.py "$(ROM)"

## check-mouse - mouse steering must not hold the d-pad outside gameplay
check-mouse: build/db4a
	./tests/mouse.sh

.PHONY: check-battle
build/test_selection: tests/test_selection.c $(SDL_UI) $(LINKED_CORE) build/linked_dispatch.o
	$(CC) $(CFLAGS) -Isrc -DDB4A_LINKED $(shell pkg-config --cflags sdl2) $^ -o $@ $(shell pkg-config --libs sdl2) -lm

## check-battle - selection HUD, groups and orders in a recorded mission
check-battle: build/db4a-port build/test_selection
	SDL_VIDEODRIVER=dummy ./build/test_selection
	python3 tests/check_battle.py

## check-state - save a state mid-run, resume from it, and require the same frame
check-state: build/db4a
	./tests/savestate.sh

## check-native - native C overrides must match the cartridge code they replace
build/test_native: $(filter-out build/dispatch.o,$(COMMON_OBJS)) src/dispatch.c tests/test_native.c
	$(CC) $(CFLAGS) -Dnative_lookup=test_lookup $^ -o $@ -lm

build/test_script_vm: $(COMMON_OBJS) tests/test_script_vm.c tests/fixture_edges.h include/script.h include/unit.h
	$(CC) $(CFLAGS) $(filter-out %.h,$^) -o $@ -lm

build/test_unit: $(COMMON_OBJS) tests/test_unit.c tests/test_unit_actions.c tests/test_unit_search.c \
                 tests/test_unit_activity.c tests/test_building.c tests/test_team.c tests/test_unit_orders.c \
                 tests/test_unit_services.c tests/test_world.c tests/test_control.c tests/test_animation.c \
                 tests/test_sprite_list.c tests/test_video.c tests/test_blast.c tests/test_radar.c \
                 tests/test_entry.c tests/test_reinforcement.c tests/test_house_tick.c \
                 tests/test_site.c tests/test_production.c tests/test_construction.c tests/test_motion.c \
                 tests/test_unit_tick.c tests/test_unpack.c tests/test_dma.c tests/test_building_sprite.c \
                 tests/test_building_update.c tests/test_special.c tests/test_building_tick.c \
                 tests/test_scroll.c tests/test_frame_input.c tests/test_team_tick.c \
                 tests/test_mission_input.c tests/test_player_orders.c tests/test_hud_sprite.c \
                 tests/test_hud_status.c tests/test_order_feedback.c tests/test_building_menu.c \
                 tests/test_mission_command.c tests/test_format_io.c tests/test_format_text.c \
                 tests/test_credits.c tests/test_resource.c tests/test_video_setup.c \
                 tests/test_mission_start.c tests/test_mission_loop.c tests/test_boot.c \
                 tests/test_screen_assets.c tests/test_territory_draw.c tests/test_briefing.c \
                 tests/test_portrait.c tests/test_house_picker.c tests/test_mission_exit.c \
                 tests/test_scenario_map.c tests/test_scenario_roster.c tests/test_scenario.c \
                 tests/test_catalog.c tests/test_mission_stats.c tests/test_title.c tests/test_tutorial.c \
                 tests/test_options.c tests/test_script_queries.c tests/test_video_fragments.c \
                 tests/test_static_services.c tests/test_static_video.c tests/test_action_names.c \
                 tests/unit_fixture.h tests/fixture_edges.h include/script.h include/vdp.h include/input.h include/objects.h include/render.h
	$(CC) $(CFLAGS) -Isrc $(filter-out %.h,$^) -o $@ -lm

.PHONY: check-native check-script-vm check-unit
## check-campaign - exercise both result sequences after loading each scenario
.PHONY: check-campaign
check-campaign: verify-rom build/test_unit
	@DB4A_NATIVE=check ./build/test_unit "$(ROM)" --campaign 2>build/test_campaign.log || \
	    { head -30 build/test_campaign.log; exit 1; }

check-unit: verify-rom build/test_unit
	@DB4A_NATIVE=check DB4A_TEST_EDGES=build/test_unit.edges ./build/test_unit "$(ROM)" 2>build/test_unit.log || \
	    { head -30 build/test_unit.log; exit 1; }

check-script-vm: verify-rom build/test_script_vm
	@python3 tests/check_emc.py "$(ROM)" --vectors build/script-calls.txt
	@DB4A_NATIVE=check DB4A_TEST_EDGES=build/test_script_vm.edges ./build/test_script_vm "$(ROM)" build/script-calls.txt 2>build/test_script_vm.log || \
	    { head -30 build/test_script_vm.log; exit 1; }

check-native: build/db4a build/test_native check-script-vm check-unit
	./tests/native.sh

# Opt-in trials for the one-block routines in docs/decompilation-plan.md.
# The trial binary has its own dispatch object. No candidate enters a game build.
.PHONY: decomp-packet check-decomp-pilot
decomp-packet: verify-rom src/gen/blocks.c
	@python3 tests/decomp_pilot.py packet "$(PC)"

check-decomp-pilot: verify-rom build/db4a
	@python3 tests/decomp_pilot.py check "$(PC)" "$(ROM)" $(CC) $(CFLAGS) \
	    $(filter-out build/dispatch.o,$(COMMON_OBJS)) build/main.o

.PHONY: check-skirmish
## check-skirmish - play every map and house pairing, resume, restart and finish
check-skirmish: build/db4a-port
	python3 tests/check_skirmish.py

## check-menu - hover and direct clicks in the build console and other game menus
check-menu: build/db4a build/db4a-port
	./tests/buildmenu.sh
	python3 tests/check_menu_pointer.py

## check-objects - our reading of the object list reproduces the sprite table
check-objects: build/db4a
	./tests/objects.sh

.PHONY: check-unit-bars
check-unit-bars: verify-rom build/db4a build/db4a-port
	python3 tests/check_unit_bars.py "$(ROM)"

## check-map - the map renderer agrees with the tilemap the cartridge drew
check-map: build/db4a
	./tests/mapfidelity.sh

## check-res - the cartridge's own picture survives every view size
check-res: build/db4a
	./tests/resolutions.sh

## check-mission - the recorded mission-1 playthrough is unchanged at any size
check-mission: build/db4a
	./tests/mission_wide.sh

## check-cursor - the cursor can reach the map drawn in the widened strip
check-cursor: build/db4a
	./tests/cursorfield.sh

## check-margins - the widened view's margin fills from the map, in every direction
check-margins: build/db4a
	./tests/margins.sh

## check-menus - pointing at a house shield or a mentat answer selects it
check-menus: build/db4a
	./tests/menus.sh

## check-jump - the picture must not move when a menu or console opens
check-jump: build/db4a
	./tests/nojump.sh

## check-houses - all three houses must select and load their mission
check-houses: build/db4a
	./tests/houses.sh

## check-skipintro - Start must land on the title menu, having really run the frames
check-skipintro: build/db4a
	./tests/skipintro.sh

## test - build and run all unit tests
test: build/test_flags build/test_ea build/test_sem build/test_psg build/test_ym build/test_z80_timing build/test_config
	./build/test_flags
	./build/test_ea
	./build/test_sem
	./build/test_psg
	./build/test_ym
	./build/test_z80_timing
	./build/test_config

build/test_config: tests/test_config.c src/config.c include/config.h
	@mkdir -p build
	$(CC) $(CFLAGS) tests/test_config.c src/config.c -o $@

build/test_flags: tests/test_flags.c include/m68k.h
	@mkdir -p build
	$(CC) $(CFLAGS) $< -o $@

build/test_ea.c: tests/gen_ea_test.py tools/ea.py
	@mkdir -p build
	python3 tests/gen_ea_test.py $@

build/test_ea: build/test_ea.c include/m68k.h
	$(CC) $(CFLAGS) $< -o $@

build/test_sem.c: tests/gen_sem_test.py tools/semantics.py tools/ea.py
	@mkdir -p build
	python3 tests/gen_sem_test.py $@

build/test_sem: build/test_sem.c include/m68k.h
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -rf build

## keytest - standalone SDL keyboard probe: what does SDL see for a given key?
keytest: build/keytest
	./build/keytest

build/keytest: tools/keytest.c
	cc -O1 -Wall -Wextra -o $@ $< $(shell sdl2-config --cflags --libs)
