/* $01A146 searches outward from the supplied tile. Each unit has
 * two bytes of state, the requested range and current radius. Edges
 * are clipped to the scenario before the perimeter is traversed. */
#include "unit_internal.h"

enum {
    SEARCH_STATE = 0xffc650, MAP_MODE = 0xffc068, MAP_RECTS = 0x6ce7a,
    NORMAL_INTERIOR = 191, THICK_INTERIOR = 207, THICK_SEARCH = 0x1a4b2
};

static uint16_t map_rect(void) {
    return lsl16(m68k_read16(MAP_MODE), 3);
}

static void upper_limit(unsigned reg, unsigned axis) {
    CPU.a[0] = MAP_RECTS + axis;
    CPU.a[1] = CPU.a[0] + 4;
    uint32_t offset = sx16(map_rect());
    CPU.d[2] = sx16(m68k_read16(CPU.a[1] + offset));
    uint32_t origin = sx16(m68k_read16(CPU.a[0] + offset));
    CPU.d[0] = sub32(origin + CPU.d[2], 1);
    CPU.d[reg] = sx16(CPU.d[reg]);
    cmp32(CPU.d[reg], CPU.d[0]);
}

static void clipped_limit(unsigned axis) {
    CPU.a[1] = MAP_RECTS + axis;
    CPU.a[0] = CPU.a[1] + 4;
    uint16_t offset = map_rect();
    word(1, offset);
    uint16_t end = m68k_read16(CPU.a[1] + sx16(offset)) + m68k_read16(CPU.a[0] + sx16(offset));
    word(0, sub16(end, 1));
}

static void check_occupied(unsigned reg, uint16_t tile) {
    CPU.d[0] = lsl32(sx16(tile), 2);
    CPU.a[reg] = m68k_read32(TILE_MAP) + CPU.d[0];
    flags_logic8(m68k_read8(CPU.a[reg] + 3));
}

static void compare_icon(unsigned reg, uint16_t icon) {
    word(0, m68k_read16(CPU.a[reg]) & 511);
    cmp16(CPU.d[0], icon);
}

/* Top and bottom scan every column. Intermediate rows try only the
 * left and right ends. Their three copies of the tile check differ in
 * the local slot for the tile and where to continue on a miss. */
static uint32_t perimeter(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    bool horizontal = pc < 0x1a388, left = pc < 0x1a40e;
    uint32_t tile = sp + (horizontal ? 8 : 12);
    uint32_t miss = horizontal ? 0x1a37c : (left ? 0x1a40e : 0x1a490);
    switch (pc) {
    case 0x1a2d4:
        cmp16(CPU.d[5], CPU.a[5]);
        return resume(14, CPU.z ? 0x1a2e0 : 0x1a2d8);
    case 0x1a2d8:
        cmp16(CPU.d[5], m68k_read16(sp + 10));
        return resume(22, CPU.z ? 0x1a2e0 : 0x1a388);
    case 0x1a2e0:
        word(4, CPU.d[6]);
        CPU.d[0] = lsl32(sx16(CPU.d[5]), 6);
        m68k_write32(sp + 12, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(54, 0x1a37e);
    case 0x1a2f0: case 0x1a388: case 0x1a40e: {
        uint16_t x = horizontal ? CPU.d[4] : CPU.d[left ? 6 : 7];
        uint16_t row = horizontal ? m68k_read16(sp + 14) : lsl16(CPU.d[5], 6);
        word(0, add16(x, row));
        m68k_write16(tile, CPU.d[0]);
        slot_word(CPU.d[0]);
        return call(horizontal ? 64 : 70, 0x5798, pc + 18);
    }
    case 0x1a302: case 0x1a39a: case 0x1a420:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? miss : pc + 4);
    case 0x1a306: case 0x1a39e: case 0x1a424:
        check_occupied(2, m68k_read16(tile));
        return resume(82, CPU.z ? pc + 22 : miss);
    case 0x1a31c: case 0x1a3b4: case 0x1a43a:
        slot_word(m68k_read16(tile));
        return call(44, 0x57e6, pc + 10);
    case 0x1a326:
        m68k_write16(sp + 6, CPU.d[0]);
        cmp16(m68k_read16(sp + 6), 8);
        return resume(42, CPU.z ? 0x1a332 : 0x1a35c);
    case 0x1a3be: case 0x1a444:
        word(4, CPU.d[0]);
        cmp16(CPU.d[4], 8);
        return resume(26, CPU.z ? pc + 8 : (left ? 0x1a3f0 : 0x1a474));
    case 0x1a332: case 0x1a3c6: case 0x1a44c:
        compare_icon(2, NORMAL_INTERIOR);
        if (horizontal) return resume(42, CPU.z ? 0x1a35c : 0x1a33e);
        return resume(42, CPU.z ? (left ? 0x1a3f0 : 0x1a474) : pc + 12);
    case 0x1a33e: case 0x1a3d2: case 0x1a458:
        m68k_write8(CPU.a[3], 0);
        slot_word(m68k_read16(tile));
        return call(56, THICK_SEARCH, pc + 14);
    case 0x1a34c: case 0x1a3e0: case 0x1a466:
        move_word(3, CPU.d[0]);
        return resume(14, CPU.z ? pc + 8 : pc + 4);
    case 0x1a350: case 0x1a3e4: case 0x1a46a:
        m68k_write16(tile, CPU.d[3]);
        flags_logic16(CPU.d[3]);
        return resume(12, pc + 4);
    case 0x1a354: case 0x1a3e8: case 0x1a46e:
        move_word(0, m68k_read16(tile));
        return resume(22, 0x1a4a8);
    case 0x1a35c: case 0x1a3f0: case 0x1a474:
        cmp16(horizontal ? m68k_read16(sp + 6) : CPU.d[4], 9);
        return resume(horizontal ? 30 : 22, CPU.z ? pc + (horizontal ? 8 : 6) : miss);
    case 0x1a364: case 0x1a3f6: case 0x1a47a:
        compare_icon(2, THICK_INTERIOR);
        return resume(42, CPU.z ? miss : pc + 12);
    case 0x1a370: case 0x1a402: case 0x1a486:
        m68k_write8(CPU.a[3], 0);
        move_word(0, m68k_read16(tile));
        return resume(34, 0x1a4a8);
    case 0x1a37c:
        word(4, add16(CPU.d[4], 1));
        return resume(8, 0x1a37e);
    case 0x1a37e:
        cmp16(CPU.d[4], CPU.d[7]);
        return resume(14, cond_gt() ? 0x1a490 : 0x1a384);
    case 0x1a384:
        return resume(10, 0x1a2f0);
    default: abort();
    }
}

static uint32_t search_spice(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    switch (pc) {
    case 0x1a146:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 16;
        sp = CPU.a[7];
        word(3, m68k_read16(sp + 56));
        CPU.d[0] = sx16(m68k_read16(sp + 60));
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        CPU.a[3] = SEARCH_STATE + CPU.d[0];
        CPU.a[4] = CPU.a[3] + 1;
        word(0, sx8(m68k_read8(CPU.a[3])));
        cmp16(CPU.d[0], m68k_read16(sp + 58));
        return resume(218, CPU.z ? 0x1a49c : 0x1a172);
    case 0x1a172:
        m68k_write8(CPU.a[3], m68k_read8(sp + 59));
        m68k_write8(CPU.a[4], 0);
        flags_logic8(0);
        return resume(38, 0x1a49c);
    case 0x1a17e: {
        int radius = (int8_t)m68k_read8(CPU.a[4]);
        int x = CPU.d[3] & 63, y = (CPU.d[3] >> 6) & 63;
        word(6, x - radius);
        word(5, x + radius);
        CPU.a[2] = sx16(y - radius);
        word(4, y + radius);
        word(0, map_rect());
        CPU.a[0] = MAP_RECTS;
        cmp16(CPU.d[6], m68k_read16(CPU.a[0] + sx16(CPU.d[0])));
        return resume(218, cond_le() ? 0x1a1ca : 0x1a1c6);
    }
    case 0x1a1c6:
        move_word(0, CPU.d[6]);
        return resume(14, 0x1a1dc);
    case 0x1a1ca: case 0x1a258:
        CPU.a[0] = MAP_RECTS + (pc == 0x1a1ca ? 0 : 2);
        move_word(0, m68k_read16(CPU.a[0] + sx16(map_rect())));
        return resume(64, pc == 0x1a1ca ? 0x1a1dc : 0x1a26a);
    case 0x1a1dc:
        word(6, CPU.d[0]);
        upper_limit(5, 0);
        return resume(184, cond_ge() ? 0x1a216 : 0x1a210);
    case 0x1a210: case 0x1a29e:
        result(sx16(CPU.d[pc == 0x1a210 ? 5 : 4]));
        return resume(18, pc == 0x1a210 ? 0x1a23c : 0x1a2ca);
    case 0x1a216: case 0x1a2a4:
        clipped_limit(pc == 0x1a216 ? 0 : 2);
        return resume(136, pc == 0x1a216 ? 0x1a23c : 0x1a2ca);
    case 0x1a23c:
        word(7, CPU.d[0]);
        word(1, map_rect());
        CPU.a[0] = MAP_RECTS + 2;
        word(0, CPU.a[2]);
        cmp16(CPU.d[0], m68k_read16(CPU.a[0] + sx16(CPU.d[1])));
        return resume(82, cond_le() ? 0x1a258 : 0x1a254);
    case 0x1a254:
        move_word(0, CPU.a[2]);
        return resume(14, 0x1a26a);
    case 0x1a26a:
        CPU.a[5] = sx16(CPU.d[0]);
        upper_limit(4, 2);
        return resume(184, cond_ge() ? 0x1a2a4 : 0x1a29e);
    case 0x1a2ca:
        m68k_write16(sp + 10, CPU.d[0]);
        move_word(5, CPU.a[5]);
        return resume(26, 0x1a492);
    case 0x1a490:
        word(5, add16(CPU.d[5], 1));
        return resume(8, 0x1a492);
    case 0x1a492:
        cmp16(CPU.d[5], m68k_read16(sp + 10));
        return resume(22, cond_le() ? 0x1a2d4 : 0x1a49a);
    case 0x1a49a:
        m68k_write8(CPU.a[4], add8(m68k_read8(CPU.a[4]), 1));
        return resume(12, 0x1a49c);
    case 0x1a49c:
        byte(0, m68k_read8(CPU.a[4]));
        cmp8(CPU.d[0], m68k_read8(CPU.a[3]));
        return resume(26, cond_lt() ? 0x1a17e : 0x1a4a4);
    case 0x1a4a4:
        result(0);
        m68k_write8(CPU.a[3], 0);
        return resume(16, 0x1a4a8);
    case 0x1a4a8:
        CPU.a[7] += 16;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}

/* A potential normal patch gets one more search for thick spice in
 * the two rings around it. The ROM supplies 24 pairs of word offsets. */
static uint32_t nearby_thick_spice(void) {
    switch (m68k_cur_block) {
    case THICK_SEARCH:
        save(CPU.a[3]);
        save(CPU.a[2]);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        word(3, m68k_read16(CPU.a[7] + 24));
        CPU.a[2] = 0x714f2;
        CPU.d[4] = 24;
        flags_logic32(24);
        return resume(92, 0x1a4c2);
    case 0x1a4c2:
        word(5, add16(CPU.d[3], m68k_read16(CPU.a[2])));
        word(5, add16(CPU.d[5], m68k_read16(CPU.a[2] + 2)));
        CPU.a[2] += 4;
        push_word(CPU.d[5]);
        return call(58, 0x5798, 0x1a4d0);
    case 0x1a4d0:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x1a50a : 0x1a4d6);
    case 0x1a4d6:
        check_occupied(3, CPU.d[5]);
        return resume(74, CPU.z ? 0x1a4ea : 0x1a50a);
    case 0x1a4ea:
        compare_icon(3, THICK_INTERIOR);
        return resume(42, CPU.z ? 0x1a50a : 0x1a4f6);
    case 0x1a4f6:
        push_word(CPU.d[5]);
        return call(38, 0x57e6, 0x1a4fe);
    case 0x1a4fe:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], 9);
        return resume(38, CPU.z ? 0x1a506 : 0x1a50a);
    case 0x1a506:
        move_word(0, CPU.d[5]);
        return resume(14, 0x1a512);
    case 0x1a50a:
        move_word(4, sub16(CPU.d[4], 1));
        return resume(22, cond_gt() ? 0x1a4c2 : 0x1a510);
    case 0x1a510:
        result(0);
        return resume(8, 0x1a512);
    case 0x1a512:
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

native_fn spice_search_lookup(uint32_t pc) {
    if (pc >= 0x1a2d4 && pc <= 0x1a486) return perimeter;
    if (pc >= 0x1a146 && pc <= 0x1a4a8) return search_spice;
    if (pc >= THICK_SEARCH && pc <= 0x1a512) return nearby_thick_spice;
    return NULL;
}
