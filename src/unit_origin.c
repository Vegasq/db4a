/* Object iteration, UNIT[50] and origin selection for UNIT[0] selector 6. */
#include "unit_internal.h"

enum {
    BUILDING_SEARCH = 0xffd310, UNIT_SEARCH = 0xffdcb4,
    LIST_COUNT = 8, LIST_ENTRIES = 12,
    INCLUDE_HIDDEN = 0xffc148, SEARCH_HOUSE = 0, SEARCH_TYPE = 2, SEARCH_INDEX = 4
};

/* Both routines save the same six registers with MOVEM. */
static void save_search(void) {
    for (int r = 4; r >= 2; r--) save(CPU.a[r]);
    for (int r = 5; r >= 3; r--) save(CPU.d[r]);
}

static uint32_t finish_search(unsigned cycles) {
    for (int r = 3; r <= 5; r++) CPU.d[r] = restore();
    for (int r = 2; r <= 4; r++) CPU.a[r] = restore();
    return return_to_caller(cycles);
}

/* Building ($00B850) and unit ($04321C) searches have identical
 * block offsets, registers and cycle costs. Both advance at +2A.
 * A null cursor uses the pool's own iterator, while explicit cursors
 * still scan that pool's count and array. Type and house -1 match all. */
static uint32_t find_object(void) {
    bool units = m68k_cur_block >= 0x4321c;
    uint32_t base = units ? 0x4321c : 0xb850;
    uint32_t pool = units ? UNIT_SEARCH : BUILDING_SEARCH;
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block - base) {
    case 0x00:
        CPU.a[0] = m68k_read32(sp + 4);
        result(CPU.a[0]);
        return resume(30, base + (CPU.z ? 0x08 : 0x0e));
    case 0x08:
        CPU.a[0] = pool;
        return resume(20, base + 0x0e);
    case 0x0e:
        m68k_write16(CPU.a[0] + SEARCH_HOUSE, m68k_read16(sp + 8));
        m68k_write16(CPU.a[0] + SEARCH_TYPE, m68k_read16(sp + 10));
        m68k_write16(CPU.a[0] + SEARCH_INDEX, 0xffff);
        push_long(CPU.a[0]);
        return call(94, base + 0x2a, base + 0x26);
    case 0x26:
        CPU.a[7] += 4;
        return return_to_caller(32);
    case 0x2a:
        save_search();
        CPU.a[2] = m68k_read32(sp + 4);
        result(CPU.a[2]);
        return resume(90, base + (CPU.z ? 0x36 : 0x3c));
    case 0x36:
        CPU.a[2] = pool;
        return resume(20, base + 0x3c);
    case 0x3c:
        word(4, m68k_read16(CPU.a[2] + SEARCH_HOUSE));
        word(3, m68k_read16(CPU.a[2] + SEARCH_TYPE));
        word(5, m68k_read16(CPU.a[2] + SEARCH_INDEX));
        cmp16(CPU.d[5], m68k_read16(pool + LIST_COUNT));
        return resume(58, base + (cond_ge() ? 0x50 : 0x4e));
    case 0x4e:
        word(5, add16(CPU.d[5], 1));
        return resume(8, base + 0x50);
    case 0x50:
        word(0, lsl16(CPU.d[5], 2));
        CPU.a[4] = pool + LIST_ENTRIES + sx16(CPU.d[0]);
        CPU.d[2] = CPU.a[1] = UINT32_MAX;
        CPU.d[1] = 2;
        flags_logic32(2);
        return resume(80, base + 0xa2);
    case 0x66:
        CPU.a[3] = m68k_read32(CPU.a[4]);
        CPU.d[0] = m68k_read16(CPU.a[3] + OBJECT_FLAGS);
        flags_logic16(CPU.d[0]);
        CPU.z = !(CPU.d[0] & (1u << (CPU.d[1] & 31)));
        return resume(48, base + (CPU.z ? 0x7a : 0x72));
    case 0x72:
        flags_logic16(m68k_read16(INCLUDE_HIDDEN));
        return resume(26, base + (CPU.z ? 0x9e : 0x7a));
    case 0x7a:
        cmp16(CPU.d[4], CPU.a[1]);
        return resume(14, base + (CPU.z ? 0x88 : 0x7e));
    case 0x7e:
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        cmp16(CPU.d[0], CPU.d[4]);
        return resume(30, base + (CPU.z ? 0x88 : 0x9e));
    case 0x88:
        cmp16(CPU.d[3], CPU.d[2]);
        return resume(14, base + (CPU.z ? 0x96 : 0x8c));
    case 0x8c:
        word(0, sx8(m68k_read8(CPU.a[3] + OBJECT_TYPE)));
        cmp16(CPU.d[0], CPU.d[3]);
        return resume(30, base + (CPU.z ? 0x96 : 0x9e));
    case 0x96:
        m68k_write16(CPU.a[2] + SEARCH_INDEX, CPU.d[5]);
        flags_logic16(CPU.d[5]);
        CPU.a[0] = CPU.a[3];
        return resume(26, base + 0xb0);
    case 0x9e:
        CPU.a[4] += 4;
        word(5, add16(CPU.d[5], 1));
        return resume(24, base + 0xa2);
    case 0xa2:
        cmp16(CPU.d[5], m68k_read16(pool + LIST_COUNT));
        return resume(26, base + (cond_lt() ? 0x66 : 0xaa));
    case 0xaa:
        m68k_write16(CPU.a[2] + SEARCH_INDEX, CPU.d[5]);
        flags_logic16(CPU.d[5]);
        CPU.a[0] = 0;
        return resume(20, base + 0xb0);
    case 0xb0:
        return finish_search(76);
    default: abort();
    }
}

/* $048DAE. Most units remember their current tile. Type 16 searches for
 * a type 12 building of its own house. Pass one requires +$5C == 1,
 * pass two accepts any matching building. A4 is the best match and D4
 * holds the distance (zero also means no minimum yet). D5 records whether
 * there was already an origin before the search. */
static uint32_t refresh_origin(void) {
    uint32_t sp = CPU.a[7], pc = m68k_cur_block;
    switch (pc) {
    case 0x48dae:
        save_search();
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(sp + 4);
        flags_logic16(m68k_read16(CPU.a[2] + ORIGIN));
        return resume(114, CPU.z ? 0x48dbe : 0x48dc2);
    case 0x48dbe: case 0x48dc2:
        result(pc == 0x48dc2);
        return resume(pc == 0x48dbe ? 18 : 8, 0x48dc4);
    case 0x48dc4:
        word(5, CPU.d[0]);
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 16);
        return resume(34, CPU.z ? 0x48dd0 : 0x48e7a);
    case 0x48dd0: case 0x48e26: {
        bool first = pc == 0x48dd0;
        if (first) CPU.a[4] = CPU.d[4] = 0;
        m68k_write16(sp, 12);
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        push_word(CPU.d[0]);
        if (!first) CPU.d[0] = 0;
        push_long(0);
        return call(first ? 96 : 88, 0xb850, first ? 0x48de8 : 0x48e3c);
    }
    case 0x48de8: case 0x48e3c:
        CPU.a[7] += 6;
        return resume(26, pc == 0x48de8 ? 0x48e1c : 0x48e68);
    case 0x48dec:
        cmp16(m68k_read16(CPU.a[3] + 0x5c), 1);
        return resume(30, CPU.z ? 0x48df4 : 0x48e12);
    case 0x48df4: case 0x48e40:
        m68k_write32(sp, m68k_read32(CPU.a[3] + POSITION));
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(78, 0x115ce, pc == 0x48df4 ? 0x48e02 : 0x48e4e);
    case 0x48e02: case 0x48e4e:
        CPU.a[7] += 4;
        word(3, CPU.d[0]);
        flags_logic16(CPU.d[4]);
        return resume(34, pc + (CPU.z ? 12 : 8));
    case 0x48e0a: case 0x48e56:
        cmp16(CPU.d[3], CPU.d[4]);
        return resume(14, pc + (cond_ge() ? 8 : 4));
    case 0x48e0e: case 0x48e5a:
        move_word(4, CPU.d[3]);
        CPU.a[4] = CPU.a[3];
        return resume(8, pc + 4);
    case 0x48e12: case 0x48e5e:
        result(0);
        m68k_write32(sp, 0);
        return call(48, 0xb87a, pc + 10);
    case 0x48e1c: case 0x48e68:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        if (pc == 0x48e1c) return resume(18, CPU.z ? 0x48e22 : 0x48dec);
        return resume(18, CPU.z ? 0x48e6e : 0x48e40);
    case 0x48e22:
        result(CPU.a[4]);
        return resume(14, CPU.z ? 0x48e26 : 0x48e6e);
    case 0x48e6e:
        result(CPU.a[4]);
        return resume(14, CPU.z ? 0x48eaa : 0x48e72);
    case 0x48e72:
        m68k_write16(sp, 2);
        push_word(m68k_read16(CPU.a[4] + OBJECT_ID));
        return resume(36, 0x48e9e);
    case 0x48e7a: {
        m68k_write16(sp, 3);
        uint32_t position = m68k_read32(CPU.a[2] + POSITION);
        CPU.d[2] = (position >> 8) & 255;
        CPU.d[0] = add16((position >> 24) * 64, CPU.d[2]);
        push_word(CPU.d[0]);
        return resume(146, 0x48e9e);
    }
    case 0x48e9e:
        return call(28, 0x2e17c, 0x48ea4);
    case 0x48ea4:
        CPU.a[7] += 2;
        m68k_write16(CPU.a[2] + ORIGIN, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(28, 0x48eaa);
    case 0x48eaa:
        move_word(0, CPU.d[5]);
        CPU.a[7] += 4;
        return finish_search(96);
    default: abort();
    }
}

/* UNIT[37] returns the first matching building with no link and both
 * state words clear. It searches only the current unit's house. */
static uint32_t available_building(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x45a16:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(sp + 4);
        word(3, unit_argument(CPU.a[2]));
        m68k_write16(CPU.a[7], CPU.d[3]);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        push_word(sx8(m68k_read8(CPU.a[0] + HOUSE)));
        result(0);
        push_long(0);
        return call(198, 0xb850, 0x45a46);
    case 0x45a46:
        CPU.a[7] += 6;
        return resume(26, 0x45a78);
    case 0x45a4a:
        flags_logic16(m68k_read16(CPU.a[2] + 0x5c));
        return resume(22, CPU.z ? 0x45a50 : 0x45a6e);
    case 0x45a50:
        cmp8(m68k_read8(CPU.a[2] + LINKED_UNIT), 0xff);
        return resume(30, CPU.z ? 0x45a58 : 0x45a6e);
    case 0x45a58:
        flags_logic16(m68k_read16(CPU.a[2] + OBJECT_LINK));
        return resume(22, CPU.z ? 0x45a5e : 0x45a6e);
    case 0x45a5e:
        m68k_write16(sp, 2);
        push_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        return call(54, 0x2e17c, 0x45a6a);
    case 0x45a6a:
        CPU.a[7] += 6;
        return resume(26, 0x45a82);
    case 0x45a6e:
        result(0);
        m68k_write32(sp, 0);
        return call(48, 0xb87a, 0x45a78);
    case 0x45a78:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x45a7e : 0x45a4a);
    case 0x45a7e:
        result(0);
        CPU.a[7] += 4;
        return resume(24, 0x45a82);
    case 0x45a82:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

/* UNIT[50] uses the default unit iterator, scoped to the script
 * object's house and the type argument on the EMC stack. */
static uint32_t count_units(void) {
    switch (m68k_cur_block) {
    case 0x11212:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        CPU.d[3] = 0;
        slot_word(unit_argument(CPU.a[2]));
        CPU.a[0] = m68k_read32(SCRIPT_OBJECT);
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        push_word(CPU.d[0]);
        push_long(0);
        return call(194, 0x4321c, 0x11240);
    case 0x11240:
        CPU.a[7] += 6;
        return resume(26, 0x11250);
    case 0x11244:
        word(3, add16(CPU.d[3], 1));
        result(0);
        slot_long(0);
        return call(56, 0x43246, 0x11250);
    case 0x11250:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x11256 : 0x11244);
    case 0x11256:
        move_word(0, CPU.d[3]);
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(64);
    default: abort();
    }
}

/* UNIT[51] selects the closest free building of the requested type,
 * changes the unit to action 1, then assigns that building as target. */
static uint32_t move_to_building(void) {
    switch (m68k_cur_block) {
    case 0x45d6e:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        word(3, unit_argument(CPU.a[2]));
        CPU.a[3] = CPU.d[4] = 0;
        slot_word(CPU.d[3]);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        push_word(CPU.d[0]);
        push_long(0);
        return call(222, 0xb850, 0x45da0);
    case 0x45da0:
        CPU.a[7] += 6;
        return resume(26, 0x45de6);
    case 0x45da4:
        flags_logic16(m68k_read16(CPU.a[2] + BUILDING_STATE));
        return resume(22, CPU.z ? 0x45daa : 0x45ddc);
    case 0x45daa:
        cmp8(m68k_read8(CPU.a[2] + LINKED_UNIT), 0xff);
        return resume(30, CPU.z ? 0x45db2 : 0x45ddc);
    case 0x45db2:
        flags_logic16(m68k_read16(CPU.a[2] + OBJECT_LINK));
        return resume(22, CPU.z ? 0x45db8 : 0x45ddc);
    case 0x45db8:
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        slot_long(m68k_read32(CPU.a[0] + POSITION));
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(98, 0x115c2, 0x45dcc);
    case 0x45dcc:
        CPU.a[7] += 4;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], CPU.d[4]);
        return resume(34, cond_lt() ? 0x45dd8 : 0x45dd4);
    case 0x45dd4:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x45dd8 : 0x45ddc);
    case 0x45dd8:
        move_word(4, CPU.d[3]);
        CPU.a[3] = CPU.a[2];
        return resume(8, 0x45ddc);
    case 0x45ddc:
        result(0);
        slot_long(0);
        return call(48, 0xb87a, 0x45de6);
    case 0x45de6:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x45dec : 0x45da4);
    case 0x45dec:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x45e22 : 0x45df0);
    case 0x45df0:
        slot_word(1);
        push_long(m68k_read32(CURRENT_UNIT));
        return call(66, 0x436a0, 0x45dfe);
    case 0x45dfe:
        CPU.a[7] += 4;
        slot_word(2);
        push_word(m68k_read16(CPU.a[3] + OBJECT_ID));
        return call(70, 0x2e17c, 0x45e0c);
    case 0x45e0c:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_long(m68k_read32(CURRENT_UNIT));
        return call(82, 0x47d18, 0x45e1c);
    case 0x45e1c:
        CPU.a[7] += 8;
        result(1);
        return resume(34, 0x45e26);
    case 0x45e22:
        result(0);
        CPU.a[7] += 4;
        return resume(24, 0x45e26);
    case 0x45e26:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn origin_lookup(uint32_t pc) {
    if (pc >= 0x45d6e && pc <= 0x45e26) return move_to_building;
    if ((pc >= 0xb850 && pc <= 0xb900) || (pc >= 0x4321c && pc <= 0x432cc))
        return find_object;
    if (pc >= 0x11212 && pc <= 0x11256) return count_units;
    if (pc >= 0x45a16 && pc <= 0x45a82) return available_building;
    if (pc >= 0x48dae && pc <= 0x48eaa) return refresh_origin;
    return NULL;
}
