/* $BCD8. The building pass has four independent deadlines. Animation
 * and status updates run once per visit even when all four are pending.
 * D6 gates production and D7 gates three EMC steps. Two more flags on
 * the stack gate foundation damage and palace countdowns. */
#include "unit_internal.h"

enum {
    CLOCK = 0xffc598, PRODUCE_AT = 0xffd5a0, DECAY_AT = 0xffd5a4,
    SCRIPT_AT = 0xffd59c, PALACE_AT = 0xffd598, STAGE = 0xffc050,
    OTHER_COUNT = 0xffdbec, OWN_COUNT = 0xffdbee, SCRIPT_HOUSE = 0xffc204,
    COST = 22, BUILD_TIME = 24, DURATION = 0x4e, SAVED_TYPE = 0x50,
    PRODUCT = 0x52, LEVEL = 0x54, UPGRADE = 0x55, REMAINING = 0x56,
    FRACTION = 0x58, PAID = 0x5a, CAP = 0x5e, DELAY = 20, SCRIPT = 22,
    CHECK_IDLE = 0xc3a8, REPAIR = 0xc3b4, AI = 0xc4dc,
    EMC = 0xc556, NEXT = 0xc5f0, END = 0xc644
};

static uint32_t house(void) { return CPU.a[3]; }
static uint32_t kind(void) { return CPU.a[4]; }
static uint32_t credits(void) { return house() + HOUSE_CREDITS; }

static uint32_t deadline(unsigned field, unsigned cycles, uint32_t pending, uint32_t due) {
    CPU.d[0] = m68k_read32(CLOCK);
    cmp32(CPU.d[0], m68k_read32(field));
    bool later = field >= PRODUCE_AT ? CPU.c : cond_lt();
    return resume(cycles, later ? pending : due);
}

static void schedule(uint32_t field, unsigned interval) {
    CPU.d[0] = add32(CPU.d[0], interval);
    m68k_write32(field, CPU.d[0]);
    flags_logic32(CPU.d[0]);
}

static uint32_t has_bit(unsigned reg, uint32_t address, unsigned bit,
                        uint32_t set, uint32_t clear) {
    CPU.d[reg] = m68k_read16(address);
    flags_logic16(CPU.d[reg]);
    CPU.z = !(CPU.d[reg] & (1 << bit));
    return resume(38, CPU.z ? clear : set);
}

static void change_bit(uint32_t address, uint8_t mask, bool set) {
    uint8_t old = m68k_read8(address);
    m68k_write8(address, set ? old | mask : old & ~mask);
    CPU.z = !(old & mask);
}

static uint32_t player_check(unsigned cycles, uint32_t player, uint32_t computer) {
    word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
    cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
    return resume(cycles, CPU.z ? player : computer);
}

static uint32_t tick_start(void) {
    uint32_t frame = CPU.a[6], b = CPU.a[2];
    switch (m68k_cur_block) {
    case 0xbcd8:
        save(frame);
        frame = CPU.a[6] = CPU.a[7];
        CPU.a[7] -= 60;
        for (int i = 3; i <= 7; ++i) m68k_write32(frame - 36 + 4*(i-3), CPU.d[i]);
        for (int i = 2; i <= 5; ++i) m68k_write32(frame - 16 + 4*(i-2), CPU.a[i]);
        CPU.d[6] = CPU.d[7] = 0;
        m68k_write16(frame - 48, 0);
        result(0);
        return resume(132, 0xbcec);
    case 0xbcec:
        m68k_write16(frame - 46, CPU.d[0]);
        return deadline(PRODUCE_AT, 64, 0xbd0c, 0xbcfe);
    case 0xbcfe:
        CPU.d[6] = 1;
        schedule(PRODUCE_AT, 30);
        return resume(52, 0xbd0c);
    case 0xbd0c: return deadline(DECAY_AT, 52, 0xbd36, 0xbd1a);
    case 0xbd1a:
        cmp16(m68k_read16(STAGE), 1);
        return resume(34, cond_le() ? 0xbd36 : 0xbd24);
    case 0xbd24:
        m68k_write16(frame - 48, 1);
        schedule(DECAY_AT, 10800);
        return resume(60, 0xbd36);
    case 0xbd36: return deadline(SCRIPT_AT, 52, 0xbd4e, 0xbd44);
    case 0xbd44:
        CPU.d[7] = 1;
        schedule(SCRIPT_AT, 5);
        return resume(44, 0xbd4e);
    case 0xbd4e: return deadline(PALACE_AT, 52, 0xbd6e, 0xbd5c);
    case 0xbd5c:
        m68k_write16(frame - 46, 1);
        schedule(PALACE_AT, 60);
        return resume(60, 0xbd6e);
    case 0xbd6e:
        m68k_write16(OTHER_COUNT, 0);
        m68k_write16(OWN_COUNT, 0);
        CPU.d[0] = UINT32_MAX;
        slot_word(0xffff);
        push_word(0xffff);
        save(frame - 54);
        return call(118, 0xb850, 0xbd8c);
    case 0xbd8c:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        return resume(30, 0xc63e);
    case 0xbd94:
        m68k_write32(CURRENT_BUILDING, b);
        word(0, lsl16(sx8(m68k_read8(b + OBJECT_TYPE)), 2));
        CPU.a[4] = m68k_read32(BUILDING_TYPES + sx16(CPU.d[0]));
        m68k_write32(BUILDING_TYPE_INFO, kind());
        m68k_write32(SCRIPT_OBJECT, b);
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(180, 0x2291e, 0xbdc6);
    case 0xbdc6:
        CPU.a[3] = CPU.a[0];
        m68k_write32(SCRIPT_HOUSE, house());
        flags_logic32(house());
        return call(52, 0xd656, 0xbdd4);
    default: abort();
    }
}

static uint32_t special_and_decay(void) {
    uint32_t b = CPU.a[2];
    switch (m68k_cur_block) {
    case 0xbdd4:
        flags_logic16(m68k_read16(CPU.a[6] - 46));
        return resume(22, CPU.z ? 0xbe6c : 0xbddc);
    case 0xbddc:
        cmp8(m68k_read8(b + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0xbde6 : 0xbe6c);
    case 0xbde6:
        flags_logic16(m68k_read16(b + DURATION));
        return resume(22, CPU.z ? 0xbdec : 0xbe68);
    case 0xbdec:
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(22, CPU.z ? 0xbe02 : 0xbdf2);
    case 0xbdf2: return has_bit(0, b + OBJECT_FLAGS2, 8, 0xbe02, 0xbdfe);
    case 0xbdfe:
        m68k_write16(b + REMAINING, sub16(m68k_read16(b + REMAINING), 1));
        return resume(16, 0xbe02);
    case 0xbe02:
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(22, CPU.z ? 0xbe08 : 0xbe6c);
    case 0xbe08:
        cmp8(m68k_read8(b + HOUSE), 2);
        return resume(30, CPU.z ? 0xbe10 : 0xbe4a);
    case 0xbe10:
        slot_word(6);
        push_word(2);
        CPU.d[0] = 0;
        push_long(0);
        return call(76, 0x4321c, 0xbe22);
    case 0xbe22:
        CPU.a[7] += 6;
        CPU.a[5] = CPU.a[0];
        result(CPU.a[5]);
        return resume(34, CPU.z ? 0xbe4a : 0xbe2a);
    case 0xbe2a:
        slot_word(0);
        push_word(500);
        push_long(m68k_read32(CPU.a[5] + POSITION));
        push_word(4);
        return call(94, 0xa934, 0xbe40);
    case 0xbe40:
        CPU.a[7] += 8;
        slot_long(CPU.a[5]);
        return call(56, 0x4706a, 0xbe4a);
    case 0xbe4a:
        word(0, m68k_read16(house() + OBJECT_FLAGS) & 0xff0a);
        cmp8(CPU.d[0], 8);
        return resume(46, CPU.z ? 0xbe58 : 0xbe60);
    case 0xbe58:
        slot_long(b);
        return call(40, 0x22cc4, 0xbe60);
    case 0xbe60:
        change_bit(b + 7, 128, true);
        return resume(30, 0xbe6c);
    case 0xbe68:
        m68k_write16(b + DURATION, sub16(m68k_read16(b + DURATION), 1));
        return resume(16, 0xbe6c);
    case 0xbe6c:
        flags_logic16(m68k_read16(CPU.a[6] - 48));
        return resume(22, CPU.z ? 0xbec0 : 0xbe72);
    case 0xbe72: return has_bit(0, b + OBJECT_FLAGS, 10, 0xbe7e, 0xbec0);
    case 0xbe7e:
        word(0, asr16(m68k_read16(kind() + MAX_HIT_POINTS), 1));
        cmp16(CPU.d[0], m68k_read16(b + HIT_POINTS));
        return resume(48, cond_ge() ? 0xbec0 : 0xbe8a);
    case 0xbe8a:
        CPU.a[1] = 0x6c75a;
        word(2, 2 * sx8(m68k_read8(b + HOUSE)));
        word(0, sub16(CPU.d[2] << 4, CPU.d[2]));
        word(3, m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        CPU.d[0] = m68k_read16(b + OBJECT_FLAGS);
        flags_logic16(CPU.d[0]);
        CPU.z = !(CPU.d[0] & 1024);
        return resume(114, CPU.z ? 0xbeb0 : 0xbeae);
    case 0xbeae:
        word(3, add16(CPU.d[3], 1));
        return resume(8, 0xbeb0);
    case 0xbeb0:
        slot_word(0);
        push_word(CPU.d[3]);
        push_long(b);
        return call(64, 0xf8d6, 0xbebe);
    case 0xbebe:
        CPU.a[7] += 6;
        return resume(16, 0xbec0);
    case 0xbec0:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? EMC : 0xbec6);
    default: abort();
    }
}
static uint32_t transform(unsigned type, uint32_t next) {
    uint32_t b = CPU.a[2];
    m68k_write8(b + OBJECT_TYPE, type);
    m68k_write8(b + LEVEL, 0);
    CPU.a[1] = m68k_read32(BUILDING_TYPES + 4 * type);
    uint16_t hp = m68k_read16(CPU.a[1] + MAX_HIT_POINTS);
    m68k_write16(b + CAP, hp);
    m68k_write16(b + HIT_POINTS, hp);
    flags_logic16(hp);
    change_bit(house() + 17, 1 << type, true);
    return resume(112, next);
}

static uint32_t upgrade(void) {
    uint32_t b = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case 0xbec6: return has_bit(0, b + OBJECT_FLAGS2, 1, 0xbed4, 0xc054);
    case 0xbed4:
        CPU.d[3] = (int16_t)m68k_read16(kind() + COST) / 20;
        cmp32(CPU.d[3], m68k_read32(credits()));
        return resume(210, cond_hi() ? EMC : 0xbee8);
    case 0xbee8: {
        m68k_write32(credits(), m68k_read32(credits()) - CPU.d[3]);
        m68k_write16(b + PAID, m68k_read16(b + PAID) + CPU.d[3]);
        uint8_t remaining = sub8(m68k_read8(b + UPGRADE), 10);
        m68k_write8(b + UPGRADE, remaining);
        flags_logic8(remaining);
        return resume(74, cond_gt() ? EMC : 0xbefe);
    }
    case 0xbefe:
        m68k_write8(b + LEVEL, add8(m68k_read8(b + LEVEL), 1));
        m68k_write8(b + 7, m68k_read8(b + 7) & ~2);
        word(0, sx8(m68k_read8(b + SAVED_TYPE)));
        m68k_write16(b + PRODUCT, CPU.d[0]);
        m68k_write8(b + SAVED_TYPE, 0);
        cmp8(m68k_read8(b + OBJECT_TYPE), 3);
        return resume(112, CPU.z ? 0xbf20 : 0xbf4c);
    case 0xbf20:
        cmp8(m68k_read8(b + LEVEL), 2);
        return resume(30, CPU.z ? 0xbf28 : 0xbf4c);
    case 0xbf28: return transform(4, 0xbf4c);
    case 0xbf4c:
        cmp8(m68k_read8(b + OBJECT_TYPE), 10);
        return resume(30, CPU.z ? 0xbf54 : 0xbf88);
    case 0xbf54: case 0xbf5c:
        cmp8(m68k_read8(b + (pc == 0xbf54 ? HOUSE : LEVEL)), 2);
        return resume(30, CPU.z ? pc + 8 : 0xbf88);
    case 0xbf64: return transform(7, 0xbf88);
    case 0xbf88: case 0xbf90: case 0xbf98: {
        unsigned field = pc == 0xbf88 ? HOUSE : pc == 0xbf90 ? OBJECT_TYPE : LEVEL;
        cmp8(m68k_read8(b + field), pc == 0xbf90 ? 4 : 2);
        return resume(30, CPU.z ? pc + 8 : 0xbfa6);
    }
    case 0xbfa0:
        m68k_write8(b + LEVEL, 3);
        flags_logic8(3);
        return resume(16, 0xbfa6);
    case 0xbfa6:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0xbfae : 0xbff0);
    case 0xbfae: case 0xbfc8: case 0xbff8: {
        unsigned reg = pc == 0xbfc8;
        CPU.d[0] = lsl32(sx8(m68k_read8(b + HOUSE)), 2);
        CPU.a[reg] = m68k_read32(0x4a9f2 + CPU.d[0]);
        flags_logic8(m68k_read8(CPU.a[reg] + (reg ? 9 : 18)));
        if (pc == 0xbff8) return resume(96, CPU.z ? 0xc012 : 0xc03a);
        return resume(96, CPU.z ? 0xbfe2 : pc == 0xbfae ? 0xbfc8 : 0xbff0);
    }
    case 0xbfe2:
        cmp16(m68k_read16(b + PRODUCT), 16);
        return resume(30, CPU.z ? 0xbfea : 0xbff0);
    case 0xbfea:
        m68k_write16(b + PRODUCT, 1);
        flags_logic16(1);
        return resume(16, 0xbff0);
    case 0xbff0:
        cmp8(m68k_read8(b + OBJECT_TYPE), 4);
        return resume(30, CPU.z ? 0xbff8 : 0xc03a);
    case 0xc012:
        byte(0, m68k_read8(b + HOUSE));
        cmp8(CPU.d[0], 1);
        return resume(34, CPU.z ? 0xc024 : 0xc01c);
    case 0xc01c:
        cmp8(CPU.d[0], 2);
        return resume(22, CPU.z ? 0xc02c : 0xc022);
    case 0xc022: return resume(10, 0xc034);
    case 0xc024: case 0xc02c: case 0xc034: {
        unsigned type = pc == 0xc024 ? 13 : pc == 0xc02c ? 14 : 15;
        m68k_write16(b + PRODUCT, type);
        flags_logic16(type);
        return resume(pc == 0xc034 ? 16 : 26, 0xc03a);
    }
    case 0xc03a:
        slot_long(b);
        return call(40, 0x10ba2, 0xc042);
    case 0xc042:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0xc04a : 0xc046);
    case 0xc046: case 0xc04a:
        result(pc == 0xc046 ? 100 : 0);
        return resume(pc == 0xc046 ? 18 : 8, 0xc04c);
    case 0xc04c:
        m68k_write8(b + UPGRADE, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(22, EMC);
    default: abort();
    }
}

/* Building repairs are charged in whole credits. A repair that reaches
 * the maximum exactly remains active until it would exceed the cap. */
static uint32_t repair_building(void) {
    uint32_t b = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case 0xc054: return has_bit(0, b + OBJECT_FLAGS, 13, 0xc062, 0xc104);
    case 0xc062:
        cmp8(m68k_read8(b + OBJECT_TYPE), 2);
        return resume(30, CPU.z ? 0xc06a : 0xc06e);
    case 0xc06a:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(18, 0xc08e);
    case 0xc06e:
        slot_word(8);
        push_word(m68k_read16(kind() + MAX_HIT_POINTS));
        return call(58, 0x199f6, 0xc07c);
    case 0xc07c:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_word(m68k_read16(kind() + COST));
        return call(70, 0x199d8, 0xc08a);
    case 0xc08a:
        CPU.a[7] += 2;
        move_word(3, CPU.d[0]);
        return resume(20, 0xc08e);
    case 0xc08e:
        CPU.d[3] &= 0xffff;
        cmp32(CPU.d[3], m68k_read32(credits()));
        return resume(40, cond_hi() ? 0xc0f2 : 0xc09a);
    case 0xc09a:
        CPU.d[3] &= 0xffff;
        m68k_write32(credits(), sub32(m68k_read32(credits()), CPU.d[3]));
        return player_check(74, 0xc0c8, 0xc0b2);
    case 0xc0b2:
        cmp16(m68k_read16(STAGE), 3);
        return resume(34, cond_ge() ? 0xc0c2 : 0xc0bc);
    case 0xc0bc: case 0xc0c2: case 0xc0c8: {
        unsigned value = pc == 0xc0bc ? 6 : pc == 0xc0c2 ? 8 : 14;
        m68k_write16(b + HIT_POINTS, add16(m68k_read16(b + HIT_POINTS), value));
        return resume(pc == 0xc0c8 ? 20 : 26, 0xc0ce);
    }
    case 0xc0ce:
        word(0, m68k_read16(b + HIT_POINTS));
        cmp16(CPU.d[0], m68k_read16(kind() + MAX_HIT_POINTS));
        return resume(34, cond_le() ? EMC : 0xc0da);
    case 0xc0da:
        m68k_write16(b + HIT_POINTS, m68k_read16(kind() + MAX_HIT_POINTS));
        m68k_write16(b + OBJECT_FLAGS, m68k_read16(b + OBJECT_FLAGS) & 0x9fff);
        slot_long(b);
        return call(80, 0x9a36, 0xc0ee);
    case 0xc0f2:
        change_bit(b + OBJECT_FLAGS, 32, false);
        slot_long(b);
        return call(62, 0x9a36, 0xc100);
    case 0xc0ee: case 0xc100: return resume(10, EMC);
    default: abort();
    }
}
static uint32_t progress(void) {
    uint32_t b = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case 0xc104: return has_bit(0, b + OBJECT_FLAGS, 14, CHECK_IDLE, 0xc112);
    case 0xc112: return has_bit(0, b + OBJECT_FLAGS2, 12, CHECK_IDLE, 0xc120);
    case 0xc120:
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(22, CPU.z ? CHECK_IDLE : 0xc128);
    case 0xc128:
        cmp8(m68k_read8(b + LINKED_UNIT), 255);
        return resume(30, CPU.z ? CHECK_IDLE : 0xc132);
    case 0xc132:
        cmp16(m68k_read16(b + BUILDING_STATE), 1);
        return resume(30, CPU.z ? 0xc13c : CHECK_IDLE);
    case 0xc13c: return has_bit(0, kind() + TYPE_FLAGS, 1, 0xc14a, CHECK_IDLE);
    case 0xc14a:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0xc152 : 0xc168);
    case 0xc152: case 0xc168:
        word(0, sx8(m68k_read8(b + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(52, pc == 0xc152 ? 0xbafe : 0x43656, pc + 14);
    case 0xc160: case 0xc176:
        CPU.a[5] = pc == 0xc160 ? BUILDING_TYPES : UNIT_TYPES;
        return resume(pc == 0xc160 ? 30 : 20, 0xc17c);
    case 0xc17c:
        word(0, lsl16(sx8(m68k_read8(CPU.a[0] + OBJECT_TYPE)), 2));
        CPU.a[5] = m68k_read32(CPU.a[5] + sx16(CPU.d[0]));
        word(0, m68k_read16(b + HIT_POINTS));
        cmp16(CPU.d[0], m68k_read16(kind() + MAX_HIT_POINTS));
        return resume(82, CPU.z ? 0xc192 : 0xc198);
    case 0xc192:
        move_word(5, 256);
        return resume(18, 0xc1aa);
    case 0xc198:
        slot_word(m68k_read16(b + HIT_POINTS));
        push_word(m68k_read16(kind() + MAX_HIT_POINTS));
        return call(62, 0x199f6, 0xc1a6);
    case 0xc1a6:
        CPU.a[7] += 2;
        move_word(5, CPU.d[0]);
        return resume(20, 0xc1aa);
    case 0xc1aa: return player_check(42, 0xc1f2, 0xc1b8);
    case 0xc1b8:
        CPU.d[2] = sx16(m68k_read16(STAGE)) << 2;
        CPU.d[0] = add32(CPU.d[2] * 5, 95);
        CPU.d[5] &= 0xffff;
        cmp32(CPU.d[5], CPU.d[0]);
        return resume(116, cond_ge() ? 0xc1de : 0xc1d8);
    case 0xc1d8:
        CPU.d[0] = (uint16_t)CPU.d[5];
        flags_logic16(CPU.d[0]);
        return resume(22, 0xc1f0);
    case 0xc1de:
        word(2, m68k_read16(STAGE) * 4);
        word(0, add16(CPU.d[2] * 5, 95));
        return resume(64, 0xc1f0);
    case 0xc1f0:
        move_word(5, CPU.d[0]);
        return resume(4, 0xc1f2);
    case 0xc1f2:
        slot_word(m68k_read16(CPU.a[5] + COST));
        push_word(m68k_read16(CPU.a[5] + BUILD_TIME));
        return call(62, 0x199f6, 0xc200);
    case 0xc200:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        cmp16(CPU.d[5], 256);
        return resume(42, CPU.z ? 0xc218 : 0xc20a);
    case 0xc20a:
        slot_word(CPU.d[5]);
        push_word(CPU.d[3]);
        return call(46, 0x199d8, 0xc214);
    case 0xc214:
        CPU.a[7] += 2;
        move_word(3, CPU.d[0]);
        return resume(20, 0xc218);
    case 0xc218:
        cmp8(m68k_read8(b + OBJECT_TYPE), 13);
        return resume(30, CPU.z ? 0xc220 : 0xc232);
    case 0xc220:
        word(3, lsr16(CPU.d[3], 2));
        cmp16(CPU.d[3], 1);
        return resume(36, cond_ls() ? 0xc22e : 0xc228);
    case 0xc228:
        CPU.d[0] = (uint16_t)CPU.d[3];
        flags_logic16(CPU.d[0]);
        return resume(22, 0xc230);
    case 0xc22e:
        result(1);
        return resume(8, 0xc230);
    case 0xc230:
        move_word(3, CPU.d[0]);
        return resume(4, 0xc232);

    /* D3 carries an 8.8 charge, D4 the whole credits due. A nonempty
     * balance below the charge pays out its last credits this turn. */
    case 0xc232:
        word(3, CPU.d[3] + m68k_read16(b + FRACTION));
        word(4, lsr16(CPU.d[3], 8));
        flags_logic32(m68k_read32(credits()));
        return resume(56, CPU.z ? 0xc24e : 0xc240);
    case 0xc240: case 0xc24e:
        CPU.d[0] = sx16(CPU.d[4]);
        cmp32(CPU.d[0], m68k_read32(credits()));
        if (pc == 0xc240) return resume(36, CPU.c ? 0xc24e : 0xc24a);
        return resume(36, cond_hi() ? 0xc392 : 0xc25a);
    case 0xc24a:
        CPU.d[4] = m68k_read32(credits());
        flags_logic32(CPU.d[4]);
        return resume(16, 0xc24e);
    case 0xc25a:
        word(3, CPU.d[3] & 255);
        m68k_write16(b + FRACTION, CPU.d[3]);
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(76, 0x2291e, 0xc270);
    case 0xc270:
        CPU.d[4] &= 0xffff;
        m68k_write32(CPU.a[0] + HOUSE_CREDITS, m68k_read32(CPU.a[0] + HOUSE_CREDITS) - CPU.d[4]);
        m68k_write16(b + PAID, add16(m68k_read16(b + PAID), CPU.d[4]));
        cmp16(CPU.d[5], m68k_read16(b + REMAINING));
        return resume(66, cond_hi() ? 0xc28a : 0xc284);
    case 0xc284:
        m68k_write16(b + REMAINING, sub16(m68k_read16(b + REMAINING), CPU.d[5]));
        return resume(22, 0xc290);
    case 0xc28a:
        m68k_write16(b + REMAINING, 0);
        flags_logic16(0);
        return resume(16, 0xc290);
    case 0xc290:
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(22, CPU.z ? 0xc298 : REPAIR);
    default: abort();
    }
}

/* On AI yard completion, try each matching site in order. Refund the
 * price and release the unplaced building when all five entries fail. */
static uint32_t completion(void) {
    uint32_t b = CPU.a[2], frame = CPU.a[6], pc = m68k_cur_block;
    switch (pc) {
    case 0xc298:
        m68k_write16(b + FRACTION, 0);
        slot_word(2);
        push_long(b);
        return call(70, 0xfa0e, 0xc2aa);
    case 0xc2aa:
        CPU.a[7] += 4;
        return player_check(58, 0xc2ba, 0xc2e2);
    case 0xc2ba: case 0xc2c4:
        cmp8(m68k_read8(b + OBJECT_TYPE), pc == 0xc2ba ? 10 : 7);
        return resume(30, CPU.z ? REPAIR : pc + 10);
    case 0xc2ce:
        change_bit(b + OBJECT_FLAGS2, 32, true);
        slot_word(0);
        return call(60, 0xa8de, 0xc2de);
    case 0xc2de: case 0xc390: return resume(10, REPAIR);
    case 0xc2e2:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0xc2ec : REPAIR);
    case 0xc2ec:
        slot_long(b);
        return call(40, 0x48eda, 0xc2f4);
    case 0xc2f4:
        CPU.a[5] = CPU.a[0];
        m68k_write8(b + LINKED_UNIT, 255);
        slot_word(0);
        push_long(b);
        return call(74, 0xfa0e, 0xc308);
    case 0xc308:
        CPU.a[7] += 4;
        CPU.d[3] = 0;
        m68k_write32(frame - 40, house() + 50);
        CPU.a[1] = house() + 52;
        m68k_write32(frame - 44, CPU.a[1]);
        flags_logic32(CPU.a[1]);
        return resume(88, 0xc31c);
    case 0xc31c:
        CPU.a[0] = m68k_read32(frame - 40);
        word(0, sx8(m68k_read8(CPU.a[5] + OBJECT_TYPE)));
        cmp16(CPU.d[0], m68k_read16(CPU.a[0]));
        return resume(50, CPU.z ? 0xc32a : 0xc356);
    case 0xc32a:
        CPU.a[0] = m68k_read32(frame - 44);
        slot_word(m68k_read16(CPU.a[0]));
        push_long(CPU.a[5]);
        return call(70, 0xe6cc, 0xc338);
    case 0xc338:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xc356 : 0xc33e);
    case 0xc33e:
        CPU.a[0] = m68k_read32(frame - 40);
        m68k_write16(CPU.a[0], 0);
        CPU.a[0] = m68k_read32(frame - 44);
        m68k_write16(CPU.a[0], 0);
        m68k_write8(CPU.a[5] + VISIBILITY, 255);
        flags_logic8(255);
        return resume(82, 0xc366);
    case 0xc356:
        m68k_write32(frame - 40, m68k_read32(frame - 40) + 4);
        m68k_write32(frame - 44, m68k_read32(frame - 44) + 4);
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 5);
        return resume(86, cond_lt() ? 0xc31c : 0xc366);
    case 0xc366:
        cmp16(CPU.d[3], 5);
        return resume(22, CPU.z ? 0xc36c : REPAIR);
    case 0xc36c: {
        CPU.a[0] = BUILDING_TYPES;
        uint32_t offset = 4 * sx8(m68k_read8(CPU.a[5] + OBJECT_TYPE));
        CPU.a[1] = m68k_read32(CPU.a[0] + sx16(offset));
        CPU.d[0] = sx16(m68k_read16(CPU.a[1] + COST));
        m68k_write32(credits(), add32(m68k_read32(credits()), CPU.d[0]));
        slot_long(CPU.a[5]);
        return call(144, 0xba52, 0xc390);
    }
    case 0xc392: return player_check(42, 0xc3a0, REPAIR);
    case 0xc3a0:
        change_bit(b + OBJECT_FLAGS, 64, true);
        return resume(30, REPAIR);
    case CHECK_IDLE:
        flags_logic32(m68k_read32(credits()));
        return resume(26, CPU.z ? REPAIR : 0xc3ae);
    case 0xc3ae:
        change_bit(b + OBJECT_FLAGS, 64, false);
        return resume(22, REPAIR);
    default: abort();
    }
}
/* Type 13 repairs a linked unit and restores a harvester's saved target
 * when the timer runs out. */
static uint32_t repair_unit(void) {
    uint32_t b = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case REPAIR:
        cmp8(m68k_read8(b + OBJECT_TYPE), 13);
        return resume(30, CPU.z ? 0xc3be : AI);
    case 0xc3be: return has_bit(0, b + OBJECT_FLAGS, 14, 0xc4d0, 0xc3cc);
    case 0xc3cc:
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(22, CPU.z ? AI : 0xc3d4);
    case 0xc3d4:
        cmp8(m68k_read8(b + LINKED_UNIT), 255);
        return resume(30, CPU.z ? AI : 0xc3de);
    case 0xc3de:
        word(0, m68k_read16(b + HIT_POINTS));
        cmp16(CPU.d[0], m68k_read16(kind() + MAX_HIT_POINTS));
        return resume(34, CPU.z ? 0xc3e8 : 0xc3ee);
    case 0xc3e8:
        move_word(3, 256);
        return resume(18, 0xc400);
    case 0xc3ee:
        slot_word(m68k_read16(b + HIT_POINTS));
        push_word(m68k_read16(kind() + MAX_HIT_POINTS));
        return call(62, 0x199f6, 0xc3fc);
    case 0xc3fc:
        CPU.a[7] += 2;
        move_word(3, CPU.d[0]);
        return resume(20, 0xc400);
    case 0xc400:
        slot_long(b);
        return call(40, 0x48eb4, 0xc408);
    case 0xc408:
        CPU.a[1] = CPU.a[0];
        word(0, lsl16(sx8(m68k_read8(CPU.a[1] + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(UNIT_TYPES + sx16(CPU.d[0]));
        word(4, m68k_read16(CPU.a[0] + COST));
        slot_word(2);
        push_word(CPU.d[4]);
        return call(134, 0x199d8, 0xc42c);
    case 0xc42c:
        CPU.a[7] += 2;
        CPU.d[4] = sx16(CPU.d[0]);
        cmp32(CPU.d[4], m68k_read32(credits()));
        return resume(52, cond_hi() ? AI : 0xc43a);
    case 0xc43a:
        m68k_write32(credits(), sub32(m68k_read32(credits()), CPU.d[4]));
        cmp16(CPU.d[3], m68k_read16(b + REMAINING));
        return resume(42, cond_hi() ? 0xc44a : 0xc444);
    case 0xc444:
        m68k_write16(b + REMAINING, sub16(m68k_read16(b + REMAINING), CPU.d[3]));
        return resume(22, 0xc450);
    case 0xc44a:
        m68k_write16(b + REMAINING, 0);
        flags_logic16(0);
        return resume(16, 0xc450);
    case 0xc450:
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(22, CPU.z ? 0xc458 : AI);
    case 0xc458:
        CPU.d[0] = lsl32(sx8(m68k_read8(b + LINKED_UNIT)), 2);
        CPU.a[1] = m68k_read32(UNIT_TABLE + CPU.d[0]);
        cmp8(m68k_read8(CPU.a[1] + OBJECT_TYPE), HARVESTER);
        return resume(104, CPU.z ? 0xc474 : 0xc496);
    case 0xc474: {
        CPU.d[0] = sx8(m68k_read8(b + LINKED_UNIT)) << 2;
        CPU.a[0] = m68k_read32(UNIT_TABLE + CPU.d[0]);
        CPU.a[1] = CPU.d[2] = add32(b, 0x4e);
        uint16_t target = m68k_read16(CPU.a[1]);
        m68k_write16(CPU.a[0] + ATTACK_TARGET, target);
        flags_logic16(target);
        return resume(122, 0xc496);
    }
    case 0xc496:
        m68k_write16(b + REMAINING, 0);
        slot_word(2);
        push_long(b);
        return call(70, 0xfa0e, 0xc4a8);
    case 0xc4a8:
        CPU.a[7] += 4;
        return player_check(58, 0xc4b8, AI);
    case 0xc4b8:
        CPU.d[2] = add32(sx16(m68k_read16(PLAYER_HOUSE)), 55);
        slot_word(CPU.d[2]);
        return call(80, 0xa8de, 0xc4ce);
    case 0xc4ce: return resume(10, AI);
    case 0xc4d0:
        flags_logic32(m68k_read32(credits()));
        return resume(26, CPU.z ? AI : 0xc4d6);
    case 0xc4d6:
        change_bit(b + OBJECT_FLAGS, 64, false);
        return resume(22, AI);
    default: abort();
    }
}

static uint32_t computer_orders(void) {
    uint32_t b = CPU.a[2];
    switch (m68k_cur_block) {
    case AI:
        move_word(2, m68k_read16(house() + OBJECT_FLAGS));
        CPU.z = !(CPU.d[2] & 8);
        return resume(30, CPU.z ? EMC : 0xc4e6);
    case 0xc4e6: return has_bit(2, b + OBJECT_FLAGS, 1, 0xc4f2, EMC);
    case 0xc4f2: return player_check(42, EMC, 0xc500);
    case 0xc500:
        flags_logic32(m68k_read32(credits()));
        return resume(26, CPU.z ? EMC : 0xc506);
    case 0xc506:
        word(2, asr16(m68k_read16(kind() + MAX_HIT_POINTS), 1));
        cmp16(CPU.d[2], m68k_read16(b + HIT_POINTS));
        return resume(48, cond_le() ? 0xc520 : 0xc512);
    case 0xc512:
        flags_logic32(m68k_read32(credits()));
        return resume(26, CPU.z ? 0xc520 : 0xc518);
    case 0xc518:
        change_bit(b + OBJECT_FLAGS, 32, true);
        return resume(30, EMC);
    case 0xc520: return has_bit(2, kind() + TYPE_FLAGS, 1, 0xc52c, EMC);
    case 0xc52c:
        flags_logic16(m68k_read16(b + REMAINING));
        return resume(22, CPU.z ? 0xc532 : EMC);
    case 0xc532:
        cmp8(m68k_read8(b + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0xc53a : EMC);
    case 0xc53a:
        slot_long(b);
        return call(40, 0x234fc, 0xc542);
    case 0xc542:
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], 0xffff);
        return resume(26, CPU.z ? EMC : 0xc54a);
    case 0xc54a:
        slot_word(CPU.d[3]);
        push_long(b);
        return call(50, 0xfa84, 0xc554);
    case 0xc554:
        CPU.a[7] += 4;
        return resume(16, EMC);
    default: abort();
    }
}

static uint32_t scripts(void) {
    uint32_t b = CPU.a[2], pc = m68k_cur_block;
    switch (pc) {
    case EMC:
        flags_logic16(CPU.d[7]);
        return resume(14, CPU.z ? NEXT : 0xc55c);
    case 0xc55c:
        flags_logic16(m68k_read16(b + DELAY));
        return resume(22, CPU.z ? 0xc564 : 0xc5ec);
    case 0xc564: case 0xc574: case 0xc586: case 0xc598:
        CPU.a[1] = b + SCRIPT;
        slot_long(CPU.a[1]);
        return call(56, pc == 0xc564 ? 0x16edc : 0x16ef0, pc + 12);
    case 0xc570:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0xc5ac : 0xc574);
    case 0xc580: case 0xc592: case 0xc5a4:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? END : pc + 6);
    case 0xc5aa: return resume(10, 0xc5d0);
    case 0xc5ac:
        slot_long(m68k_read32(b + SCRIPT + 4));
        save(b + SCRIPT);
        return call(76, 0x16e78, 0xc5ba);
    case 0xc5ba:
        CPU.a[7] += 4;
        word(0, sx8(m68k_read8(b + OBJECT_TYPE)));
        slot_word(CPU.d[0]);
        save(b + SCRIPT);
        return call(92, 0x16e9c, 0xc5ce);
    case 0xc5ce:
        CPU.a[7] += 4;
        return resume(16, 0xc5d0);
    case 0xc5d0:
        cmp8(m68k_read8(b + OBJECT_TYPE), 16);
        return resume(30, CPU.z ? 0xc5e0 : 0xc5d8);
    case 0xc5d8:
        cmp8(m68k_read8(b + OBJECT_TYPE), 15);
        return resume(30, CPU.z ? 0xc5e0 : NEXT);
    case 0xc5e0:
        CPU.a[2] = b + DELAY;
        word(0, asr16(m68k_read16(CPU.a[2]), 1));
        m68k_write16(CPU.a[2], CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(56, NEXT);
    case 0xc5ec:
        m68k_write16(b + DELAY, sub16(m68k_read16(b + DELAY), 1));
        return resume(16, NEXT);
    default: abort();
    }
}

static uint32_t finish_tick(void) {
    uint32_t pc = m68k_cur_block, frame = CPU.a[6];
    switch (pc) {
    case NEXT:
        CPU.a[1] = frame - 54;
        slot_long(CPU.a[1]);
        return call(56, 0xb87a, 0xc5fc);
    case 0xc5fc:
        CPU.a[2] = CPU.a[0];
        flags_logic16(m68k_read16(0xffc02c));
        return resume(30, CPU.z ? 0xc63e : 0xc606);
    case 0xc606: case 0xc622:
        flags_logic16(m68k_read16(pc == 0xc606 ? OWN_COUNT : OTHER_COUNT));
        return resume(26, pc + (CPU.z ? 8 : 28));
    case 0xc60e: case 0xc62a:
        slot_word(pc == 0xc62a);
        return call(40, 0x20654, pc + 10);
    case 0xc618: case 0xc634:
        result(CPU.a[0]);
        return resume(14, pc + (CPU.z ? 10 : 4));
    case 0xc61c: case 0xc638: {
        uint32_t count = pc == 0xc61c ? OWN_COUNT : OTHER_COUNT;
        m68k_write16(count, add16(m68k_read16(count), 1));
        return resume(20, pc + 6);
    }
    case 0xc63e:
        result(CPU.a[2]);
        return resume(14, CPU.z ? END : 0xbd94);
    case END:
        for (int i = 3; i <= 7; ++i) CPU.d[i] = m68k_read32(frame - 36 + 4*(i-3));
        for (int i = 2; i <= 5; ++i) CPU.a[i] = m68k_read32(frame - 16 + 4*(i-2));
        CPU.a[7] = frame;
        CPU.a[6] = restore();
        return return_to_caller(112);
    default: abort();
    }
}

native_fn building_tick_lookup(uint32_t pc) {
    if (pc < 0xbcd8 || pc > END) return NULL;
    if (pc < 0xbdd4) return tick_start;
    if (pc < 0xbec6) return special_and_decay;
    if (pc < 0xc054) return upgrade;
    if (pc < 0xc104) return repair_building;
    if (pc < 0xc298) return progress;
    if (pc < REPAIR) return completion;
    if (pc < AI) return repair_unit;
    if (pc < EMC) return computer_orders;
    if (pc < NEXT) return scripts;
    return finish_tick;
}
