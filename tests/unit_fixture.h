#ifndef DB4A_TEST_UNIT_FIXTURE_H
#define DB4A_TEST_UNIT_FIXTURE_H

#include "hal.h"
#include "m68k.h"
#include "unit.h"
#include "unit_fields.h"
#include <assert.h>
#include <stdio.h>

/* Keep the test stack, context and type record below the map at FF7D9C. */
enum { HOUSE_BASE = 0xff6b00, CTX = 0xff7100, INFO = 0xff7200, SP = 0xff7800, BACK = 0x1234 };
extern uint32_t self, other, building;
extern unsigned last_sound;
extern bool scripted_route;
extern bool capture_damage;
void prepare(void);
uint32_t run(uint32_t pc);
uint16_t callback(uint32_t pc, uint16_t value);
uint32_t words(uint32_t pc, uint16_t a, uint16_t b);
uint32_t action_callee(uint32_t pc);
void action_tests(void);
uint32_t unit_test_step(uint32_t pc);
void search_tests(void);
void activity_tests(void);
void building_tests(void);
uint32_t turret_callee(uint32_t pc);
void team_tests(void);
void order_tests(void);
void service_tests(void);
void world_tests(void);
void control_tests(void);
void animation_tests(void);
void init_sprites(void);
void sprite_list_tests(void);
void video_tests(void);
void blast_tests(void);
void radar_tests(void);
void entry_tests(void);
void site_tests(void);
void production_tests(void);
void construction_tests(void);
void motion_tests(void);
void unit_tick_tests(void);
void video_fragments_tests(void);
void static_services_tests(void);
void action_names_tests(void);
void static_video_tests(void);
void script_queries_tests(void);
void options_tests(void);
void tutorial_tests(void);
void tutorial_snapshots(void);
void interface_snapshots(void);
void title_tests(void);
void mission_stats_tests(void);
void catalog_tests(void);
void scenario_tests(void);
void campaign_tests(void);
void scenario_roster_tests(void);
void scenario_map_tests(void);
void mission_exit_tests(void);
void house_picker_tests(void);
void portrait_tests(void);
void briefing_tests(void);
void territory_draw_tests(void);
void screen_assets_tests(void);
void scene_snapshots(void);
void startup_snapshots(void);
void zoom_snapshots(void);
void campaign_snapshots(void);
void mission_snapshots(void);
void card_snapshots(void);
void battlefield_snapshots(void);
void score_snapshots(void);
void boot_tests(void);
void mission_loop_tests(void);
void mission_start_tests(void);
void video_setup_tests(void);
void script_resource_tests(void);
void credits_tests(void);
void format_text_tests(void);
void format_io_tests(void);
void mission_command_tests(void);
void building_menu_tests(void);
void order_feedback_tests(void);
void hud_status_tests(void);
void hud_sprite_tests(void);
void player_orders_tests(void);
void mission_input_tests(void);
void house_tick_tests(void);
void reinforcement_tests(void);
void team_tick_tests(void);
void frame_input_tests(void);
void scroll_tests(void);
void building_tick_tests(void);
void special_tests(void);
void building_update_tests(void);
void building_sprite_tests(void);
void dma_tests(void);
void vblank(uint32_t back);
uint32_t run_with_frames(uint32_t pc);
uint32_t run_frame_stack(uint32_t pc, uint32_t sp);
void unpack_tests(void);
uint32_t damage_callee(uint32_t pc);
uint32_t world_callee(uint32_t pc);

static inline uint16_t tile_ref(uint16_t tile) {
    return TILE_TAG | ((tile & 0xfc0) << 2) | ((tile & 63) << 1) | 0x81;
}

static inline void occupy(uint16_t tile, uint8_t kind, uint8_t number) {
    uint32_t cell = m68k_read32(TILE_MAP) + 4 * tile;
    m68k_write8(cell + 2, kind);
    m68k_write8(cell + 3, number);
}

#endif
