/* Visibility overlays and spice edges use N, E, S, W masks. Both
 * update the centre followed by four calls for its cardinal neighbors.
 * They deliberately use different tables and different border rules. */
#include "unit_internal.h"

enum {
    ICON_MAP = 0x4aa24, LANDSCAPE_CACHE = 0xff6c98,
    FOG_LIMIT = 0xffc224, REVEAL_ALL = 0xffc148,
    FOG_SHAPE = 0x1aadc, SPICE_SHAPE = 0x1a6ee
};

static uint32_t icon_base(unsigned group) {
    uint32_t icons = m68k_read32(ICON_MAP);
    return icons + 2*m68k_read16(icons + 2*group);
}

static void save_tile_args(void) {
    save(CPU.a[2]);
    for (int i = 6; i >= 3; --i) save(CPU.d[i]);
    word(3, m68k_read16(CPU.a[7] + 24));
    move_word(4, m68k_read16(CPU.a[7] + 26));
}

static uint32_t finish_tile(void) {
    for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
    CPU.a[2] = restore();
    return return_to_caller(68);
}

static uint32_t update_adjacent(int offset, uint32_t fn, uint32_t back, unsigned drop) {
    CPU.a[7] += drop;
    uint32_t tile = sx16(CPU.d[3]);
    CPU.d[0] = offset > 0 ? add32(tile, offset) : sub32(tile, -offset);
    push_word(CPU.d[0]);
    return call(offset == 1 || offset == -1 ? 78 : 86, fn, back);
}

static uint32_t redraw(uint32_t back) {
    CPU.d[0] = 0;
    push_word(0);
    push_word(0);
    push_word(CPU.d[3]);
    return call(62, 0x19a8c, back);
}

static void map_offset(void) {
    CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
    CPU.a[0] = m68k_read32(TILE_MAP);
}

static void overlay_index(unsigned reg) {
    map_offset();
    CPU.d[2] = 9;
    word(0, lsr16(m68k_read16(CPU.a[0] + CPU.d[0]), 9) & 127);
    word(reg, CPU.d[0]);
}

static void compare_overlay(unsigned reg, unsigned span) {
    CPU.d[0] = sub32(m68k_read16(FOG_LIMIT), span);
    CPU.d[reg] &= 0xffff;
    cmp32(CPU.d[reg], CPU.d[0]);
}

/* $01A9A8. Newly seen tiles also reveal their occupants. The mask
 * check for an already seen tile includes one more overlay at the low
 * end than the edge builder accepts. */
static uint32_t reveal_tile(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1a9a8:
        save_tile_args();
        cmp16(CPU.d[4], m68k_read16(PLAYER_HOUSE));
        return resume(102, CPU.z ? 0x1a9c2 : 0x1a9bc);
    case 0x1a9bc: case 0x1aa0a: case 0x1aa34:
        result(0);
        return resume(18, 0x1aad6);
    case 0x1a9c2:
        overlay_index(5);
        map_offset();
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & 8);
        return resume(148, CPU.z ? 0x1aa10 : 0x1a9ea);
    case 0x1a9ea:
        cmp16(CPU.d[5], m68k_read16(FOG_LIMIT));
        return resume(26, cond_hi() ? 0x1aa0a : 0x1a9f2);
    case 0x1a9f2:
        compare_overlay(5, 16);
        return resume(76, cond_ge() ? 0x1aa10 : 0x1aa0a);
    case 0x1aa10:
        word(5, CPU.d[3] & 63);
        word(0, asr16(CPU.d[3] & 0xfc0, 6));
        move_word(6, CPU.d[0]);
        return resume(64, CPU.n ? 0x1aa34 : 0x1aa24);
    case 0x1aa24:
        cmp16(CPU.d[6], 64);
        return resume(22, cond_ge() ? 0x1aa34 : 0x1aa2a);
    case 0x1aa2a:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.n ? 0x1aa34 : 0x1aa2e);
    case 0x1aa2e:
        cmp16(CPU.d[5], 64);
        return resume(22, cond_lt() ? 0x1aa3a : 0x1aa34);
    case 0x1aa3a: {
        map_offset();
        uint32_t cell = CPU.a[0] + CPU.d[0];
        m68k_write8(cell + 2, m68k_read8(cell + 2) | 8);
        push_word(CPU.d[4]);
        push_word(CPU.d[3]);
        return call(110, 0x1a934, 0x1aa54);
    }
    case 0x1aa54:
        CPU.a[7] += 2;
        push_long(CPU.a[0]);
        return call(58, 0x23260, 0x1aa5e);
    case 0x1aa5e:
        CPU.a[7] += 6;
        push_word(CPU.d[3]);
        return call(50, 0x1a96e, 0x1aa66);
    case 0x1aa66:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x1aa82 : 0x1aa6e);
    case 0x1aa6e: {
        uint32_t seen = CPU.a[2] + VISIBILITY;
        CPU.d[0] = lsl32(1, CPU.d[4] & 63);
        m68k_write8(seen, m68k_read8(seen) | CPU.d[0]);
        cmp16(CPU.d[4], 1);
        return resume(58, CPU.z ? 0x1aa7c : 0x1aa82);
    }
    case 0x1aa7c: {
        uint32_t seen = CPU.a[2] + VISIBILITY;
        uint8_t mask = m68k_read8(seen);
        CPU.z = !(mask & 8);
        m68k_write8(seen, mask | 8);
        return resume(20, 0x1aa82);
    }
    case 0x1aa82:
        push_word(CPU.d[3]);
        return call(38, FOG_SHAPE, 0x1aa8a);
    case 0x1aa8a: return update_adjacent(1, FOG_SHAPE, 0x1aa9a, 2);
    case 0x1aa9a: return update_adjacent(-1, FOG_SHAPE, 0x1aaaa, 2);
    case 0x1aaaa: return update_adjacent(-64, FOG_SHAPE, 0x1aabe, 2);
    case 0x1aabe: return update_adjacent(64, FOG_SHAPE, 0x1aad2, 2);
    case 0x1aad2:
        CPU.a[7] += 2;
        result(1);
        return resume(24, 0x1aad6);
    case 0x1aad6:
        return finish_tile();
    default: abort();
    }
}

/* $01AADC. A hidden neighbor adds its bit to D5. A fully visible
 * cell has a zero overlay. Other masks index icon group 7. */
static uint32_t fog_shape(void) {
    switch (m68k_cur_block) {
    case FOG_SHAPE:
        save(CPU.a[2]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        word(3, m68k_read16(CPU.a[7] + 28) & 0xfff);
        map_offset();
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & 8);
        return resume(156, CPU.z ? 0x1aafc : 0x1ab02);
    case 0x1aafc:
        CPU.d[5] = 15;
        flags_logic32(15);
        return resume(18, 0x1aba8);
    case 0x1ab02:
        overlay_index(4);
        flags_logic16(m68k_read16(REVEAL_ALL));
        return resume(122, CPU.z ? 0x1ab24 : 0x1ab4a);
    case 0x1ab24:
        cmp16(CPU.d[4], m68k_read16(FOG_LIMIT));
        return resume(26, cond_hi() ? 0x1ac12 : 0x1ab2e);
    case 0x1ab2e:
        compare_overlay(4, 15);
        return resume(76, cond_ge() ? 0x1ab4a : 0x1ab46);
    case 0x1ab46:
        return resume(10, 0x1ac12);
    case 0x1ab4a:
        CPU.d[4] = CPU.d[5] = 0;
        CPU.a[2] = 0x7156a;
        CPU.a[1] = 64;
        CPU.d[1] = 63;
        flags_logic32(63);
        return resume(48, 0x1ab5a);
    case 0x1ab5a: {
        uint16_t neighbor = add16(CPU.d[3], m68k_read16(CPU.a[2]));
        word(7, sx8(neighbor & CPU.d[1]));
        word(6, asr16(neighbor & 0xfc0, 6));
        flags_logic16(CPU.d[7]);
        return resume(64, CPU.n ? 0x1ab98 : 0x1ab6e);
    }
    case 0x1ab6e:
        cmp16(CPU.d[7], CPU.a[1]);
        return resume(14, cond_ge() ? 0x1ab98 : 0x1ab72);
    case 0x1ab72:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.n ? 0x1ab98 : 0x1ab76);
    case 0x1ab76:
        cmp16(CPU.d[6], 64);
        return resume(22, cond_lt() ? 0x1ab7e : 0x1ab7c);
    case 0x1ab7c:
        return resume(10, 0x1ab98);
    case 0x1ab7e:
        CPU.d[2] = sx16(m68k_read16(CPU.a[2]));
        CPU.d[0] = lsl32(sx16(CPU.d[3]) + CPU.d[2], 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & 8);
        return resume(92, CPU.z ? 0x1ab98 : 0x1ab9e);
    case 0x1ab98:
        CPU.d[0] = lsl16(1, CPU.d[4] & 63);
        move_word(5, CPU.d[5] | CPU.d[0]);
        return resume(26, 0x1ab9e);
    case 0x1ab9e:
        CPU.a[2] += 2;
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 4);
        return resume(46, cond_lt() ? 0x1ab5a : 0x1aba8);
    case 0x1aba8:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x1abe4 : 0x1abac);
    case 0x1abac:
        cmp16(CPU.d[5], 15);
        return resume(22, CPU.z ? 0x1abca : 0x1abb2);
    case 0x1abb2:
        push_word(m68k_read16(PLAYER_HOUSE));
        push_word(CPU.d[3]);
        return call(56, 0x1a934, 0x1abbe);
    case 0x1abbe:
        CPU.a[7] += 2;
        push_long(CPU.a[0]);
        return call(58, 0x23260, 0x1abc8);
    case 0x1abc8:
        CPU.a[7] += 6;
        return resume(16, 0x1abca);
    case 0x1abca:
        CPU.a[1] = icon_base(7);
        CPU.d[0] = add32((uint16_t)CPU.d[5], (uint16_t)CPU.d[5]);
        move_word(5, m68k_read16(CPU.a[1] + CPU.d[0]));
        return resume(90, 0x1abe4);
    case 0x1abe4:
        CPU.a[1] = m68k_read32(TILE_MAP) + (sx16(CPU.d[3]) << 2);
        word(5, lsl16(CPU.d[5] & 127, 9));
        m68k_write16(CPU.a[1], add16(m68k_read16(CPU.a[1]) & 511, CPU.d[5]));
        CPU.d[0] = 0;
        push_word(0);
        push_word(0);
        push_word(CPU.d[3]);
        return call(180, 0x19a8c, 0x1ac10);
    case 0x1ac10:
        CPU.a[7] += 6;
        return resume(16, 0x1ac12);
    case 0x1ac12:
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* $01A518. The sign of the argument selects the direction of a
 * one-level change, irrespective of its magnitude. Adding spice redraws
 * all five shapes. Removing it writes the centre directly first. */
static uint32_t change_spice(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1a518:
        save_tile_args();
        return resume(86, CPU.z ? 0x1a526 : 0x1a52a);
    case 0x1a526: case 0x1a546: case 0x1a54e: case 0x1a556:
        return resume(10, 0x1a6e6);
    case 0x1a52a:
        push_word(CPU.d[3]);
        return call(38, 0x57e6, 0x1a532);
    case 0x1a532:
        CPU.a[7] += 2;
        move_word(5, CPU.d[0]);
        return resume(34, CPU.z ? 0x1a552 : 0x1a53a);
    case 0x1a53a:
        cmp16(CPU.d[0], 8);
        return resume(22, CPU.z ? 0x1a55a : 0x1a540);
    case 0x1a540:
        cmp16(CPU.d[0], 9);
        return resume(22, CPU.z ? 0x1a54a : 0x1a546);
    case 0x1a54a:
        flags_logic16(CPU.d[4]);
        return resume(14, cond_le() ? 0x1a55a : 0x1a54e);
    case 0x1a552:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.n ? 0x1a556 : 0x1a55a);
    case 0x1a55a:
        flags_logic16(CPU.d[4]);
        return resume(14, cond_le() ? 0x1a56c : 0x1a55e);
    case 0x1a55e:
        cmp16(CPU.d[5], 8);
        return resume(22, CPU.z ? 0x1a564 : 0x1a568);
    case 0x1a56c:
        cmp16(CPU.d[5], 9);
        return resume(22, CPU.z ? 0x1a572 : 0x1a576);
    case 0x1a564: case 0x1a568: case 0x1a572: case 0x1a576:
        CPU.d[5] = pc == 0x1a564 ? 9 : (pc == 0x1a576 ? 0 : 8);
        flags_logic32(CPU.d[5]);
        return resume(pc == 0x1a576 ? 8 : 18, 0x1a578);
    case 0x1a578:
        CPU.d[6] = 0;
        cmp16(CPU.d[5], 8);
        return resume(30, CPU.z ? 0x1a580 : 0x1a582);
    case 0x1a580: case 0x1a588:
        CPU.d[6] = pc == 0x1a580 ? 49 : 65;
        flags_logic32(CPU.d[6]);
        return resume(8, pc + 2);
    case 0x1a582:
        cmp16(CPU.d[5], 9);
        return resume(22, CPU.z ? 0x1a588 : 0x1a58a);
    case 0x1a58a:
        word(6, m68k_read16(icon_base(9) + 2*(uint16_t)CPU.d[6]) & 511);
        map_offset();
        CPU.a[0] += CPU.d[0];
        word(0, add16(m68k_read16(CPU.a[0]) & 0xfe00, CPU.d[6]));
        m68k_write16(CPU.a[0], CPU.d[0]);
        CPU.a[1] = LANDSCAPE_CACHE;
        m68k_write8(CPU.a[1] + sx16(CPU.d[3]), CPU.d[0]);
        flags_logic16(CPU.d[4]);
        return resume(254, cond_le() ? 0x1a628 : 0x1a5d4);
    case 0x1a5d4:
        push_word(CPU.d[3]);
        return call(38, SPICE_SHAPE, 0x1a5dc);
    case 0x1a5dc: return update_adjacent(1, SPICE_SHAPE, 0x1a5ec, 2);
    case 0x1a5ec: return update_adjacent(-1, SPICE_SHAPE, 0x1a5fc, 2);
    case 0x1a5fc: return update_adjacent(-64, SPICE_SHAPE, 0x1a610, 2);
    case 0x1a610: return update_adjacent(64, SPICE_SHAPE, 0x1a624, 2);
    case 0x1a624:
        return resume(10, 0x1a6e4);
    case 0x1a628:
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[2] = m68k_read32(TILE_MAP) + CPU.d[0];
        cmp16(CPU.d[5], 8);
        return resume(74, CPU.z ? 0x1a63c : 0x1a648);
    case 0x1a63c:
        /* Thick to ordinary uses icon 191 on screen. The cached
         * byte still contains the base icon written at $01A58A. */
        move_word(0, (m68k_read16(CPU.a[2]) & 0xfe00) | 191);
        m68k_write16(CPU.a[2], CPU.d[0]);
        return resume(40, 0x1a648);
    case 0x1a648: return redraw(0x1a654);
    case 0x1a654: return update_adjacent(1, SPICE_SHAPE, 0x1a664, 6);
    case 0x1a664: return update_adjacent(-1, SPICE_SHAPE, 0x1a674, 2);
    case 0x1a674: return update_adjacent(-64, SPICE_SHAPE, 0x1a688, 2);
    case 0x1a688: return update_adjacent(64, SPICE_SHAPE, 0x1a69c, 2);
    case 0x1a69c: return update_adjacent(1, 0x1a6ec, 0x1a6ac, 2);
    case 0x1a6ac: return update_adjacent(-1, 0x1a6ec, 0x1a6bc, 2);
    case 0x1a6bc: return update_adjacent(-64, 0x1a6ec, 0x1a6d0, 2);
    case 0x1a6d0: return update_adjacent(64, 0x1a6ec, 0x1a6e4, 2);
    case 0x1a6e4:
        CPU.a[7] += 2;
        return resume(16, 0x1a6e6);
    case 0x1a6e6:
        return finish_tile();
    case 0x1a6ec:
        return return_to_caller(16);
    default: abort();
    }
}

/* $01A6EE. Normal spice connects to either kind. Thick spice
 * connects only to thick spice. Both redraw even for an empty mask. */
static uint32_t spice_shape(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case SPICE_SHAPE:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        word(3, m68k_read16(CPU.a[7] + 36) & 0xfff);
        push_word(CPU.d[3]);
        return call(138, 0x57e6, 0x1a702);
    case 0x1a702:
        CPU.a[7] += 2;
        word(6, CPU.d[0]);
        CPU.d[7] = 0;
        cmp16(CPU.d[6], 8);
        return resume(50, CPU.z ? 0x1a716 : 0x1a70e);
    case 0x1a70e:
        cmp16(CPU.d[6], 9);
        return resume(22, CPU.z ? 0x1a716 : 0x1a7e6);
    case 0x1a716:
        CPU.d[4] = 0;
        flags_logic32(0);
        CPU.a[2] = 0x71562;
        return resume(28, 0x1a71e);
    case 0x1a71e:
        word(5, add16(CPU.d[3], m68k_read16(CPU.a[2])));
        CPU.a[3] = CPU.d[5] & 63;
        CPU.a[4] = asr16(CPU.d[5] & 0xfc0, 6);
        move_word(0, CPU.a[3]);
        return resume(84, CPU.n ? 0x1a74e : 0x1a73a);
    case 0x1a73a: case 0x1a746:
        word(0, CPU.a[pc == 0x1a73a ? 3 : 4]);
        cmp16(CPU.d[0], 64);
        return resume(26, cond_gt() ? 0x1a74e : (pc == 0x1a73a ? 0x1a742 : 0x1a75c));
    case 0x1a742:
        move_word(0, CPU.a[4]);
        return resume(14, CPU.n ? 0x1a74e : 0x1a746);
    case 0x1a74e:
        cmp16(CPU.d[6], 8);
        return resume(22, CPU.z ? 0x1a782 : 0x1a754);
    case 0x1a754:
        cmp16(CPU.d[6], 9);
        return resume(22, CPU.z ? 0x1a75a : 0x1a788);
    case 0x1a75a: case 0x1a77a:
        return resume(10, 0x1a782);
    case 0x1a75c:
        push_word(CPU.d[5]);
        return call(38, 0x57e6, 0x1a764);
    case 0x1a764:
        CPU.a[7] += 2;
        word(5, CPU.d[0]);
        cmp16(CPU.d[6], 8);
        return resume(42, CPU.z ? 0x1a76e : 0x1a77c);
    case 0x1a76e:
        cmp16(CPU.d[5], 8);
        return resume(22, CPU.z ? 0x1a782 : 0x1a774);
    case 0x1a774: case 0x1a77c:
        cmp16(CPU.d[5], 9);
        return resume(22, CPU.z ? (pc == 0x1a774 ? 0x1a77a : 0x1a782) : 0x1a788);
    case 0x1a782:
        CPU.d[0] = lsl16(1, CPU.d[4] & 63);
        move_word(7, CPU.d[7] | CPU.d[0]);
        return resume(26, 0x1a788);
    case 0x1a788:
        CPU.a[2] += 2;
        word(4, add16(CPU.d[4], 1));
        cmp16(CPU.d[4], 4);
        return resume(46, cond_lt() ? 0x1a71e : 0x1a792);
    case 0x1a792:
        cmp16(CPU.d[6], 8);
        return resume(22, CPU.z ? 0x1a798 : 0x1a79e);
    case 0x1a798: case 0x1a79e:
        word(7, add16(CPU.d[7], pc == 0x1a798 ? 49 : 65));
        return resume(pc == 0x1a798 ? 22 : 12, 0x1a7a2);
    case 0x1a7a2:
        CPU.a[0] = icon_base(9);
        CPU.d[7] = sx16(CPU.d[7]) * 2;
        CPU.a[1] = m68k_read32(TILE_MAP) + (sx16(CPU.d[3]) << 2);
        CPU.d[0] = (sx16(CPU.d[3]) << 2) & 0xffff0000u;
        word(2, m68k_read16(CPU.a[0] + CPU.d[7]) & 511);
        word(0, add16(m68k_read16(CPU.a[1]) & 0xfe00, CPU.d[2]));
        m68k_write16(CPU.a[1], CPU.d[0]);
        CPU.a[0] = LANDSCAPE_CACHE;
        word(2, m68k_read16(CPU.a[1]));
        m68k_write8(CPU.a[0] + sx16(CPU.d[3]), CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(232, 0x1a7e6);
    case 0x1a7e6: return redraw(0x1a7f2);
    case 0x1a7f2:
        CPU.a[7] += 6;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

native_fn landscape_lookup(uint32_t pc) {
    if (pc >= 0x1a518 && pc <= 0x1a6ec) return change_spice;
    if (pc >= SPICE_SHAPE && pc <= 0x1a7f2) return spice_shape;
    if (pc >= 0x1a9a8 && pc <= 0x1aad6) return reveal_tile;
    if (pc >= FOG_SHAPE && pc <= 0x1ac12) return fog_shape;
    return NULL;
}
