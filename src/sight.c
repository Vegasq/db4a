/* Reveal cells within a unit's or building's sight radius. */
#include "unit_internal.h"

/* UNIT[40] uses the shared unit entry at $04870A. BUILD[15] moves
 * the origin to the building's centre before passing its radius. */
static uint32_t object_sight(void) {
    switch (m68k_cur_block) {
    case 0x45a8a:
        push_long(m68k_read32(CURRENT_UNIT));
        return call(58, 0x4870a, 0x45a96);
    case 0x45a96:
        CPU.a[7] += 4;
        result(0);
        return return_to_caller(40);
    case 0x4870a:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x48712 : 0x48714);
    case 0x48712: case 0x48758:
        return return_to_caller(16);
    case 0x48714:
        test_word_bit(CPU.a[0] + OBJECT_FLAGS, 4);
        return resume(38, CPU.z ? 0x48720 : 0x48758);
    case 0x48720:
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x4872e : 0x48758);
    case 0x4872e:
        CPU.a[1] = type_record(CPU.a[0]);
        flags_logic16(m68k_read16(CPU.a[1] + SIGHT_RADIUS));
        return resume(90, CPU.z ? 0x48758 : 0x48746);
    case 0x48746:
        word(1, m68k_read16(CPU.a[1] + SIGHT_RADIUS));
        push_word(CPU.d[1]);
        push_long(m68k_read32(CPU.a[0] + POSITION));
        return call(76, 0x19ffe, 0x48756);
    case 0x48756:
        CPU.a[7] += 6;
        return resume(16, 0x48758);
    case 0xd012:
        push_long(CPU.a[2]);
        CPU.a[2] = m68k_read32(CURRENT_BUILDING);
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(76, CPU.z ? 0xd028 : 0xd062);
    case 0xd028:
        CPU.d[1] = m68k_read32(CPU.a[2] + POSITION);
        CPU.a[0] = building_type(CPU.a[2]);
        word(0, m68k_read16(CPU.a[0] + FOOTPRINT) * 4);
        CPU.d[1] = add32(CPU.d[1], m68k_read32(0x6b930 + sx16(CPU.d[0])));
        CPU.a[1] = m68k_read32(BUILDING_TYPE_INFO);
        push_word(m68k_read16(CPU.a[1] + SIGHT_RADIUS));
        push_long(CPU.d[1]);
        return call(232, 0x19ffe, 0xd060);
    case 0xd060:
        CPU.a[7] += 6;
        return resume(16, 0xd062);
    case 0xd062:
        result(0);
        CPU.a[2] = restore();
        return return_to_caller(36);
    default: abort();
    }
}

/* $019FFE. Visit a square around the origin, clip it to the 64x64
 * grid and apply rounded distance before calling the reveal service.
 * D5 is the radius, D6 and D7 are signed offsets in the current row.
 * The caller's scenario bounds apply only to the origin. */
static uint32_t reveal_radius(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x19ffe:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        word(5, m68k_read16(CPU.a[7] + 52));
        CPU.d[3] = position_tile(m68k_read32(CPU.a[7] + 48));
        slot_word(CPU.d[3]);
        return call(268, 0x5798, 0x1a02e);
    case 0x1a02e:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x1a032 : 0x1a036);
    case 0x1a032:
        return resume(10, 0x1a13e);
    case 0x1a036:
        CPU.a[2] = CPU.d[2] = CPU.d[3] & 63;
        word(3, (CPU.d[3] >> 6) & 63);
        CPU.a[4] = (uint16_t)CPU.d[3];
        CPU.d[4] = CPU.d[0] = (CPU.a[4] << 24) | (CPU.a[2] << 8);
        word(0, sub16(0, CPU.d[5]));
        move_word(7, CPU.d[0]);
        return resume(144, 0x1a138);
    case 0x1a06c:
        word(6, -CPU.d[5]);
        CPU.d[7] = sx16(CPU.d[7]);
        CPU.a[5] = sx16(CPU.a[4]) + CPU.d[7];
        CPU.d[0] = lsl32(CPU.a[5], 6);
        m68k_write32(CPU.a[7] + 4, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(86, 0x1a130);
    case 0x1a088:
        CPU.d[6] = sx16(CPU.d[6]);
        CPU.d[0] = add32(sx16(CPU.a[2]), CPU.d[6]);
        return resume(30, CPU.n ? 0x1a12e : 0x1a094);
    case 0x1a094:
        CPU.d[0] = add32(sx16(CPU.a[2]), CPU.d[6]);
        cmp32(CPU.d[0], 64);
        return resume(48, cond_ge() ? 0x1a12e : 0x1a0a4);
    case 0x1a0a4: case 0x1a0ac:
        CPU.d[0] = pc == 0x1a0a4 ? 0 : 64;
        cmp32(CPU.a[5], CPU.d[0]);
        if (pc == 0x1a0a4) return resume(24, cond_lt() ? 0x1a12e : 0x1a0ac);
        return resume(24, cond_ge() ? 0x1a12e : 0x1a0b2);
    case 0x1a0b2: {
        uint16_t x = CPU.a[2] + CPU.d[6];
        word(3, m68k_read16(CPU.a[7] + 6) + x);
        CPU.d[2] = x;
        CPU.a[3] = (CPU.a[5] << 24) | ((uint32_t)x << 8);
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & 8);
        return resume(172, CPU.z ? 0x1a0ee : 0x1a12e);
    }
    case 0x1a0ee:
        slot_long(CPU.a[3]);
        push_long(CPU.d[4]);
        return call(54, 0x115c2, 0x1a0f8);
    case 0x1a0f8:
        CPU.a[7] += 4;
        cmp16(CPU.d[0], CPU.d[5]);
        return resume(30, cond_gt() ? 0x1a12e : 0x1a0fe);
    case 0x1a0fe:
        slot_word(m68k_read16(PLAYER_HOUSE));
        push_word(CPU.d[3]);
        return call(58, 0x1a9a8, 0x1a10c);
    case 0x1a10c:
        CPU.a[7] += 2;
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        move_word(0, m68k_read16(CPU.a[0] + CPU.d[0]) & 0xfe00);
        return resume(96, CPU.z ? 0x1a124 : 0x1a12e);
    case 0x1a124: {
        CPU.d[3] = lsl32(sx16(CPU.d[3]), 2);
        uint32_t flags = CPU.a[0] + CPU.d[3] + 2;
        uint8_t old = m68k_read8(flags);
        CPU.z = !(old & 8);
        m68k_write8(flags, old | 8);
        return resume(42, 0x1a12e);
    }
    case 0x1a12e: case 0x1a136: {
        unsigned reg = pc == 0x1a12e ? 6 : 7;
        word(reg, add16(CPU.d[reg], 1));
        return resume(8, pc + 2);
    }
    case 0x1a130: case 0x1a138: {
        bool column = pc == 0x1a130;
        cmp16(CPU.d[column ? 6 : 7], CPU.d[5]);
        return resume(14, cond_le() ? (column ? 0x1a088 : 0x1a06c) : pc + 6);
    }
    case 0x1a13e:
        CPU.a[7] += 8;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}

native_fn sight_lookup(uint32_t pc) {
    if (pc >= 0x19ffe && pc <= 0x1a13e) return reveal_radius;
    if ((pc >= 0x4870a && pc <= 0x48758) || pc == 0x45a8a || pc == 0x45a96 ||
        (pc >= 0xd012 && pc <= 0xd062)) return object_sight;
    return NULL;
}
