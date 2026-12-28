/* EMC UNIT callbacks. Each step ends at a cartridge block boundary. A
 * nested call leaves the guest return address on the 68000 stack, so the
 * callee can run as a native implementation or as reference code. */
#include "unit_internal.h"

static uint32_t current_unit(void) { return m68k_read32(CURRENT_UNIT); }
static uint32_t unit_type(void) { return m68k_read32(UNIT_TYPE_INFO); }

static void test_type_turret(void) {
    CPU.a[0] = unit_type();
    test_word_bit(CPU.a[0] + TYPE_FLAGS, TURRET_FLAG);
}

static uint32_t query_word(unsigned field, unsigned cycles) {
    CPU.a[0] = current_unit();
    move_word(3, m68k_read16(CPU.a[0] + field));
    return resume(cycles, 0x45262);
}

static uint32_t query_byte(unsigned field, bool sign_extend) {
    CPU.a[0] = current_unit();
    uint8_t value = m68k_read8(CPU.a[0] + field);
    if (sign_extend) {
        move_word(3, sx8(value));
    } else {
        word(3, value);
        flags_logic8(value);
    }
    return resume(46, 0x45262);
}

/* Subtract the two unsigned bytes as words. The script expects absolute
 * difference, so a goal of 255 and a current direction of 0 gives 255. */
static uint32_t direction_delta(bool turret) {
    uint32_t unit = current_unit();
    CPU.a[turret ? 0 : 1] = unit;
    uint32_t goal = unit + (turret ? TURRET_GOAL : BODY_GOAL);
    uint16_t desired = m68k_read8(goal);
    uint16_t actual = m68k_read8(goal + 1);
    word(0, actual);
    word(3, sub16(desired, actual));
    uint32_t done = turret ? 0x451f0 : 0x4520c;
    return resume(66, CPU.n ? done - 2 : done);
}

/* UNIT[0], $04500C. D3 accumulates the result. D0 is also visible to the
 * caller, including its high half on a final MOVE.W. */
static uint32_t unit_query(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x4500c:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        CPU.d[3] = 0;
        result(sx16(unit_argument(CPU.a[2])));
        return resume(116, CPU.n ? 0x45262 : 0x4502a);
    case 0x4502a:
        cmp32(CPU.d[0], 19);
        return resume(32, cond_gt() ? 0x45262 : 0x45034);
    case 0x45034: {
        const uint32_t table = 0x4503e;
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(table + CPU.d[0]));
        return resume(40, table + sx16(CPU.d[0]));
    }

    case 0x450ac:  /* 0: current / maximum hit points in 8.8 fixed point */
        m68k_write16(CPU.a[7], m68k_read16(current_unit() + HIT_POINTS));
        CPU.a[0] = unit_type();
        push_word(m68k_read16(CPU.a[0] + MAX_HIT_POINTS));
        return call(102, 0x199f6, 0x450c6);
    case 0x450cc: { /* 1: move target, provided the handle is valid */
        CPU.a[0] = current_unit();
        uint16_t target = m68k_read16(CPU.a[0] + MOVE_TARGET);
        m68k_write16(CPU.a[7], target);
        flags_logic16(target);
        return call(64, 0x2e2fa, 0x450dc);
    }
    case 0x450dc:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x450ee : 0x450e0);
    case 0x450e0: return query_word(MOVE_TARGET, 42);
    case 0x450ee:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(18, 0x45262);
    case 0x450f4:  /* 2: weapon range in 8.8 fixed point */
        CPU.a[0] = unit_type();
        word(3, lsl16(m68k_read16(CPU.a[0] + RANGE), 8));
        return resume(56, 0x45262);
    case 0x45114: return query_word(OBJECT_ID, 38);     /* 3 */
    case 0x45142: return query_byte(BODY_DIRECTION, false); /* 4 */
    case 0x45152: return query_word(ATTACK_TARGET, 42); /* 5 */
    case 0x45160:  /* 6: refresh a missing origin, or refresh type 16 */
        CPU.a[0] = current_unit();
        flags_logic16(m68k_read16(CPU.a[0] + ORIGIN));
        return resume(42, CPU.z ? 0x45174 : 0x4516c);
    case 0x4516c:
        cmp8(m68k_read8(CPU.a[0] + OBJECT_TYPE), 16);
        return resume(30, CPU.z ? 0x45174 : 0x45180);
    case 0x45174: {
        uint32_t unit = current_unit();
        m68k_write32(CPU.a[7], unit);
        flags_logic32(unit);
        return call(56, 0x48dae, 0x45180);
    }
    case 0x45180: return query_word(ORIGIN, 42);
    case 0x4518e: return query_byte(OBJECT_TYPE, true);  /* 7 */
    case 0x4519e:  /* 8: make a unit handle */
        m68k_write16(CPU.a[7], 1);
        CPU.a[0] = current_unit();
        push_word(m68k_read16(CPU.a[0] + OBJECT_ID));
        return call(74, 0x2e17c, 0x451b0);
    case 0x450c6: case 0x451b0:
        CPU.a[7] += 2;
        return resume(26, 0x45260);
    case 0x451b6: return query_byte(REQUESTED_SPEED, false); /* 9 */
    case 0x451f4: return direction_delta(false);         /* 10 */
    case 0x45210:  /* 11: has a destination */
        CPU.a[0] = current_unit();
        flags_logic32(m68k_read32(CPU.a[0] + DESTINATION));
        return resume(46, CPU.z ? 0x4521c : 0x45220);
    case 0x45224:  /* 12: ready to fire */
        CPU.a[0] = current_unit();
        flags_logic8(m68k_read8(CPU.a[0] + FIRE_DELAY));
        return resume(42, CPU.z ? 0x45230 : 0x45234);
    case 0x45238:  /* 13: raw bit value, either 0 or 4 */
        CPU.a[0] = unit_type();
        move_word(3, m68k_read16(CPU.a[0] + 0x38) & 4);
        return resume(54, 0x45262);
    case 0x45104: return query_byte(HOUSE, true);        /* 14 */
    case 0x45248:  /* 15 */
        CPU.a[0] = current_unit();
        CPU.d[0] = m68k_read16(CPU.a[0] + OBJECT_FLAGS);
        flags_logic16(CPU.d[0]);
        CPU.z = !(CPU.d[0] & 0x200);
        return resume(58, CPU.z ? 0x4525a : 0x4525e);
    case 0x45120:  /* 16: direction, falling back to the body */
        test_type_turret();
        return resume(58, CPU.z ? 0x45142 : 0x45132);
    case 0x45132: return query_byte(TURRET_DIRECTION, false);
    case 0x451c6:  /* 17: direction difference, same fallback */
        test_type_turret();
        return resume(58, CPU.z ? 0x451f4 : 0x451d8);
    case 0x451d8: return direction_delta(true);
    case 0x451ee: case 0x4520a:
        word(3, sub16(0, CPU.d[3]));
        return resume(4, pc + 2);
    case 0x451f0: case 0x4520c:
        move_word(0, CPU.d[3]);
        return resume(14, 0x45260);
    case 0x4508e:  /* 18: has a turret */
        test_type_turret();
        return resume(58, CPU.z ? 0x450a0 : 0x450a6);
    case 0x45066: { /* 19: visibility bit for the current house */
        CPU.a[0] = current_unit();
        uint32_t mask = lsl32(1, m68k_read16(PLAYER_HOUSE) & 63);
        CPU.d[2] = m68k_read8(CPU.a[0] + VISIBILITY);
        result(mask & CPU.d[2]);
        return resume(102, CPU.z ? 0x45082 : 0x45088);
    }
    case 0x45082: case 0x450a0: case 0x4521c: case 0x45234: case 0x4525a:
        result(0);
        return resume(18, 0x45260);
    case 0x45088: case 0x450a6: case 0x45220: case 0x45230: case 0x4525e:
        result(1);
        return resume(pc == 0x4525e ? 8 : 18, 0x45260);
    case 0x45260:
        move_word(3, CPU.d[0]);
        return resume(4, 0x45262);
    case 0x45262:
        move_word(0, CPU.d[3]);
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(64);
    default: abort();
    }
}

/* $0199F6. Scale the numerator by 256, then halve both operands,
 * rounding upward, until DIVU fits. The denominator wraps as a word
 * before shifting. A zero denominator yields the saturated value. */
static uint32_t fixed_ratio(void) {
    switch (m68k_cur_block) {
    case 0x199f6:
        word(1, m68k_read16(CPU.a[7] + 4));
        CPU.d[0] = lsl32(m68k_read16(CPU.a[7] + 6), 8);
        CPU.a[0] = 0xffff;
        return resume(60, 0x19a08);
    case 0x19a08:
        cmp32(CPU.a[0], CPU.d[0]);
        return resume(16, cond_ge() ? 0x19a16 : 0x19a0c);
    case 0x19a0c:
        CPU.d[0] = (CPU.d[0] + 1) >> 1;
        word(1, lsr16(CPU.d[1] + 1, 1));
        return resume(64, 0x19a08);
    case 0x19a16:
        flags_logic16(CPU.d[1]);
        return resume(14, CPU.z ? 0x19a1a : 0x19a1e);
    case 0x19a1a:
        result(CPU.a[0]);
        return return_to_caller(20);
    case 0x19a1e: {
        uint16_t denominator = CPU.d[1];
        if (!denominator) m68k_div_by_zero();
        else CPU.d[0] /= denominator;
        CPU.d[1] = CPU.a[0];
        result(CPU.d[0] & CPU.d[1]);
        return return_to_caller(168);
    }
    default: abort();
    }
}

/* UNIT[61]. Keep waiting while moving or turning. If a target exists,
 * compute its bearing and start turning the turret or the whole unit. */
static uint32_t face_target(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x44c78:
        save(CPU.a[2]);
        save(CPU.d[5]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[2] = current_unit();
        CPU.a[0] = unit_type();
        cmp16(m68k_read16(CPU.a[0] + 0x3e), 4);
        return resume(114, CPU.z ? 0x44c9c : 0x44c90);
    case 0x44c90:
        flags_logic32(m68k_read32(CPU.a[2] + DESTINATION));
        return resume(26, CPU.z ? 0x44c9c : 0x44c96);
    case 0x44c96: case 0x44cbe: case 0x44cd0:
        result(1);
        return resume(18, 0x44d28);
    case 0x44c9c:
        test_type_turret();
        return resume(58, CPU.z ? 0x44cae : 0x44cb2);
    case 0x44cae: case 0x44cb2:
        result(pc == 0x44cb2);
        return resume(pc == 0x44cb2 ? 8 : 18, 0x44cb4);
    case 0x44cb4:
        move_word(4, CPU.d[0]);
        return resume(14, CPU.z ? 0x44cca : 0x44cb8);
    case 0x44cb8: case 0x44cca:
        flags_logic8(m68k_read8(CPU.a[2] + (pc == 0x44cb8 ? TURRET_TURN : BODY_TURN)));
        return resume(22, pc + (CPU.z ? 10 : 6));
    case 0x44cc2: case 0x44cd4:
        word(5, m68k_read8(CPU.a[2] + (pc == 0x44cc2 ? TURRET_DIRECTION : BODY_DIRECTION)));
        flags_logic8(CPU.d[5]);
        return resume(pc == 0x44cc2 ? 26 : 16, 0x44cda);
    case 0x44cda:
        word(3, m68k_read16(CPU.a[2] + ATTACK_TARGET));
        push_word(CPU.d[3]);
        return call(50, 0x2e2fa, 0x44ce6);
    case 0x44ce6:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x44cec : 0x44cf0);
    case 0x44cec: case 0x44d26:
        result(0);
        return resume(pc == 0x44cec ? 18 : 8, 0x44d28);
    case 0x44cf0:
        push_word(CPU.d[3]);
        return call(38, 0x2e256, 0x44cf8);
    case 0x44cf8:
        CPU.a[7] += 2;
        push_long(CPU.d[0]);
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(84, 0x115f4, 0x44d06);
    case 0x44d06:
        CPU.a[7] += 8;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], CPU.d[5]);
        return resume(34, CPU.z ? 0x44d26 : 0x44d0e);
    case 0x44d0e:
        push_word(CPU.d[4]);
        push_word(0);
        push_word(CPU.d[3]);
        push_long(CPU.a[2]);
        return call(76, 0x47e1c, 0x44d1e);
    case 0x44d1e:
        CPU.a[7] += 10;
        result(1);
        return resume(34, 0x44d28);
    case 0x44d28:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.d[5] = restore();
        CPU.a[2] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* Select the ROM page first to limit the search. The module still
 * checks its own ranges, and dispatch has checked the block boundary. */
native_fn unit_lookup(uint32_t pc) {
    switch (pc >> 12) {
    case 0x02: return boot_lookup(pc);
    case 0x1f:
        if ((pc >= 0x1fc48 && pc <= 0x1fe10) || (pc >= 0x1fe5e && pc <= 0x1ff5c))
            return choice_panel_lookup(pc);
        if (pc == 0x1ffe8 || pc == 0x1fffc) return video_fragments_lookup(pc);
        if (pc >= 0x1ff62 && pc <= 0x1ffe2) return title_video_lookup(pc);
        if (pc == 0x1fe14) return campaign_end_lookup(pc);
        if (pc >= 0x1f340 && pc <= 0x1f61c) return campaign_text_lookup(pc);
        if (pc >= 0x1f9d6 && pc <= 0x1fc40) return dialogue_lookup(pc);
        return portrait_lookup(pc);
    case 0x25:
        if (pc >= 0x2568c && pc <= 0x256a8) return static_services_lookup(pc);
        if (pc >= 0x2596c && pc != 0x25f24 && pc != 0x25f44) return briefing_lookup(pc);
        return territory_motion_lookup(pc);
    case 0x26:
        if (pc >= 0x26c64) return mission_stats_lookup(pc);
        if (pc >= 0x264f4 && pc <= 0x2690a) return scenario_enter_lookup(pc);
        if (pc >= 0x2694e && pc <= 0x26b7e) return mission_exit_lookup(pc);
        if (pc >= 0x26b86 && pc <= 0x26c46) return house_picker_lookup(pc);
        if (pc >= 0x26108 && pc < 0x264b8) return territory_enter_lookup(pc);
        return briefing_lookup(pc);
    case 0xc7: return screen_assets_lookup(pc);
    case 0x01:
        if (pc == 0x1082 || pc == 0x13ce || pc == 0x13dc || pc == 0x13ee)
            return static_services_lookup(pc);
        if ((pc >= 0x17a4 && pc <= 0x17ee) || pc >= 0x1864) return boot_lookup(pc);
        if (pc >= 0x17f4 && pc <= 0x1856) return vblank_lookup(pc);
        if (pc >= 0x14b0) return sound_bus_lookup(pc);
        if (pc >= 0x1088 && pc <= 0x12f0) return sprite_emit_lookup(pc);
        return sprite_list_lookup(pc);
    case 0x00: case 0x04:
        if (pc == 0x4300 || pc == 0x47ca || pc == 0x4c4a || pc == 0x4c4e ||
            pc == 0x4c52 || pc == 0x4cb6 || pc == 0x4cba) return static_services_lookup(pc);
        if ((pc >= 0x788 && pc <= 0x7cc) || (pc >= 0xa3c && pc <= 0xa4e) ||
            (pc >= 0xab0 && pc <= 0xc06) || pc == 0xe84) return video_transform_lookup(pc);
        if ((pc >= 0x45c && pc <= 0x478) || (pc >= 0x4c0 && pc <= 0x4e4) ||
            (pc >= 0x7e0 && pc <= 0x828) || (pc >= 0xf94 && pc <= 0xf9a) ||
            pc == 0x438a || pc == 0x43e6 || (pc >= 0x4628 && pc <= 0x4660) ||
            (pc >= 0x472a && pc <= 0x4748) || pc == 0x49c4 ||
            (pc >= 0x4a04 && pc <= 0x4a1e) || pc == 0x4a62 ||
            (pc >= 0x4ab4 && pc <= 0x4aca) || (pc >= 0x4e06 && pc <= 0x4e22))
            return static_services_lookup(pc);
        if ((pc >= 0x4ef2 && pc <= 0x4f14) || pc == 0x4ff2) return video_fragments_lookup(pc);
        if (pc >= 0x4208 && pc <= 0x42fa) return title_video_lookup(pc);
        if (pc >= 0x4ad2 && pc <= 0x4b18) return scenario_map_lookup(pc);
        if (pc >= 0x4808 && pc <= 0x49bc) return house_picker_lookup(pc);
        if (pc <= 0x2fa || (pc >= 0xd54 && pc <= 0xe3c) || (pc >= 0x41dc && pc <= 0x4204)) return boot_lookup(pc);
        if ((pc >= 0x57a && pc <= 0x782) || (pc >= 0xa8a && pc <= 0xa9a)) return palette_lookup(pc);
        if ((pc >= 0x41c && pc <= 0x574) || (pc >= 0xf56 && pc <= 0xf76) || pc == 0xfa2 ||
            (pc >= 0x4304 && pc <= 0x4352) || pc == 0x4372 || (pc >= 0x439a && pc <= 0x43ce) ||
            (pc >= 0x43f2 && pc <= 0x43f6) || (pc >= 0x442e && pc <= 0x44f8) ||
            (pc >= 0x45de && pc <= 0x4612) || (pc >= 0x4716 && pc <= 0x4764) ||
            pc == 0x4792 || pc == 0x49be || (pc >= 0x4a20 && pc <= 0x4a2c))
            return video_setup_lookup(pc);
        if ((pc >= 0x46a4 && pc <= 0x4712) || (pc >= 0x4a30 && pc <= 0x4aae))
            return resource_lookup(pc);
        if ((pc >= 0x47d8 && pc <= 0x47f0) || pc == 0x4a00) return format_io_lookup(pc);
        if ((pc >= 0x4590 && pc <= 0x45c8) || pc == 0x4b24) return order_feedback_lookup(pc);
        if ((pc >= 0x4664 && pc <= 0x469c) || (pc >= 0x4c88 && pc <= 0x4e28))
            return mission_input_lookup(pc);
        if (pc >= 0x4500 && pc <= 0x4572) return dma_lookup(pc);
        if ((pc >= 0xec0 && pc <= 0xf52) || pc == 0xf78) return vblank_lookup(pc);
        if (pc >= 0x82e && pc <= 0xa20) return dma_lookup(pc);
        if (pc == 0x7d2 || (pc >= 0xc32 && pc <= 0xd4e)) return unpack_lookup(pc);
        if ((pc >= 0x43fa && pc <= 0x4428) || pc == 0x47a6 || pc == 0x47ae)
            return motion_lookup(pc);
        if (pc == 0x49d0 || pc == 0x49e8) return selection_lookup(pc);
        if (pc >= 0x47f2 && pc <= 0x4806) return pool_lookup(pc);
        if (pc >= 0x4e2a) return radar_lookup(pc);
        if (pc >= 0x4b34 && pc <= 0x4c86) return cursor_sprite_lookup(pc);
        if ((pc >= 0x38e && pc <= 0x40e) || (pc >= 0xfd4 && pc <= 0xff4))
            return transfer_lookup(pc);
        if (pc == 0x476e) return control_lookup(pc);
        if (pc == 0x47d2) return building_update_lookup(pc);
        if ((pc >= 0x4362 && pc <= 0x4370) || (pc >= 0x43d6 && pc <= 0x43e4))
            return effects_lookup(pc);
        return unit_random_lookup(pc);
    case 0x08:
        if (pc >= 0x85ec && pc <= 0x8632) return static_services_lookup(pc);
        if (pc >= 0x88d6) return starport_lookup(pc);
        if (pc >= 0x8462 && pc <= 0x85ca) return catalog_input_lookup(pc);
        if (pc >= 0x809c && pc <= 0x8434) return catalog_lookup(pc);
        return catalog_sprites_lookup(pc);
    case 0x07:
        if ((pc >= 0x721c && pc <= 0x7466) || (pc >= 0x7a2a && pc <= 0x7e1c))
            return video_fragments_lookup(pc);
        if (pc >= 0x7e1e) return catalog_sprites_lookup(pc);
        if (pc <= 0x7216) return frame_input_lookup(pc);
        return map_scroll_lookup(pc);
    case 0x06:
        if (pc >= 0x6712 && pc <= 0x690a) return dma_lookup(pc);
        if (pc >= 0x608e) return frame_input_lookup(pc);
        return map_draw_lookup(pc);
    case 0x05:
        if (pc >= 0x5b54 && pc <= 0x5dc6) return video_fragments_lookup(pc);
        if (pc >= 0x50f4 && pc <= 0x511e) return static_services_lookup(pc);
        if (pc >= 0x5008 && pc <= 0x5046) return video_fragments_lookup(pc);
        if (pc >= 0x59da && pc <= 0x5b4e) return scenario_map_lookup(pc);
        if ((pc >= 0x5980 && pc <= 0x59c8) || (pc >= 0x5e26 && pc <= 0x5edc))
            return map_scroll_lookup(pc);
        if (pc >= 0x5de6 && pc <= 0x5e24) return map_draw_lookup(pc);
        if (pc < 0x556a) return radar_lookup(pc);
        if (pc >= 0x5ede) return map_draw_lookup(pc);
        if (pc >= 0x5dcc) return building_loss_lookup(pc);
        if (pc < 0x5624) return destination_lookup(pc);
        if (pc < 0x5798) return terrain_lookup(pc);
        return tile_lookup(pc);
    case 0x09:
        if (pc >= 0x92b8 && pc <= 0x931a) return static_services_lookup(pc);
        if (pc <= 0x904e) return starport_lookup(pc);
        if (pc >= 0x916c && pc <= 0x92b0) return catalog_input_lookup(pc);
        if (pc >= 0x9054 && pc <= 0x913e) return catalog_lookup(pc);
        if (pc >= 0x931c && pc <= 0x94e2) return title_lookup(pc);
        if (pc >= 0x962c && pc <= 0x9650) return scenario_map_lookup(pc);
        if (pc >= 0x9d06 && pc <= 0x9d7a) return screen_assets_lookup(pc);
        if (pc >= 0x99a8 && pc <= 0x9a06) return credits_lookup(pc);
        if ((pc >= 0x96ac && pc <= 0x99a6) || (pc >= 0x9b80 && pc <= 0x9cf0))
            return hud_sprite_lookup(pc);
        if (pc >= 0x9a2e && pc <= 0x9b7a) return building_sprite_lookup(pc);
        if (pc >= 0x950c && pc <= 0x96aa) return sprite_lookup(pc);
        return building_loss_lookup(pc);
    case 0x0a:
        if (pc >= 0xa5ac && pc <= 0xa5d4) return static_services_lookup(pc);
        if (pc == 0xa662 || pc == 0xa67a) return static_services_lookup(pc);
        if (pc >= 0xa41e && pc <= 0xa482) return scenario_map_lookup(pc);
        if (pc >= 0xa5d6 && pc <= 0xa660) return credits_lookup(pc);
        if (pc >= 0xa74e && pc <= 0xa784) return order_feedback_lookup(pc);
        if (pc >= 0xadbe && pc <= 0xae4e) return control_lookup(pc);
        if (pc >= 0xa934 && pc <= 0xadb4) return blast_lookup(pc);
        if (pc >= 0xa786 && pc <= 0xa930) return sound_lookup(pc);
        if (pc >= 0xae58) return animation_lookup(pc);
        return unit_sprite_lookup(pc);
    case 0x21:
        if (pc <= 0x21594) return options_lookup(pc);
        if (pc >= 0x215bc && pc <= 0x21a26) return campaign_resume_lookup(pc);
        /* fall through */
    case 0x22:
        if (pc >= 0x22004 && pc <= 0x22084) return choice_panel_lookup(pc);
        if (pc == 0x2281a) return static_services_lookup(pc);
        if (pc >= 0x21a58 && pc <= 0x22528) {
            native_fn cursor = options_cursor_lookup(pc);
            return cursor ? cursor : options_dialog_lookup(pc);
        }
        if (pc >= 0x2282a && pc <= 0x22918) return scenario_roster_lookup(pc);
        if (pc >= 0x229b4 && pc <= 0x22cbc) return mission_result_lookup(pc);
        if (pc >= 0x227b4 && pc <= 0x2280e) return mission_start_lookup(pc);
        if (pc >= 0x22cc4) return palace_lookup(pc);
        return pc >= 0x2295a ? visibility_lookup(pc) : building_lookup(pc);
    case 0x0c: case 0x0d: case 0x0e: case 0x0f:
        if (pc >= 0xf05a && pc <= 0xf0f6) return map_legacy_lookup(pc);
        if (pc == 0xc64e || (pc >= 0xcd06 && pc <= 0xcd68) || (pc >= 0xcfe2 && pc <= 0xd00e)) return script_queries_lookup(pc);
        if (pc >= 0xe260 && pc <= 0xe576) return player_orders_lookup(pc);
        if (pc <= 0xc644) return building_tick_lookup(pc);
        if (pc >= 0xdea0 && pc <= 0xe256) return factory_check_lookup(pc);
        if (pc >= 0xd656 && pc <= 0xddfc) return building_update_lookup(pc);
        if (pc >= 0xfe58) return choices_lookup(pc);
        if (pc >= 0xfa84) return production_lookup(pc);
        if (pc >= 0xe580 && pc <= 0xe6c2) return building_create_lookup(pc);
        if (pc >= 0xe6cc && pc <= 0xeda6) return building_place_lookup(pc);
        if (pc >= 0xedae && pc <= 0xef1c) return wall_lookup(pc);
        if (pc >= 0xf0fc && pc <= 0xf596) return site_lookup(pc);
        if ((pc >= 0xde04 && pc <= 0xde9a) || (pc >= 0xf71a && pc <= 0xf8ce))
            return building_remove_lookup(pc);
        if ((pc >= 0xf59e && pc <= 0xf712) || (pc >= 0xf8d6 && pc <= 0xfa06))
            return building_damage_lookup(pc);
        if (pc >= 0xca0c && pc <= 0xcfdc) return building_combat_lookup(pc);
        if (pc >= 0xd1ea && pc <= 0xd64c) return building_loss_lookup(pc);
        if ((pc >= 0xc6c0 && pc <= 0xc7c4) || (pc >= 0xc818 && pc <= 0xca04))
            return delivery_lookup(pc);
        if (pc >= 0xfa0e && pc <= 0xfa24) return link_lookup(pc);
        if (pc >= 0xfa28 && pc <= 0xfa7c) return building_damage_lookup(pc);
        if (pc >= 0xd012 && pc <= 0xd062) return sight_lookup(pc);
        return building_lookup(pc);
    case 0x0b:
        if (pc == 0xb840) return static_services_lookup(pc);
        if (pc >= 0xb790 && pc <= 0xb7f6) return scenario_roster_lookup(pc);
        if (pc >= 0xb572 && pc <= 0xb5b6) return mission_exit_lookup(pc);
        if (pc >= 0xb7fe && pc <= 0xb836) return mission_start_lookup(pc);
        if (pc == 0xb540 || pc == 0xb546) return vblank_lookup(pc);
        if (pc >= 0xbcd8) return building_tick_lookup(pc);
        if (pc >= 0xb3e0 && pc <= 0xb52a) return building_sprite_lookup(pc);
        if (pc >= 0xb750 && pc <= 0xb78a) return animation_lookup(pc);
        if (pc >= 0xb906 && pc <= 0xba4a) return building_pool_lookup(pc);
        if (pc >= 0xba52 && pc <= 0xbaf8) return building_remove_lookup(pc);
        if (pc < 0xb394) return animation_lookup(pc);
        if (pc >= 0xb394 && pc <= 0xb3ae) return pool_lookup(pc);
        if (pc >= 0xbb1a && pc <= 0xbb56) return visibility_lookup(pc);
        return pc < 0xbafe ? origin_lookup(pc) : handle_lookup(pc);
    case 0x10:
        if (pc >= 0x10594 && pc <= 0x10680) return house_tick_lookup(pc);
        if (pc < 0x103a6) return choices_lookup(pc);
        if (pc >= 0x103a6 && pc <= 0x10486) return building_pool_lookup(pc);
        if (pc >= 0x10d9e && pc <= 0x10e4c) return upgrade_lookup(pc);
        if (pc >= 0x1086c && pc <= 0x108ca) return building_pool_lookup(pc);
        if (pc >= 0x10a98 && pc <= 0x10cd6) return upgrade_lookup(pc);
        if (pc >= 0x1048c && pc <= 0x1058a) return building_economy_lookup(pc);
        if (pc >= 0x10cdc && pc <= 0x10d96) return building_damage_lookup(pc);
        if (pc >= 0x108ce && pc <= 0x10a90) return delivery_lookup(pc);
        return pc < 0x1072c ? score_lookup(pc) : scan_lookup(pc);
    case 0x11:
        if (pc == 0x110fe) return static_services_lookup(pc);
        if (pc == 0x1154e || pc == 0x11616) return static_services_lookup(pc);
        if (pc == 0x11014 || pc == 0x1107e || pc == 0x11106 ||
            (pc >= 0x11260 && pc <= 0x1128e) || (pc >= 0x1143e && pc <= 0x114e6)) return script_queries_lookup(pc);
        if (pc >= 0x117b4 && pc <= 0x1191c) return campaign_end_lookup(pc);
        if (pc >= 0x11f34 && pc <= 0x12138) return credits_lookup(pc);
        if (pc >= 0x11e78 && pc <= 0x11f26) return selection_lookup(pc);
        if (pc >= 0x1152a && pc <= 0x11594) return path_lookup(pc);
        if ((pc >= 0x1162e && pc < 0x11688) || pc >= 0x11720) return position_lookup(pc);
        if (pc >= 0x11688 && pc <= 0x1171e) return building_loss_lookup(pc);
        if (pc < 0x1110c) return unit_random_lookup(pc);
        if (pc >= 0x11212 && pc <= 0x11256) return origin_lookup(pc);
        if (pc >= 0x112f2 && pc <= 0x11352) return effects_lookup(pc);
        if (pc < 0x114ec) return target_lookup(pc);
        if (pc < 0x115c2) return tile_lookup(pc);
        if (pc < 0x115ce) return candidate_lookup(pc);
        return geometry_lookup(pc);
    case 0x12:
        if (pc == 0x12a7c) return static_services_lookup(pc);
        if (pc >= 0x12730 && pc <= 0x128a2) return campaign_end_lookup(pc);
        if (pc >= 0x128aa && pc <= 0x12a72) return result_screen_lookup(pc);
        if (pc >= 0x124d8 && pc <= 0x126be) return mission_loop_lookup(pc);
        if (pc >= 0x126c8 && pc <= 0x12724) return mission_start_lookup(pc);
        if (pc <= 0x12138) return credits_lookup(pc);
        if (pc >= 0x12144 && pc <= 0x12206) return hud_status_lookup(pc);
        if (pc >= 0x1220c && pc <= 0x124d0) return unit_sprite_lookup(pc);
        return path_lookup(pc);
    case 0x13:
        if (pc >= 0x130b0 && pc <= 0x130ea) return action_names_lookup(pc);
        if (pc != 0x13144) return tutorial_sprite_lookup(pc);
        return dma_lookup(pc);
    case 0x16:
        if (pc >= 0x16a68 && pc <= 0x16b74) return map_legacy_lookup(pc);
        if (pc >= 0x16098 && pc <= 0x16a5c) return scenario_lookup(pc);
        if (pc >= 0x16ba4 && pc <= 0x16d20) return mission_start_lookup(pc);
        return resource_lookup(pc);
    case 0x17:
        if (pc >= 0x17414 && pc <= 0x17a0e) return title_lookup(pc);
        if ((pc >= 0x17a1c && pc <= 0x17b56) || (pc >= 0x17d16 && pc <= 0x17d44) || pc >= 0x17d98) return title_menu_lookup(pc);
        if (pc >= 0x17d4e && pc <= 0x17d8e) return title_video_lookup(pc);
        return vblank_lookup(pc);
    case 0x24:
        if (pc >= 0x24ac8 && pc <= 0x24ae2) return static_services_lookup(pc);
        if ((pc >= 0x244c8 && pc <= 0x245e4) || (pc >= 0x2494e && pc <= 0x24a70)) return territory_motion_lookup(pc);
        if (pc <= 0x2449c || (pc >= 0x24916 && pc <= 0x24942) || pc >= 0x24a72) return territory_draw_lookup(pc);
        return screen_effects_lookup(pc);
    case 0x19:
        if (pc >= 0x19a28 && pc <= 0x19a48) return static_services_lookup(pc);
        if (pc >= 0x19a4e && pc <= 0x19a84) return campaign_end_lookup(pc);
        if (pc >= 0x19ad8 && pc <= 0x19b40) return position_lookup(pc);
        if (pc == 0x19ffe) return sight_lookup(pc);
        if (pc >= 0x19a8c) return map_update_lookup(pc);
        if (pc >= 0x199f6 && pc <= 0x19a1e) return fixed_ratio;
        return pc < 0x199d8 ? geometry_lookup(pc) : unit_random_lookup(pc);
    case 0x1a:
        if (pc >= 0x1ad6c && pc <= 0x1afde) return map_point_lookup(pc);
        if (pc >= 0x1ac18 && pc <= 0x1ad64) return impact_lookup(pc);
        if (pc >= 0x1a7fa && pc <= 0x1a8d0) return radar_lookup(pc);
        if (pc <= 0x1a13e) return sight_lookup(pc);
        if (pc < 0x1a518) return spice_search_lookup(pc);
        if ((pc >= 0x1a518 && pc <= 0x1a7f2) || (pc >= 0x1a9a8 && pc <= 0x1ac12))
            return landscape_lookup(pc);
        return pc < 0x1afe6 ? tile_lookup(pc) : candidate_lookup(pc);
    case 0x23:
        if (pc >= 0x23efc && pc <= 0x23f48) return choice_panel_lookup(pc);
        if (pc >= 0x23f5c) return territory_draw_lookup(pc);
        if (pc >= 0x2375c && pc <= 0x23cc0) return house_tick_lookup(pc);
        if (pc <= 0x2325a) return palace_lookup(pc);
        if (pc >= 0x234fc && pc <= 0x235d8) return ai_orders_lookup(pc);
        if (pc >= 0x235de && pc <= 0x23650) return building_economy_lookup(pc);
        if (pc >= 0x2365c && pc <= 0x23718) return alerts_lookup(pc);
        if (pc >= 0x23260 && pc <= 0x234f4) return visibility_lookup(pc);
        return pc >= 0x23ccc ? link_lookup(pc) : candidate_lookup(pc);
    case 0x1b: case 0x20:
        if ((pc >= 0x20000 && pc <= 0x2005a) || (pc >= 0x200ae && pc <= 0x200f0))
            return video_fragments_lookup(pc);
        if (pc >= 0x2017a && pc <= 0x2020c) return choice_panel_lookup(pc);
        if (pc >= 0x20da2) return options_lookup(pc);
        if (pc >= 0x20060 && pc <= 0x200a4) return catalog_sprites_lookup(pc);
        if (pc >= 0x200f6 && pc <= 0x20134) return campaign_end_lookup(pc);
        if (pc >= 0x1b1d4 && pc <= 0x1b270) return scenario_map_lookup(pc);
        if (pc >= 0x20142 && pc <= 0x20174) return portrait_lookup(pc);
        if (pc >= 0x2038c && pc <= 0x204c2) return selection_lookup(pc);
        if (pc >= 0x1b160 && pc <= 0x1b1ce) return alerts_lookup(pc);
        if (pc >= 0x1b03a && pc <= 0x1b15a) return team_lookup(pc);
        return candidate_lookup(pc);
    case 0x27:
        if (pc >= 0x271c8 && pc <= 0x271dc) return static_services_lookup(pc);
        if (pc >= 0x27330 && pc <= 0x2737c) return starport_lookup(pc);
        if (pc >= 0x2793c && pc <= 0x27b40) return catalog_detail_lookup(pc);
        if (pc <= 0x2731a) return mission_stats_lookup(pc);
        if (pc >= 0x276e8 && pc <= 0x278f4) return catalog_detail_lookup(pc);
        if (pc >= 0x27b4c) return mission_command_lookup(pc);
        if (pc >= 0x27382 && pc <= 0x273e2) return player_orders_lookup(pc);
        return impact_lookup(pc);
    case 0x28: case 0x29:
        if (pc >= 0x299e4 && pc <= 0x29aa8) return action_names_lookup(pc);
        if (pc >= 0x28a14 && pc <= 0x28d6a) return starport_order_lookup(pc);
        if (pc >= 0x287d8 && pc <= 0x28a02) return catalog_modal_lookup(pc);
        if (pc <= 0x287ce) return mission_command_lookup(pc);
        if (pc >= 0x28d7a && pc <= 0x293bc) return building_menu_lookup(pc);
        if (pc >= 0x293c4 && pc <= 0x294b8) return order_feedback_lookup(pc);
        return hud_status_lookup(pc);
    case 0x2d:
        if (pc == 0x2ddbe || pc == 0x2dc8c || pc == 0x2dc92) return sound_bus_lookup(pc);
        if (pc == 0x2de6a) return static_services_lookup(pc);
        if (pc >= 0x2dc98 && pc <= 0x2dd18) return title_video_lookup(pc);
        if ((pc >= 0x2dde4 && pc <= 0x2de24) || pc >= 0x2defe) return scenario_roster_lookup(pc);
        if (pc >= 0x2de28 && pc <= 0x2de60) return mission_start_lookup(pc);
        if (pc >= 0x2dd1e && pc <= 0x2ddde) return sound_lookup(pc);
        return control_lookup(pc);
    case 0x2e: {
        if (pc == 0x2e2ee) return static_services_lookup(pc);
        if (pc >= 0x2e020 && pc <= 0x2e07a) return static_services_lookup(pc);
        if (pc == 0x2e500 || pc == 0x2e504) return script_queries_lookup(pc);
        if (pc <= 0x2e01a) return scenario_roster_lookup(pc);
        if (pc >= 0x2e444 && pc <= 0x2e4f8) return team_tick_lookup(pc);
        if (pc >= 0x2ebf4) return unit_sprite_lookup(pc);
        if (pc < 0x2e0a8 || pc >= 0x2e3dc) return team_lookup(pc);
        if (pc < 0x2e17c) return geometry_lookup(pc);
        native_fn tile = tile_lookup(pc);
        return tile ? tile : handle_lookup(pc);
    }
    case 0x30: case 0x41: return tutorial_lookup(pc);
    case 0x42: return tutorial_sprite_lookup(pc);
    case 0x43:
        if (pc == 0x4320c) return static_services_lookup(pc);
        if (pc >= 0x43cec && pc <= 0x43d5a) return script_queries_lookup(pc);
        if (pc >= 0x4318e && pc <= 0x43204) return scenario_roster_lookup(pc);
        if (pc >= 0x4313c && pc <= 0x43174) return mission_start_lookup(pc);
        if (pc >= 0x432d2 && pc <= 0x43320) return reinforcement_lookup(pc);
        if (pc >= 0x43784 && pc <= 0x43ce2) return unit_tick_lookup(pc);
        if (pc >= 0x43672 && pc <= 0x43698) return alerts_lookup(pc);
        if (pc >= 0x43326 && pc <= 0x4364c) return pool_lookup(pc);
        if (pc >= 0x43fe0) return pickup_lookup(pc);
        if (pc < 0x432d2) return origin_lookup(pc);
        if (pc >= 0x436a0 && pc <= 0x4377e) return orders_lookup(pc);
        if (pc >= 0x43d80 && pc <= 0x43fda) return delivery_lookup(pc);
        return pc < 0x43d60 ? handle_lookup(pc) : select_lookup(pc);
    case 0x44:
        if (pc < 0x44358) return pickup_lookup(pc);
        if (pc == 0x443f8 || pc == 0x44424 || (pc >= 0x446c8 && pc <= 0x447d8))
            return deploy_lookup(pc);
        if (pc < 0x445ee) return approach_lookup(pc);
        if (pc <= 0x446ba) return effects_lookup(pc);
        if (pc < 0x44c44) return attack_lookup(pc);
        if (pc < 0x44c78) return target_lookup(pc);
        if (pc <= 0x44d28) return face_target;
        if (pc < 0x44d7e) return approach_lookup(pc);
        if (pc < 0x44e04) return destination_lookup(pc);
        if (pc >= 0x44f2e) return orders_lookup(pc);
        return select_lookup(pc);
    case 0x45:
        if (pc >= 0x457ee && pc <= 0x45806) return script_queries_lookup(pc);
        if (pc >= 0x45f86) return deploy_lookup(pc);
        if (pc < 0x4500c) return orders_lookup(pc);
        if (pc <= 0x45262) return unit_query;
        if (pc < 0x456b8) return movement_lookup(pc);
        if (pc < 0x457c2 || (pc >= 0x45912 && pc <= 0x459d2) ||
            (pc >= 0x45ec6 && pc <= 0x45eee)) return support_lookup(pc);
        if ((pc >= 0x4587c && pc <= 0x4590c) || (pc >= 0x45c48 && pc <= 0x45cd2) ||
            (pc >= 0x45e2c && pc <= 0x45ec0)) return deploy_lookup(pc);
        if (pc >= 0x45808 && pc <= 0x45874) return effects_lookup(pc);
        if (pc >= 0x45b6a && pc <= 0x45c40) return transport_lookup(pc);
        if (pc >= 0x45d6e && pc <= 0x45e26) return origin_lookup(pc);
        if (pc >= 0x45a16 && pc <= 0x45a82) return origin_lookup(pc);
        if (pc == 0x45a8a || pc == 0x45a96) return sight_lookup(pc);
        if ((pc >= 0x459d8 && pc <= 0x45a10) || pc >= 0x45ef2) return link_lookup(pc);
        return activity_lookup(pc);
    case 0x46:
        if (pc <= 0x46074) return deploy_lookup(pc);
        if (pc < 0x468b2) return advance_lookup(pc);
        if (pc >= 0x46ba6 && pc <= 0x46f60) return unit_damage_lookup(pc);
        if (pc >= 0x468b2 && pc <= 0x46b9a) return pool_lookup(pc);
        return transport_lookup(pc);
    case 0x47:
        if ((pc >= 0x47e94 && pc <= 0x47f3c) || pc >= 0x47fba) return motion_lookup(pc);
        if (pc >= 0x4706a && pc <= 0x47160) return pool_lookup(pc);
        if (pc >= 0x47882 && pc <= 0x47bc4) return control_lookup(pc);
        if (pc >= 0x476ae && pc <= 0x4787c) return step_lookup(pc);
        if (pc <= 0x47064) return transport_lookup(pc);
        if (pc >= 0x47f44) return approach_lookup(pc);
        if (pc < 0x4730c) return score_lookup(pc);
        if (pc < 0x47bcc) return scan_lookup(pc);
        if (pc >= 0x47d18 && pc < 0x47e1c) return destination_lookup(pc);
        return pc < 0x47e1c ? target_lookup(pc) : geometry_lookup(pc);
    case 0x48:
        if (pc >= 0x48d24 && pc <= 0x48da8) return player_orders_lookup(pc);
        if (pc >= 0x48060 && pc <= 0x48342) return reinforcement_lookup(pc);
        if (pc >= 0x48eda && pc <= 0x48efc) return ai_orders_lookup(pc);
        if (pc <= 0x48058) return motion_lookup(pc);
        if (pc >= 0x48802 && pc <= 0x48d1c) return entry_lookup(pc);
        if (pc >= 0x4834a && pc <= 0x4852c) return projectile_lookup(pc);
        if (pc >= 0x4869c && pc <= 0x48706) return pickup_lookup(pc);
        if (pc >= 0x48534 && pc <= 0x48696) return placement_lookup(pc);
        if (pc >= 0x4875a && pc <= 0x487f6) return placement_lookup(pc);
        if (pc >= 0x4870a && pc <= 0x48758) return sight_lookup(pc);
        if (pc >= 0x48eb4 && pc <= 0x48ed6) return link_lookup(pc);
        return pc < 0x48f00 ? origin_lookup(pc) : select_lookup(pc);
    case 0x49:
        if (pc >= 0x491a4 && pc <= 0x4994c) return format_text_lookup(pc);
        if ((pc >= 0x49978 && pc < 0x49b18) || (pc >= 0x49c70 && pc <= 0x49cc6))
            return format_io_lookup(pc);
        if (pc >= 0x4900e && pc <= 0x4919e) return control_lookup(pc);
        if (pc >= 0x49cd4) return memory_lookup(pc);
        if ((pc >= 0x49b18 && pc < 0x49bd8) || pc >= 0x49bfc) return division_lookup(pc);
        return pc < 0x49bd8 ? select_lookup(pc) : candidate_lookup(pc);
    default: return NULL;
    }
}
