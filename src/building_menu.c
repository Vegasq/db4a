/* $28D7A..$293BC. Order panel bounds, menu ordering and dispatch.
 * The modal picker returns a signed word. Negative entries in the
 * first row stand for actions rather than product indices. */
#include "unit_internal.h"

enum {
    ACTIVE = 0xffc578, BUILD_MODE = 0xffc614, LIST = 0xffc61c, LIMIT = 0xffc618,
    DAMAGED = 0xffbfb4, BUSY = 0xffbfb5, CURRENT = 0xffbfb3, PRODUCT = 0x52,
    BUILD_COUNT = 19, UNIT_COUNT = 27, PICK = 0x287d8, FINISH = 0x293ae
};

static uint32_t panel_bounds(void) {
    uint32_t b = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x28d7a:
        save(b);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(ACTIVE);
        result(CPU.a[2]);
        return resume(62, CPU.z ? 0x28dd4 : 0x28d88);
    case 0x28d88:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x28d90 : 0x28dd4);
    case 0x28d90:
        test_word_bit(b + OBJECT_FLAGS2, 0x2000);
        return resume(38, CPU.z ? 0x28dd4 : 0x28d9c);
    case 0x28d9c: return call(28, 0x4cbe, 0x28da2);
    case 0x28da2:
        word(0, lsl16(m68k_read16(b + PRODUCT), 2));
        CPU.a[1] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
        word(3, m68k_read16(CPU.a[1] + FOOTPRINT));
        CPU.a[1] = 0xc7ea2;
        word(0, lsl16(CPU.d[3], 2));
        push_word(m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        CPU.a[1] = 0xc7ea0;
        word(3, lsl16(CPU.d[3], 2));
        push_word(m68k_read16(CPU.a[1] + sx16(CPU.d[3])));
        result(0);
        return resume(206, 0x28de4);
    case 0x28dd4: return call(28, 0x4d16, 0x28dda);
    case 0x28dda:
        push_word(200);
        push_word(296);
        result(24);
        return resume(36, 0x28de4);
    case 0x28de4:
        push_word(CPU.d[0]);
        push_word(CPU.d[0]);
        return call(48, 0x4da8, 0x28dee);
    case 0x28dee:
        CPU.a[7] += 8;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* Bubble-sort 18 entries by the signed order byte in the type record.
 * Upgrades sort at 127, invalid entries at 9999. Keep the first 15
 * and make room for the three commands at the head of the grid. */
static uint32_t sort_grid(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7], left = CPU.a[2];
    uint32_t right = CPU.a[1] + sx16(CPU.d[3]);
    switch (pc) {
    case 0x28df6:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        CPU.a[1] = m68k_read32(CPU.a[7] + 36);
        m68k_write16(CPU.a[7] + 4, 0);
        flags_logic16(0);
        return resume(108, 0x28e06);
    case 0x28e06:
        CPU.d[1] = 0;
        flags_logic32(0);
        CPU.a[2] = CPU.a[1];
        CPU.a[3] = BUILDING_TYPES;
        CPU.a[4] = UNIT_TYPES;
        return resume(52, 0x28e16);
    case 0x28e16:
        word(3, add16(CPU.d[1], 1));
        word(2, sx8(m68k_read8(left)));
        word(4, sx8(m68k_read8(CPU.a[1] + sx16(CPU.d[3]))));
        CPU.d[5] = 9999;
        m68k_write16(sp + 6, CPU.d[5]);
        flags_logic8(m68k_read8(BUILD_MODE));
        return resume(92, CPU.z ? 0x28e78 : 0x28e36);
    case 0x28e36: case 0x28e78:
        flags_logic16(CPU.d[2]);
        return resume(14, pc + (CPU.n ? 32 : 4));
    case 0x28e56: case 0x28e98:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.n ? 0x28ebc : pc + 4);
    case 0x28e3a: case 0x28e5a: case 0x28e7c: case 0x28e9c:
        cmp16(CPU.d[pc == 0x28e3a || pc == 0x28e7c ? 2 : 4],
              pc < 0x28e78 ? BUILD_COUNT : UNIT_COUNT);
        return resume(22, pc + (CPU.z ? 6 : 10));
    case 0x28e40: case 0x28e60: case 0x28e82: case 0x28ea2:
        result(127);
        return resume(18, pc == 0x28e40 || pc == 0x28e82 ? pc + 20 : 0x28eb8);
    case 0x28e44: case 0x28e64: case 0x28e86: case 0x28ea6: {
        bool first = pc == 0x28e44 || pc == 0x28e86;
        word(0, lsl16(sx8(m68k_read8(first ? left : right)), 2));
        CPU.a[0] = m68k_read32(CPU.a[pc < 0x28e78 ? 3 : 4] + sx16(CPU.d[0]));
        move_word(0, sx8(m68k_read8(CPU.a[0] + 32)));
        if (first) return resume(60, pc + 16);
        return resume(pc == 0x28e64 ? 76 : 66, 0x28eb8);
    }
    case 0x28e54: case 0x28e96:
        move_word(5, CPU.d[0]);
        return resume(4, pc + 2);
    case 0x28eb8:
        m68k_write16(sp + 6, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(12, 0x28ebc);
    case 0x28ebc:
        cmp16(CPU.d[5], m68k_read16(sp + 6));
        return resume(22, cond_le() ? 0x28ece : 0x28ec2);
    case 0x28ec2:
        word(2, sx8(m68k_read8(left)));
        m68k_write8(left, m68k_read8(right));
        m68k_write8(right, CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(44, 0x28ece);
    case 0x28ece:
        ++CPU.a[2];
        word(1, add16(CPU.d[1], 1));
        cmp16(CPU.d[1], 17);
        return resume(46, cond_lt() ? 0x28e16 : 0x28eda);
    case 0x28eda: {
        uint16_t pass = add16(m68k_read16(sp + 4), 1);
        m68k_write16(sp + 4, pass);
        cmp16(pass, 17);
        return resume(46, cond_lt() ? 0x28e06 : 0x28ee8);
    }
    case 0x28ee8:
        CPU.d[2] = 14;
        CPU.d[1] = 17;
        CPU.a[2] = CPU.a[1] + 14;
        CPU.a[0] = 128;
        flags_logic32(17);
        return resume(40, 0x28ef4);
    case 0x28ef4:
        move_word(3, sx8(m68k_read8(left)));
        return resume(22, CPU.n ? 0x28efa : 0x28efc);
    case 0x28efa:
        move_word(3, CPU.a[0]);
        return resume(4, 0x28efc);
    case 0x28efc:
        m68k_write8(CPU.a[1] + sx16(CPU.d[1]), CPU.d[3]);
        word(1, sub16(CPU.d[1], 1));
        --CPU.a[2];
        word(2, CPU.d[2] - 1);
        return resume(48, (uint16_t)CPU.d[2] == 65535 ? 0x28f08 : 0x28ef4);
    case 0x28f08: case 0x28f1a:
        m68k_write8(CPU.a[1] + (pc == 0x28f1a), pc == 0x28f08 ? 255 : CPU.d[0]);
        flags_logic8(m68k_read8(pc == 0x28f08 ? DAMAGED : BUSY));
        return resume(38, pc + (CPU.z ? 16 : 12));
    case 0x28f14: case 0x28f18: case 0x28f26: case 0x28f2a:
        result(pc == 0x28f14 ? -2 : pc == 0x28f18 ? -4 : pc == 0x28f26 ? -3 : -5);
        return resume(pc == 0x28f14 || pc == 0x28f26 ? 18 : 8,
                      pc < 0x28f26 ? 0x28f1a : 0x28f2c);
    case 0x28f2c:
        m68k_write8(CPU.a[1] + 2, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        CPU.a[7] += 8;
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(104);
    default: abort();
    }
}

static uint32_t open_panel(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x28f38:
        save(b);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(ACTIVE);
        result(CPU.a[2]);
        return resume(86, CPU.z ? 0x293bc : 0x28f4a);
    case 0x28f4a:
        word(0, sx8(m68k_read8(b + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x28f5a : 0x293bc);
    case 0x28f5a:
        CPU.a[1] = building_type(b);
        word(4, m68k_read16(CPU.a[1] + MAX_HIT_POINTS));
        m68k_write8(BUILD_MODE, 1);
        m68k_write8(0xffbf85, m68k_read8(b + OBJECT_TYPE));
        m68k_write8(0xffbfb2, m68k_read8(b + OBJECT_TYPE));
        cmp16(CPU.d[4], m68k_read16(b + HIT_POINTS));
        return resume(170, cond_le() ? 0x28f92 : 0x28f8e);
    case 0x28f8e: case 0x28f92: case 0x28fae: case 0x28fb2:
        result(pc == 0x28f8e || pc == 0x28fae);
        return resume(CPU.z ? 8 : 18, pc < 0x28fae ? 0x28f94 : 0x28fb4);
    case 0x28f94:
        m68k_write8(DAMAGED, CPU.d[0]);
        m68k_write8(CURRENT, m68k_read8(b + OBJECT_TYPE));
        test_word_bit(b + OBJECT_FLAGS, 0x2000);
        return resume(78, CPU.z ? 0x28fb2 : 0x28fae);
    case 0x28fb4:
        m68k_write8(BUSY, CPU.d[0]);
        slot_word(m68k_read16(PLAYER_HOUSE));
        return call(64, 0xfa28, 0x28fc6);
    case 0x28fc6:
        CPU.a[1] = m68k_read32(0xffc278);
        m68k_write32(CPU.a[1] + 14, CPU.d[0]);
        slot_word(-1);
        push_long(b);
        return call(90, 0xfa84, 0x28fdc);
    case 0x28fdc:
        CPU.a[7] += 4;
        CPU.d[0] = sub32(sx8(m68k_read8(b + OBJECT_TYPE)), 2);
        return resume(62, CPU.n ? 0x293a8 : 0x28fec);
    case 0x28fec:
        cmp32(CPU.d[0], 16);
        return resume(32, cond_gt() ? 0x293a8 : 0x28ff6);
    case 0x28ff6:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x29000 + CPU.d[0]));
        return resume(40, 0x29000 + sx16(CPU.d[0]));
    default: abort();
    }
}

/* Construction yards accept 19 building IDs, other factories 27
 * units. The next ID upgrades the producer itself. Only yards may
 * already have a completed product waiting for placement. */
static uint32_t factory_choice(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2], flags = b + OBJECT_FLAGS2;
    bool yard = pc < 0x29184;
    switch (pc) {
    case 0x29022: case 0x29184:
        m68k_write32(LIST, yard ? 0xffc63c : 0xffc620);
        m68k_write8(LIMIT, yard ? BUILD_COUNT : UNIT_COUNT);
        if (!yard) m68k_write8(BUILD_MODE, 0);
        m68k_write8(CURRENT, m68k_read16(b + PRODUCT));
        result(m68k_read16(flags) & (yard ? 0x6002 : 0x4002));
        if (yard) return resume(122, CPU.z ? 0x29052 : 0x2904a);
        return resume(142, CPU.z ? 0x291bc : 0x291b4);
    case 0x2904a: case 0x291b4:
        m68k_write8(BUSY, 1);
        flags_logic8(1);
        return resume(20, pc + 8);
    case 0x29052: case 0x291bc: return call(24, PICK, pc + 4);
    case 0x29056: case 0x291c0:
        move_word(3, CPU.d[0]);
        return resume(14, CPU.n ? (yard ? 0x29128 : 0x29272) : pc + 6);
    case 0x2906a: case 0x291d4:
        cmp16(CPU.d[3], yard ? BUILD_COUNT : UNIT_COUNT);
        return resume(22, cond_ge() ? (yard ? 0x290d0 : 0x29228) : pc + 6);
    case 0x29070:
        flags_logic8(m68k_read8(b + LINKED_UNIT));
        return resume(22, CPU.n ? 0x2907c : 0x29076);
    case 0x29076:
        cmp16(CPU.d[3], m68k_read16(b + PRODUCT));
        return resume(22, CPU.z ? 0x290b6 : 0x2907c);
    case 0x2907c: case 0x291da:
        slot_word(CPU.d[3]);
        push_long(b);
        return call(50, 0xfa84, pc + 10);
    case 0x29086: case 0x291e4:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? (yard ? 0x290a6 : 0x291fe) : pc + 6);
    case 0x2908c: case 0x291ea:
        m68k_write8(flags, m68k_read8(flags) | 64);
        if (yard) m68k_write8(flags, m68k_read8(flags) & ~32);
        m68k_write16(0xffc030, 41);
        slot_word(13);
        return resume(yard ? 84 : 62, yard ? 0x290aa : 0x29202);
    case 0x290a6: case 0x291fe:
        slot_word(47);
        return resume(12, pc + 4);
    case 0x290aa: case 0x29202: return call(28, 0xa7d8, pc + 6);
    case 0x290b0: case 0x2921e: {
        uint8_t old = m68k_read8(flags);
        m68k_write8(flags, old & ~16);
        CPU.z = !(old & 16);
        return resume(yard ? 22 : 32, yard ? 0x290b6 : 0x292c6);
    }
    case 0x290b6: case 0x29208:
        word(3, lsl16(CPU.d[3], 2));
        CPU.a[1] = m68k_read32((yard ? BUILDING_TYPES : UNIT_TYPES) + sx16(CPU.d[3]));
        slot_word(m68k_read16(CPU.a[1] + 20));
        return call(96, 0x9942, pc + 22);
    case 0x290cc: case 0x29126: case 0x29270:
        return resume(10, yard ? 0x2917c : 0x292c6);
    case 0x290d0:
        test_word_bit(flags, 2);
        return resume(38, CPU.z ? 0x290de : 0x2917c);
    case 0x290de: case 0x29160: case 0x29228: case 0x292aa:
        slot_long(b);
        return call(40, 0x103a6, pc + 8);
    case 0x290e6: case 0x29168: case 0x29230: case 0x292b2:
        if (yard) m68k_write16(flags, m68k_read16(flags) & 0x9fff);
        else m68k_write8(flags, m68k_read8(flags) & ~64);
        m68k_write8(b + OBJECT_FLAGS, m68k_read8(b + OBJECT_FLAGS) & ~32);
        slot_long(b);
        return call(yard ? 82 : 84, 0x9a36, pc + 20);
    case 0x290fa: case 0x29244:
        m68k_write8(flags + 1, m68k_read8(flags + 1) | 2);
        m68k_write8(b + 0x55, 100);
        slot_word(-3);
        push_long(b);
        return call(90, 0xfa84, pc + 24);
    case 0x29112: case 0x2925c:
        CPU.a[7] += 4;
        m68k_write8(b + 0x50, m68k_read8(0xffbfa0));
        slot_word(12);
        return call(80, 0xa7d8, pc + 20);
    default: abort();
    }
}

/* Repair (-2) and cancel (-3) are shared by all four branches of
 * the menu. The palace also accepts a positive command when ready. */
static uint32_t building_action(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x2905c: case 0x291c6: case 0x2931a: case 0x29398:
        m68k_write8(b + OBJECT_FLAGS, m68k_read8(b + OBJECT_FLAGS) & ~32);
        slot_long(b);
        return call(62, 0x9a36, pc + 14);
    case 0x29128: case 0x29272: case 0x29360:
        cmp16(CPU.d[3], -2);
        return resume(22, pc + (CPU.z ? 6 : 50));
    case 0x2912e: case 0x29278: case 0x292e8: case 0x29366:
        cmp16(CPU.d[4], m68k_read16(b + HIT_POINTS));
        return resume(22, pc + (cond_le() ? 44 : 6));
    case 0x29134: case 0x2927e: case 0x292ee: case 0x2936c:
        m68k_write8(b + OBJECT_FLAGS, m68k_read8(b + OBJECT_FLAGS) | 32);
        CPU.a[0] = building_type(b);
        slot_word(m68k_read16(CPU.a[0] + FOOTPRINT));
        push_long(b);
        return call(146, 0x9b26, pc + 36);
    case 0x29158: case 0x292a2: case 0x29312: case 0x29390:
        CPU.a[7] += 4;
        return resume(16, pc + 2);
    case 0x2915a: case 0x292a4: case 0x29314: case 0x29392:
        cmp16(CPU.d[3], -3);
        if (CPU.z) return resume(22, pc + 6);
        if (pc < 0x29314) return resume(22, pc + 34);
        return resume(22, pc == 0x29314 ? 0x29328 : FINISH);
    case 0x2917c: case 0x292c6: case 0x29328: case 0x2933c:
        return call(24, 0x28d7a, pc + 4);
    case 0x29180: case 0x292ca: case 0x2932c: case 0x293a6: return resume(10, FINISH);
    case 0x292ce: case 0x293a8: return call(28, 0x9baa, pc + 6);
    case 0x292d4: case 0x29342:
        result(0);
        m68k_write32(LIST, 0);
        return call(52, PICK, pc + 12);
    case 0x292e0:
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], -2);
        return resume(26, CPU.z ? 0x292e8 : 0x29314);
    case 0x29330:
        m68k_write8(BUILD_MODE, 0);
        flags_logic8(0);
        return call(44, 0x28a14, 0x2933c);
    case 0x29340: return resume(10, 0x293a8);
    case 0x2934e:
        move_word(3, CPU.d[0]);
        return resume(14, cond_le() ? 0x29360 : 0x29352);
    case 0x29352:
        flags_logic16(m68k_read16(b + 0x4e));
        return resume(22, CPU.z ? 0x29358 : FINISH);
    case 0x29358: {
        uint8_t old = m68k_read8(b + OBJECT_FLAGS2 + 1);
        CPU.z = !(old & 128);
        m68k_write8(b + OBJECT_FLAGS2 + 1, old | 128);
        return resume(30, FINISH);
    }
    case 0x293ae:
        result(0);
        m68k_write8(0xffbf2a, 0);
        m68k_write8(0xffbf2b, 0);
        return resume(40, 0x293bc);
    case 0x293bc:
        CPU.a[7] += 8;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

native_fn building_menu_lookup(uint32_t pc) {
    if (pc < 0x28d7a || pc > 0x293bc) return NULL;
    if (pc < 0x28df6) return panel_bounds;
    if (pc < 0x28f38) return sort_grid;
    if (pc < 0x29022) return open_panel;
    if ((pc <= 0x29126 && pc != 0x2905c) ||
        (pc >= 0x29160 && pc <= 0x29168) ||
        (pc >= 0x29184 && pc <= 0x29270 && pc != 0x291c6) ||
        (pc >= 0x292aa && pc <= 0x292b2))
        return factory_choice;
    return building_action;
}
