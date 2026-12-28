/* Building EMC callbacks and their shared world-state operations. */
#include "unit_internal.h"

enum {
    ALLIED_HARVEST = 0xffc09e, OTHER_HARVEST = 0xffc0a0, HARVEST_LIMIT = 65000,
    MIN_STORAGE = 0xffc054, HOUSE_SIZE = 70
};

/* BUILD[2]. The building accepts a unit handle only if the unit also
 * points back to the building. Otherwise discard both old links. */
static uint32_t check_unit_link(void) {
    switch (m68k_cur_block) {
    case 0xc65e:
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        slot_word(2);
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        push_word(m68k_read16(CPU.a[0] + OBJECT_ID));
        return call(126, 0x2e17c, 0xc676);
    case 0xc676:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(76, 0x23df2, 0xc686);
    case 0xc686:
        word(4, CPU.d[0]);
        slot_word(CPU.d[4]);
        return call(40, 0x2e38c, 0xc690);
    case 0xc690:
        CPU.a[2] = CPU.a[0];
        slot_long(CPU.a[2]);
        return call(44, 0x23df2, 0xc69a);
    case 0xc69a:
        cmp16(CPU.d[0], CPU.d[3]);
        return resume(14, CPU.z ? 0xc69e : 0xc6a2);
    case 0xc69e:
        move_word(0, CPU.d[4]);
        return resume(14, 0xc6b8);
    case 0xc6a2:
        slot_long(CPU.a[2]);
        return call(40, 0x23e04, 0xc6aa);
    case 0xc6aa:
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(56, 0x23e04, 0xc6b6);
    case 0xc6b6:
        result(0);
        return resume(8, 0xc6b8);
    case 0xc6b8:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* BUILD[4]. -2 derives state 0, 1 or 2 from the occupant and timer.
 * Any other argument passes straight through to the state setter. */
static uint32_t change_state(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xc7cc:
        push_long(CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 8);
        word(1, unit_argument(CPU.a[2]));
        cmp16(CPU.d[1], 0xfffe);
        return resume(86, CPU.z ? 0xc7e4 : 0xc802);
    case 0xc7e4:
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        cmp8(m68k_read8(CPU.a[0] + LINKED_UNIT), 0xff);
        return resume(50, CPU.z ? 0xc800 : 0xc7f2);
    case 0xc7f2:
        flags_logic16(m68k_read16(CPU.a[0] + 0x56));
        return resume(22, CPU.z ? 0xc7fc : 0xc7f8);
    case 0xc7f8: case 0xc7fc: case 0xc800:
        CPU.d[1] = pc == 0xc800 ? 0 : (pc == 0xc7f8 ? 1 : 2);
        flags_logic32(CPU.d[1]);
        return resume(pc == 0xc800 ? 8 : 18, 0xc802);
    case 0xc802:
        push_word(CPU.d[1]);
        push_long(m68k_read32(CURRENT_BUILDING));
        return call(68, 0xfa0e, 0xc810);
    case 0xc810:
        CPU.a[7] += 6;
        result(0);
        CPU.a[2] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* $00EF22 repaints the occupied cells from the footprint table. The
 * building number in a map cell is one-based. Clear the overlay for
 * indices below 20 and for index 33, retaining the ground graphic. */
static uint32_t refresh_footprint(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xef22:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 8;
        CPU.a[0] = m68k_read32(CPU.a[7] + 28);
        result(CPU.a[0]);
        return resume(90, CPU.z ? 0xef30 : 0xef34);
    case 0xef30: case 0xef40: case 0xef50:
        return resume(10, 0xf052);
    case 0xef34:
        test_word_bit(CPU.a[0] + OBJECT_FLAGS, 1);
        return resume(38, CPU.z ? 0xef40 : 0xef44);
    case 0xef44:
        test_word_bit(CPU.a[0] + OBJECT_FLAGS, 4);
        return resume(38, CPU.z ? 0xef54 : 0xef50);
    case 0xef54: {
        CPU.a[2] = building_type(CPU.a[0]);
        uint16_t shape = m68k_read16(CPU.a[2] + FOOTPRINT);
        word(2, shape * 2);
        CPU.a[3] = FOOTPRINT_CELLS + sx16(shape * 18);
        CPU.a[1] = FOOTPRINT_SIZES;
        word(0, add16(shape, shape));
        word(4, m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(202, 0xf046);
    }
    case 0xef90: {
        uint16_t delta = m68k_read16(CPU.a[3]);
        CPU.a[3] += 2;
        uint32_t building = CPU.a[0];
        uint16_t tile = position_tile(m68k_read32(building + POSITION)) + delta;
        word(1, tile);
        CPU.a[1] = m68k_read32(TILE_MAP);
        uint32_t cell = CPU.a[1] + sx16(tile) * 4;
        uint8_t owner = m68k_read8(building + HOUSE);
        m68k_write8(cell + 2, (m68k_read8(cell + 2) & 0xf8) | owner | 0x20);
        m68k_write8(cell + 3, m68k_read16(building + OBJECT_ID) + 1);
        CPU.d[2] = 9;
        CPU.d[0] = lsl32(sx16(tile), 2);
        word(0, lsr16(m68k_read16(cell), 9));
        cmp16(CPU.d[0], 33);
        return resume(530, CPU.z ? 0xf034 : 0xf01e);
    }
    case 0xf01e:
        CPU.d[0] = sx16(CPU.d[1]) * 4;
        word(0, lsr16(m68k_read16(CPU.a[1] + CPU.d[0]), CPU.d[2] & 63) & 127);
        cmp16(CPU.d[0], 20);
        return resume(86, CPU.c ? 0xf034 : 0xf044);
    case 0xf034: {
        CPU.d[1] = lsl32(sx16(CPU.d[1]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        uint32_t cell = CPU.a[1] + CPU.d[1];
        uint16_t ground = m68k_read16(cell) & 511;
        m68k_write16(cell, ground);
        flags_logic16(ground);
        return resume(62, 0xf044);
    }
    case 0xf044:
        word(3, add16(CPU.d[3], 1));
        return resume(8, 0xf046);
    case 0xf046:
        cmp16(CPU.d[3], CPU.d[4]);
        return resume(14, cond_lt() ? 0xef90 : 0xf04c);
    case 0xf04c: {
        uint32_t addr = CPU.a[0] + OBJECT_FLAGS;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 16);
        m68k_write8(addr, flags | 16);
        return resume(20, 0xf052);
    }
    case 0xf052:
        CPU.a[7] += 8;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* $02291E. House records form a dense array. Return NULL for an
 * inactive slot. The final ADD.L leaves the carry from 64*i + 6*i. */
static uint32_t house_record(void) {
    uint32_t pc = m68k_cur_block;
    if (pc == 0x22956) {
        CPU.a[0] = 0;
        return return_to_caller(24);
    }
    uint32_t id = sx16(m68k_read16(CPU.a[7] + 4));
    CPU.d[2] = id * 6;
    CPU.d[0] = add32(id * (HOUSE_SIZE - 6), CPU.d[2]);
    if (pc == 0x22940) {
        CPU.a[0] += CPU.d[0];
        return return_to_caller(92);
    }
    CPU.a[0] = m68k_read32(HOUSE_TABLE);
    move_word(0, m68k_read16(CPU.a[0] + CPU.d[0] + OBJECT_FLAGS));
    CPU.z = !(CPU.d[0] & 1);
    return resume(120, CPU.z ? 0x22956 : 0x22940);
}
/* BUILD[21]. A refinery processes up to three units of spice per
 * step, scaled by current health. D3 is the amount and D4 its value.
 * Statistics use a 16-bit add followed by a cap. Credits have their
 * own 32-bit cap, the larger of storage and the scenario minimum. */
static uint32_t refine_spice(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t building = CPU.a[2], unit = CPU.a[3], house = CPU.a[4];
    switch (pc) {
    case 0xd068:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CURRENT_BUILDING);
        cmp8(m68k_read8(CPU.a[2] + LINKED_UNIT), 0xff);
        return resume(126, CPU.z ? 0xd1d2 : 0xd07e);
    case 0xd07e:
        word(0, sx8(m68k_read8(building + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(52, 0x43656, 0xd08c);
    case 0xd08c:
        CPU.a[3] = CPU.a[0];
        slot_word(m68k_read16(building + HIT_POINTS));
        CPU.a[0] = m68k_read32(BUILDING_TYPE_INFO);
        push_word(m68k_read16(CPU.a[0] + MAX_HIT_POINTS));
        return call(86, 0x199f6, 0xd0a2);
    case 0xd0a2:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_word(3);
        return call(66, 0x199d8, 0xd0b0);
    case 0xd0b0:
        CPU.a[7] += 2;
        CPU.d[3] = (uint16_t)CPU.d[0];
        CPU.d[0] = sx8(m68k_read8(unit + AMOUNT));
        cmp32(CPU.d[3], CPU.d[0]);
        return resume(68, cond_ge() ? 0xd0cc : 0xd0c6);
    case 0xd0c6: case 0xd0e0:
        CPU.d[0] = (uint16_t)CPU.d[3];
        flags_logic16(CPU.d[0]);
        return resume(22, pc == 0xd0c6 ? 0xd0d2 : 0xd0e8);
    case 0xd0cc:
        move_word(0, sx8(m68k_read8(unit + AMOUNT)));
        return resume(16, 0xd0d2);
    case 0xd0d2:
        word(3, CPU.d[0]);
        flags_logic8(m68k_read8(unit + AMOUNT));
        return resume(26, CPU.z ? 0xd0ea : 0xd0da);
    case 0xd0da:
        cmp16(CPU.d[3], 1);
        return resume(22, cond_ls() ? 0xd0e6 : 0xd0e0);
    case 0xd0e6:
        result(1);
        return resume(8, 0xd0e8);
    case 0xd0e8:
        move_word(3, CPU.d[0]);
        return resume(4, 0xd0ea);
    case 0xd0ea:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0xd1cc : 0xd0f0);
    case 0xd0f0:
        CPU.d[4] = 7;
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(50, CPU.z ? 0xd110 : 0xd100);
    case 0xd100:
        return call(28, 0x4396, 0xd106);
    case 0xd106:
        word(0, CPU.d[0] & 3);
        word(4, sub16(CPU.d[4] + CPU.d[0], 1));
        return resume(28, 0xd110);
    case 0xd110:
        CPU.d[4] = (uint32_t)(uint16_t)CPU.d[3] * (uint16_t)CPU.d[4];
        slot_word(m68k_read16(PLAYER_HOUSE));
        word(0, sx8(m68k_read8(building + HOUSE)));
        push_word(CPU.d[0]);
        return call(144, 0x23720, 0xd126);
    case 0xd126:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xd152 : 0xd12c);
    case 0xd12c: case 0xd152: {
        uint32_t stat = pc == 0xd12c ? ALLIED_HARVEST : OTHER_HARVEST;
        CPU.d[0] = 0;
        uint16_t total = add16(m68k_read16(stat), CPU.d[4]);
        m68k_write16(stat, total);
        cmp16(total, HARVEST_LIMIT);
        return resume(58, pc + (CPU.c ? 18 : 26));
    }
    case 0xd13e: case 0xd164:
        move_word(0, m68k_read16(pc == 0xd13e ? ALLIED_HARVEST : OTHER_HARVEST));
        return resume(26, pc + 12);
    case 0xd146: case 0xd16c:
        move_word(0, HARVEST_LIMIT);
        return resume(8, pc + 4);
    case 0xd14a: case 0xd170:
        m68k_write16(pc == 0xd14a ? ALLIED_HARVEST : OTHER_HARVEST, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(pc == 0xd14a ? 26 : 16, 0xd176);
    case 0xd176:
        word(0, sx8(m68k_read8(building + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0xd184);
    case 0xd184:
        CPU.a[4] = CPU.a[0];
        CPU.d[0] = m68k_read32(CPU.a[4] + HOUSE_STORAGE);
        cmp32(CPU.d[0], m68k_read32(MIN_STORAGE));
        return resume(52, cond_ls() ? 0xd198 : 0xd192);
    case 0xd192: case 0xd198:
        result(m68k_read32(pc == 0xd192 ? house + HOUSE_STORAGE : MIN_STORAGE));
        return resume(pc == 0xd192 ? 26 : 20, 0xd19e);
    case 0xd19e: {
        CPU.d[5] = CPU.d[0];
        CPU.d[0] = (uint16_t)CPU.d[4];
        CPU.a[0] = house + HOUSE_CREDITS;
        uint32_t total = add32(m68k_read32(CPU.a[0]), CPU.d[0]);
        m68k_write32(CPU.a[0], total);
        cmp32(CPU.d[5], total);
        return resume(72, CPU.c ? 0xd1ae : 0xd1b2);
    }
    case 0xd1ae:
        m68k_write32(house + HOUSE_CREDITS, CPU.d[5]);
        flags_logic32(CPU.d[5]);
        return resume(16, 0xd1b2);
    case 0xd1b2: {
        uint8_t left = sub8(m68k_read8(unit + AMOUNT), CPU.d[3]);
        m68k_write8(unit + AMOUNT, left);
        flags_logic8(left);
        return resume(34, CPU.z ? 0xd1bc : 0xd1c2);
    }
    case 0xd1bc: {
        uint8_t flags = m68k_read8(unit + OBJECT_FLAGS);
        CPU.z = !(flags & 1);
        m68k_write8(unit + OBJECT_FLAGS, flags & ~1);
        return resume(22, 0xd1c2);
    }
    case 0xd1c2:
        m68k_write16(building + 0x14, 6);
        result(1);
        return resume(34, 0xd1e2);
    case 0xd1cc: case 0xd1d2:
        slot_word(pc == 0xd1cc ? 2 : 0);
        return resume(pc == 0xd1cc ? 22 : 12, 0xd1d6);
    case 0xd1d6:
        push_long(building);
        return call(42, 0xfa0e, 0xd1de);
    case 0xd1de:
        CPU.a[7] += 4;
        result(0);
        return resume(24, 0xd1e2);
    case 0xd1e2:
        CPU.a[7] += 4;
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(92);
    default: abort();
    }
}

native_fn building_lookup(uint32_t pc) {
    if (pc >= 0xc65e && pc <= 0xc6b8) return check_unit_link;
    if (pc >= 0xc7cc && pc <= 0xc810) return change_state;
    if (pc >= 0xd068 && pc <= 0xd1e2) return refine_spice;
    if (pc >= 0xef22 && pc <= 0xf052) return refresh_footprint;
    if (pc == 0x2291e || pc == 0x22940 || pc == 0x22956) return house_record;
    return NULL;
}
