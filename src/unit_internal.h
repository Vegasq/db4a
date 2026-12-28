#ifndef DB4A_UNIT_INTERNAL_H
#define DB4A_UNIT_INTERNAL_H

#include "unit.h"
#include "native_step.h"
#include "unit_fields.h"
#include "hal.h"
#include <stdlib.h>

native_fn handle_lookup(uint32_t pc);
native_fn static_services_lookup(uint32_t pc);
native_fn action_names_lookup(uint32_t pc);
native_fn video_transform_lookup(uint32_t pc);
native_fn map_legacy_lookup(uint32_t pc);
native_fn choice_panel_lookup(uint32_t pc);
native_fn geometry_lookup(uint32_t pc);
native_fn origin_lookup(uint32_t pc);
native_fn target_lookup(uint32_t pc);
native_fn tile_lookup(uint32_t pc);
native_fn attack_lookup(uint32_t pc);
native_fn movement_lookup(uint32_t pc);
native_fn unit_random_lookup(uint32_t pc);
native_fn select_lookup(uint32_t pc);
native_fn candidate_lookup(uint32_t pc);
native_fn score_lookup(uint32_t pc);
native_fn scan_lookup(uint32_t pc);
native_fn activity_lookup(uint32_t pc);
native_fn destination_lookup(uint32_t pc);
native_fn link_lookup(uint32_t pc);
native_fn building_lookup(uint32_t pc);
native_fn building_combat_lookup(uint32_t pc);
native_fn building_loss_lookup(uint32_t pc);
native_fn sight_lookup(uint32_t pc);
native_fn team_lookup(uint32_t pc);
native_fn orders_lookup(uint32_t pc);
native_fn approach_lookup(uint32_t pc);
native_fn effects_lookup(uint32_t pc);
native_fn transport_lookup(uint32_t pc);
native_fn placement_lookup(uint32_t pc);
native_fn delivery_lookup(uint32_t pc);
native_fn pickup_lookup(uint32_t pc);
native_fn support_lookup(uint32_t pc);
native_fn deploy_lookup(uint32_t pc);
native_fn division_lookup(uint32_t pc);
native_fn terrain_lookup(uint32_t pc);
native_fn memory_lookup(uint32_t pc);
native_fn position_lookup(uint32_t pc);
native_fn step_lookup(uint32_t pc);
native_fn motion_lookup(uint32_t pc);
native_fn advance_lookup(uint32_t pc);
native_fn unit_tick_lookup(uint32_t pc);
native_fn map_update_lookup(uint32_t pc);
native_fn path_lookup(uint32_t pc);
native_fn visibility_lookup(uint32_t pc);
native_fn control_lookup(uint32_t pc);
native_fn landscape_lookup(uint32_t pc);
native_fn spice_search_lookup(uint32_t pc);
native_fn projectile_lookup(uint32_t pc);
native_fn pool_lookup(uint32_t pc);
native_fn sprite_lookup(uint32_t pc);
native_fn unit_sprite_lookup(uint32_t pc);
native_fn animation_lookup(uint32_t pc);
native_fn sprite_list_lookup(uint32_t pc);
native_fn unpack_lookup(uint32_t pc);
native_fn dma_lookup(uint32_t pc);
native_fn vblank_lookup(uint32_t pc);
native_fn building_sprite_lookup(uint32_t pc);
native_fn factory_check_lookup(uint32_t pc);
native_fn building_update_lookup(uint32_t pc);
native_fn ai_orders_lookup(uint32_t pc);
native_fn map_point_lookup(uint32_t pc);
native_fn palace_lookup(uint32_t pc);
native_fn building_tick_lookup(uint32_t pc);
native_fn screen_effects_lookup(uint32_t pc);
native_fn map_scroll_lookup(uint32_t pc);
native_fn frame_input_lookup(uint32_t pc);
native_fn cursor_pan_lookup(uint32_t pc);
native_fn team_tick_lookup(uint32_t pc);
native_fn reinforcement_lookup(uint32_t pc);
native_fn house_tick_lookup(uint32_t pc);
native_fn mission_input_lookup(uint32_t pc);
native_fn player_orders_lookup(uint32_t pc);
native_fn hud_sprite_lookup(uint32_t pc);
native_fn hud_status_lookup(uint32_t pc);
native_fn order_feedback_lookup(uint32_t pc);
native_fn building_menu_lookup(uint32_t pc);
native_fn mission_command_lookup(uint32_t pc);
native_fn format_io_lookup(uint32_t pc);
native_fn format_text_lookup(uint32_t pc);
native_fn credits_lookup(uint32_t pc);
native_fn resource_lookup(uint32_t pc);
native_fn video_setup_lookup(uint32_t pc);
native_fn palette_lookup(uint32_t pc);
native_fn mission_start_lookup(uint32_t pc);
native_fn mission_result_lookup(uint32_t pc);
native_fn mission_loop_lookup(uint32_t pc);
native_fn boot_lookup(uint32_t pc);
native_fn screen_assets_lookup(uint32_t pc);
native_fn result_screen_lookup(uint32_t pc);
native_fn territory_draw_lookup(uint32_t pc);
native_fn territory_motion_lookup(uint32_t pc);
native_fn briefing_lookup(uint32_t pc);
native_fn territory_enter_lookup(uint32_t pc);
native_fn portrait_lookup(uint32_t pc);
native_fn dialogue_lookup(uint32_t pc);
native_fn campaign_text_lookup(uint32_t pc);
native_fn house_picker_lookup(uint32_t pc);
native_fn mission_exit_lookup(uint32_t pc);
native_fn scenario_map_lookup(uint32_t pc);
native_fn scenario_roster_lookup(uint32_t pc);
native_fn scenario_lookup(uint32_t pc);
native_fn scenario_enter_lookup(uint32_t pc);
native_fn campaign_end_lookup(uint32_t pc);
native_fn catalog_sprites_lookup(uint32_t pc);
native_fn catalog_detail_lookup(uint32_t pc);
native_fn catalog_lookup(uint32_t pc);
native_fn catalog_input_lookup(uint32_t pc);
native_fn catalog_modal_lookup(uint32_t pc);
native_fn mission_stats_lookup(uint32_t pc);
native_fn title_video_lookup(uint32_t pc);
native_fn title_menu_lookup(uint32_t pc);
native_fn title_lookup(uint32_t pc);
native_fn tutorial_sprite_lookup(uint32_t pc);
native_fn tutorial_lookup(uint32_t pc);
native_fn starport_lookup(uint32_t pc);
native_fn starport_order_lookup(uint32_t pc);
native_fn options_cursor_lookup(uint32_t pc);
native_fn options_dialog_lookup(uint32_t pc);
native_fn campaign_resume_lookup(uint32_t pc);
native_fn options_lookup(uint32_t pc);
native_fn script_queries_lookup(uint32_t pc);
native_fn video_fragments_lookup(uint32_t pc);
native_fn transfer_lookup(uint32_t pc);
native_fn map_draw_lookup(uint32_t pc);
native_fn sound_bus_lookup(uint32_t pc);
native_fn sound_lookup(uint32_t pc);
native_fn alerts_lookup(uint32_t pc);
native_fn building_damage_lookup(uint32_t pc);
native_fn unit_damage_lookup(uint32_t pc);
native_fn building_economy_lookup(uint32_t pc);
native_fn building_remove_lookup(uint32_t pc);
native_fn radar_lookup(uint32_t pc);
native_fn entry_lookup(uint32_t pc);
native_fn impact_lookup(uint32_t pc);
native_fn selection_lookup(uint32_t pc);
native_fn site_lookup(uint32_t pc);
native_fn building_pool_lookup(uint32_t pc);
native_fn upgrade_lookup(uint32_t pc);
native_fn wall_lookup(uint32_t pc);
native_fn choices_lookup(uint32_t pc);
native_fn production_lookup(uint32_t pc);
native_fn building_create_lookup(uint32_t pc);
native_fn building_place_lookup(uint32_t pc);
native_fn cursor_sprite_lookup(uint32_t pc);
native_fn blast_lookup(uint32_t pc);
native_fn sprite_emit_lookup(uint32_t pc);

static inline uint16_t target_value(uint32_t type) {
    return add16(m68k_read16(type + 0x2e), m68k_read16(type + 0x30));
}

/* Write the argument already reserved at (SP). Unlike push_word and
 * push_long, these leave A7 where it is. */
static inline void slot_word(uint16_t value) {
    m68k_write16(CPU.a[7], value);
    flags_logic16(value);
}

static inline void slot_long(uint32_t value) {
    m68k_write32(CPU.a[7], value);
    flags_logic32(value);
}

/* The inlined tile calculation leaves X in D2 and the packed index
 * in a long register, with the flags of the final ADD.W. */
static inline uint16_t position_tile(uint32_t position) {
    CPU.d[2] = (position >> 8) & 255;
    return add16((position >> 24) * 64, CPU.d[2]);
}

static inline void compare_kind(uint16_t ref, unsigned kind) {
    CPU.d[2] = 14;
    CPU.d[0] = asr32(ref & TILE_TAG, 14);
    cmp32(CPU.d[0], kind);
}

static inline uint32_t type_record(uint32_t unit) {
    word(0, lsl16(sx8(m68k_read8(unit + OBJECT_TYPE)), 2));
    return m68k_read32(UNIT_TYPES + sx16(CPU.d[0]));
}

static inline uint32_t building_type(uint32_t building) {
    word(0, lsl16(sx8(m68k_read8(building + OBJECT_TYPE)), 2));
    return m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
}

/* MOVEQ #0, MOVE.W, BTST. BTST replaces only the zero flag. */
static inline void test_word_bit(uint32_t addr, unsigned mask) {
    CPU.d[0] = m68k_read16(addr);
    flags_logic16(CPU.d[0]);
    CPU.z = !(CPU.d[0] & mask);
}

/* TOP is a signed byte. ADD.W used to index the VM stack also sets X. */
static inline uint16_t unit_argument(uint32_t context) {
    uint16_t top = (uint16_t)sx8(m68k_read8(context + 11));
    uint32_t offset = sx16(add16(top, top));
    word(0, offset);
    return m68k_read16(context + 22 + offset);
}

#endif
