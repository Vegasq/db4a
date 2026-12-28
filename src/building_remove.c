/* The active building array and the target lists have different
 * membership rules. Removing a building updates both, then the house
 * recomputes availability and any type-specific totals. */
#include "unit_internal.h"

enum {
    COUNT = 0xffd318, ACTIVE = 0xffd31c, COUNTS = 0x4a9f2,
    TARGET_NODE = 0x60, TRACKED = 0xffc578, SECONDARY = 0xffc57c
};

/* $00DE04. Erase an eligible overlay at the footprint's anchor. */
static uint32_t clear_overlay(void) {
    switch (m68k_cur_block) {
    case 0xde04: {
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        uint32_t b = CPU.a[2];
        CPU.d[3] = position_tile(m68k_read32(b + POSITION));
        word(1, CPU.d[3]);
        word(3, lsl16(sx8(m68k_read8(b + OBJECT_TYPE)), 2));
        CPU.a[1] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[3]));
        uint16_t layout = m68k_read16(CPU.a[1] + FOOTPRINT);
        word(1, CPU.d[1] + m68k_read16(0x6b9fc + sx16(layout * 2)));
        CPU.d[3] = sx16(CPU.d[1]) * 4;
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.d[2] = 9;
        word(3, lsr16(m68k_read16(CPU.a[0] + CPU.d[3]), 9) & 127);
        test_word_bit(b + OBJECT_FLAGS2, 16);
        return resume(420, CPU.z ? 0xde9a : 0xde72);
    }
    case 0xde72:
        flags_logic16(CPU.d[3]);
        return resume(14, cond_le() ? 0xde9a : 0xde76);
    case 0xde76:
        CPU.d[3] = sx16(CPU.d[3]);
        CPU.d[0] = m68k_read16(0xffc224);
        cmp32(CPU.d[3], CPU.d[0]);
        return resume(44, cond_ge() ? 0xde9a : 0xde84);
    case 0xde84: {
        CPU.d[0] = lsl32(sx16(CPU.d[1]), 2);
        uint32_t addr = CPU.a[0] + CPU.d[0];
        m68k_write16(addr, m68k_read16(addr) & 511);
        push_word(CPU.d[1]);
        return call(84, 0x5ede, 0xde98);
    }
    case 0xde98:
        CPU.a[7] += 2;
        return resume(16, 0xde9a);
    case 0xde9a:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

static uint32_t release_building(void) {
    uint32_t building = CPU.a[2];
    switch (m68k_cur_block) {
    case 0xba52:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        save(0xffc1c8);
        save(CPU.a[2] + 0x16);
        return call(140, 0x16e78, 0xba6a);
    case 0xba6a: {
        CPU.a[7] += 8;
        CPU.d[0] = sx8(m68k_read8(building + HOUSE)) * 4;
        CPU.a[3] = m68k_read32(COUNTS + CPU.d[0]);
        word(0, sx8(m68k_read8(building + OBJECT_TYPE)));
        uint32_t addr = CPU.a[3] + sx16(CPU.d[0]);
        m68k_write8(addr, sub8(m68k_read8(addr), 1));
        push_long(building);
        return call(166, 0xde04, 0xba92);
    }
    case 0xba92:
        CPU.a[7] += 4;
        push_word(m68k_read16(building + TARGET_NODE));
        return call(62, 0x20736, 0xba9e);
    case 0xba9e:
        CPU.a[7] += 2;
        m68k_write16(building + TARGET_NODE, 0);
        CPU.d[3] = 0;
        m68k_write16(building + OBJECT_FLAGS, 0);
        CPU.a[3] = ACTIVE;
        CPU.a[4] = ACTIVE + 4;
        result(4);
        return resume(102, 0xbaf0);
    case 0xbaba:
        cmp32(building, m68k_read32(CPU.a[3]));
        return resume(24, CPU.z ? 0xbabe : 0xbaea);
    case 0xbabe: {
        uint16_t count = sub16(m68k_read16(COUNT), 1);
        m68k_write16(COUNT, count);
        cmp16(CPU.d[3], count);
        return resume(46, cond_ge() ? 0xbaea : 0xbacc);
    }
    case 0xbacc:
        CPU.d[3] = sx16(CPU.d[3]);
        CPU.d[0] = lsl32(sx16(m68k_read16(COUNT)) - CPU.d[3], 2);
        push_long(CPU.d[0]);
        push_long(CPU.a[4]);
        push_long(CPU.a[3]);
        return call(118, 0x49db0, 0xbae6);
    case 0xbae6:
        CPU.a[7] += 12;
        return resume(16, 0xbaea);
    case 0xbaea:
        CPU.a[3] += 4;
        CPU.a[4] += 4;
        word(3, add16(CPU.d[3], 1));
        return resume(40, 0xbaf0);
    case 0xbaf0:
        cmp16(CPU.d[3], m68k_read16(COUNT));
        return resume(26, cond_lt() ? 0xbaba : 0xbaf8);
    case 0xbaf8:
        CPU.d[3] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(60);
    default: abort();
    }
}
/* $00F71A. Clear each occupied cell and begin a tile animation.
 * Record the old type and origin in the first empty house slot. */
static uint32_t remove_building(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0xf71a:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 36);
        result(CPU.a[2]);
        return resume(114, CPU.z ? 0xf728 : 0xf72c);
    case 0xf728: case 0xf89e: case 0xf8ae: case 0xf8be:
        return resume(10, 0xf8ce);
    case 0xf72c:
        slot_long(b);
        return call(40, 0x9a08, 0xf734);
    case 0xf734: {
        CPU.d[5] = position_tile(m68k_read32(b + POSITION));
        uint16_t layout = m68k_read16(building_type(b) + FOOTPRINT);
        word(6, layout);
        CPU.a[3] = FOOTPRINT_CELLS + sx16(18 * layout);
        CPU.d[3] = 0;
        word(0, add16(layout, layout));
        CPU.a[4] = FOOTPRINT_SIZES + sx16(CPU.d[0]);
        CPU.d[2] = 0;
        CPU.d[1] = 5;
        flags_logic32(5);
        return resume(332, 0xf7b2);
    }
    case 0xf78e: {
        uint16_t tile = CPU.d[5] + m68k_read16(CPU.a[3]);
        CPU.a[3] += 2;
        CPU.d[0] = CPU.d[4] = sx16(tile) * 4;
        CPU.a[1] = m68k_read32(TILE_MAP);
        uint32_t cell = CPU.a[1] + CPU.d[0];
        m68k_write8(cell + 2, m68k_read8(cell + 2) & ~(1u << (CPU.d[1] & 7)));
        m68k_write8(cell + 3, CPU.d[2]);
        word(3, add16(CPU.d[3], 1));
        return resume(138, 0xf7b2);
    }
    case 0xf7b2:
        cmp16(CPU.d[3], m68k_read16(CPU.a[4]));
        return resume(18, cond_lt() ? 0xf78e : 0xf7b6);
    case 0xf7b6:
        slot_word(0);
        push_word(CPU.d[6]);
        push_word(CPU.d[5]);
        push_word(0);
        CPU.a[1] = 0x6bbf2;
        word(6, add16(CPU.d[6], CPU.d[6]));
        push_word(m68k_read16(CPU.a[1] + sx16(CPU.d[6])));
        return call(118, 0xae58, 0xf7d4);
    case 0xf7d4:
        CPU.a[7] += 8;
        cmp32(b, m68k_read32(TRACKED));
        return resume(48, CPU.z ? 0xf7de : 0xf7e6);
    case 0xf7de: case 0xf7ee:
        result(0);
        m68k_write32(pc == 0xf7de ? TRACKED : SECONDARY, 0);
        return resume(28, pc + 8);
    case 0xf7e6:
        cmp32(b, m68k_read32(SECONDARY));
        return resume(32, CPU.z ? 0xf7ee : 0xf7f6);
    case 0xf7f6:
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0xf804);
    case 0xf804:
        CPU.d[3] = 0;
        CPU.a[4] = CPU.a[0] + 0x32;
        CPU.a[3] = CPU.a[0] + 0x34;
        CPU.a[0] = 5;
        CPU.d[1] = 0xff000000;
        flags_logic32(CPU.d[1]);
        return resume(64, 0xf81a);
    case 0xf81a:
        flags_logic16(m68k_read16(CPU.a[4]));
        return resume(18, CPU.z ? 0xf81e : 0xf844);
    case 0xf81e: {
        m68k_write16(CPU.a[4], sx8(m68k_read8(b + OBJECT_TYPE)));
        uint32_t pos = m68k_read32(b + POSITION);
        CPU.d[2] = (pos >> 8) & 255;
        CPU.d[0] = add16(((pos & CPU.d[1]) >> 18), CPU.d[2]);
        m68k_write16(CPU.a[3], CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(150, 0xf84e);
    }
    case 0xf844:
        CPU.a[4] += 4;
        CPU.a[3] += 4;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], CPU.a[0]);
        return resume(54, cond_lt() ? 0xf81a : 0xf84e);
    case 0xf84e: case 0xf856:
        slot_long(b);
        return call(40, pc == 0xf84e ? 0xba52 : 0x10cdc, pc + 8);
    case 0xf85e:
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0xfa28, 0xf86c);
    case 0xf86c:
        push_long(CPU.d[0]);
        word(0, sx8(m68k_read8(b + HOUSE)));
        push_word(CPU.d[0]);
        return call(68, 0x2291e, 0xf87c);
    case 0xf87c:
        CPU.a[7] += 2;
        m68k_write32(CPU.a[0] + 14, restore());
        byte(0, m68k_read8(b + OBJECT_TYPE));
        cmp8(CPU.d[0], 9);
        return resume(74, CPU.z ? 0xf8c0 : 0xf88c);
    case 0xf88c: case 0xf892:
        cmp8(CPU.d[0], pc == 0xf88c ? 12 : 17);
        return resume(22, CPU.z ? 0xf8b0 : pc + 6);
    case 0xf898:
        cmp8(CPU.d[0], 18);
        return resume(22, CPU.z ? 0xf8a0 : 0xf89e);
    case 0xf8a0: case 0xf8b0: case 0xf8c0:
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, pc == 0xf8a0 ? 0x1a7fa : pc == 0xf8b0 ? 0x235de : 0x1048c, pc + 14);
    case 0xf8ce:
        CPU.a[7] += 4;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(100);
    default: abort();
    }
}

native_fn building_remove_lookup(uint32_t pc) {
    if (pc >= 0xba52 && pc <= 0xbaf8) return release_building;
    if (pc >= 0xde04 && pc <= 0xde9a) return clear_overlay;
    if (pc >= 0xf71a && pc <= 0xf8ce) return remove_building;
    return NULL;
}
