/* $D656. Per-building animation, flag visibility, production checks
 * and status icons. The owner loop at $BCD8 supplies the current record. */
#include "unit_internal.h"

enum {
    FRAME = 15, PULSE = 0xffd4b8, FLAG_TIME = 0xffd54c, STEP = 0x47d2,
    DRAW = 0x5ede, FOG_LIMIT = 0xffc224, CHECK_FLAG = 0xdb1a, DONE = 0xddfc
};

static uint32_t jump_by_type(uint32_t table) {
    uint32_t offset = add32(CPU.d[0], CPU.d[0]);
    move_word(0, m68k_read16(table + offset));
    return resume(40, table + sx16(CPU.d[0]));
}

static uint32_t random_delay(unsigned lo, unsigned hi, unsigned cycles, uint32_t next) {
    slot_word(hi);
    push_word(lo);
    return call(cycles, 0x437e, next);
}

static uint32_t tick_down(uint32_t address, unsigned cycles, uint32_t waiting, uint32_t expired) {
    uint8_t delay = sub8(m68k_read8(address), CPU.d[0]);
    m68k_write8(address, delay);
    flags_logic8(delay);
    return resume(cycles, cond_gt() ? waiting : expired);
}

static uint16_t base_tile(void) {
    uint32_t pos = m68k_read32(CPU.a[2] + POSITION);
    CPU.d[0] = (pos >> 8) & 255;
    return add16((pos >> 24) * 64, CPU.d[0]);
}

/* Types 15 and 16 rotate the turret's ground tile between eight facings. */
static uint32_t turret_update(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0xd6a4:
        CPU.d[0] = m68k_read16(b + OBJECT_FLAGS2);
        flags_logic16(CPU.d[0]);
        CPU.z = !(CPU.d[0] & 128);
        return resume(38, CPU.z ? 0xd6b2 : DONE);
    case 0xd6b2: return call(28, STEP, 0xd6b8);
    case 0xd6b8: return tick_down(b + FRAME, 34, DONE, 0xd6c4);
    case 0xd6c4:
        CPU.d[3] = position_tile(m68k_read32(b + POSITION));
        cmp8(m68k_read8(b + OBJECT_TYPE), 16);
        return resume(154, CPU.z ? 0xd6ea : 0xd6f8);
    case 0xd6ea: case 0xd6f8:
        CPU.a[0] = m68k_read32(0x4aa24);
        CPU.d[5] = m68k_read16(CPU.a[0] + (pc == 0xd6ea ? 0x30 : 0x2e));
        flags_logic16(CPU.d[5]);
        return resume(pc == 0xd6ea ? 50 : 40, 0xd704);
    case 0xd704:
        CPU.d[5] *= 2;
        word(5, m68k_read16(CPU.a[0] + CPU.d[5] + 4));
        CPU.d[0] = sx16(CPU.d[3]) << 2;
        CPU.a[0] = m68k_read32(TILE_MAP);
        word(0, sub16(m68k_read16(CPU.a[0] + CPU.d[0]) & 511, CPU.d[5]));
        word(4, CPU.d[0]);
        return random_delay(0, 2, 154, 0xd730);
    case 0xd730:
        CPU.a[7] += 2;
        word(0, CPU.d[0] - 1);
        word(4, (CPU.d[4] + CPU.d[0]) & 7);
        word(5, (CPU.d[5] + CPU.d[4]) & 511);
        CPU.d[2] = sx16(CPU.d[3]) << 2;
        CPU.a[0] = m68k_read32(TILE_MAP) + CPU.d[2];
        word(2, add16(m68k_read16(CPU.a[0]) & 0xfe00, CPU.d[5]));
        m68k_write16(CPU.a[0], CPU.d[2]);
        slot_word(CPU.d[3]);
        return call(180, DRAW, 0xd762);
    case 0xd762: return random_delay(100, 125, 54, 0xd770);
    case 0xd770:
        CPU.a[7] += 2;
        m68k_write8(b + FRAME, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(28, 0xd776);
    case 0xd776: return resume(10, DONE);
    default: abort();
    }
}

/* The same redraw and reveal sequence is unrolled for five cells. Two
 * copies exchange D0 and D2. Retain that detail across the nested calls. */
static uint32_t draw_phase(unsigned index, uint32_t source, unsigned cycles, uint32_t back) {
    unsigned data = index ^ 2;
    CPU.d[index] = sx16(CPU.d[3]) << 2;
    CPU.a[1] = m68k_read32(TILE_MAP) + CPU.d[index];
    word(data, m68k_read16(source) & 511);
    word(index, add16(m68k_read16(CPU.a[1]) & 0xfe00, CPU.d[data]));
    m68k_write16(CPU.a[1], CPU.d[index]);
    slot_word(CPU.d[3]);
    return call(cycles, DRAW, back);
}

static uint32_t reveal(unsigned pos, unsigned x, unsigned cycles, uint32_t back) {
    slot_word(1);
    uint32_t tile = CPU.d[3];
    CPU.d[x] = tile & 63;
    CPU.d[pos] = add32(((tile & 0xfc0) << 18) | (CPU.d[x] << 8), 0x800080);
    push_long(CPU.d[pos]);
    return call(cycles, 0x19ffe, back);
}

static uint32_t fog_test(unsigned reg, uint32_t hidden, uint32_t visible) {
    CPU.d[reg] = sx16(CPU.d[reg]);
    CPU.d[0] = m68k_read16(FOG_LIMIT);
    cmp32(CPU.d[reg], CPU.d[0]);
    return resume(44, cond_ge() ? hidden : visible);
}

static uint32_t animated_cells(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0xd77a:
        cmp16(m68k_read16(b), 73);
        return resume(26, cond_ge() ? CHECK_FLAG : 0xd782);
    case 0xd782:
        word(2, add16(m68k_read16(b), m68k_read16(b)));
        CPU.a[3] = PULSE + sx16(CPU.d[2]);
        flags_logic8(m68k_read8(b + FRAME));
        return resume(62, CPU.n ? 0xd794 : 0xd7a6);
    case 0xd794: return random_delay(72, 84, 54, 0xd7a2);
    case 0xd7a2:
        CPU.a[7] += 2;
        m68k_write8(CPU.a[3], CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(24, 0xd7a6);
    case 0xd7a6:
        cmp16(m68k_read16(b + BUILDING_STATE), 1);
        return resume(30, CPU.z ? 0xd7b6 : 0xd7ae);
    case 0xd7ae:
        flags_logic8(m68k_read8(CPU.a[3] + 1));
        return resume(22, CPU.z ? CHECK_FLAG : 0xd7b6);
    case 0xd7b6: return call(28, STEP, 0xd7bc);
    case 0xd7bc: return tick_down(CPU.a[3], 26, CHECK_FLAG, 0xd7c4);
    case 0xd7c4:
        m68k_write8(CPU.a[3]++, 20);
        word(5, (m68k_read8(CPU.a[3]) + 1) & 3);
        m68k_write8(CPU.a[3], CPU.d[5]);
        CPU.d[3] = base_tile();
        cmp8(m68k_read8(b + OBJECT_TYPE), 12);
        return resume(210, CPU.z ? 0xd7fe : 0xd8a8);
    case 0xd7fe:
        word(3, CPU.d[3] + 2);
        CPU.a[0] = 0x6ba0c;
        word(1, CPU.d[5] * 2);
        return draw_phase(2, CPU.a[0] + sx16(CPU.d[1]), 182, 0xd832);
    case 0xd89a:
        word(3, add16(CPU.d[3], 64));
        CPU.a[0] = 0x6ba1c;
        return resume(42, 0xda88);
    case 0xd8a8: case 0xd946: case 0xd9e2:
        word(3, CPU.d[3] + (pc == 0xd8a8 ? 65 : pc == 0xd946 ? 1 : 64));
        CPU.a[0] = (pc == 0xd8a8 ? 0x6ba2c : pc == 0xd946 ? 0x6ba3c : 0x6ba5c)
                   + sx16(CPU.d[5] * 2);
        if (pc == 0xd946) return draw_phase(0, CPU.a[0], 184, 0xd97a);
        return draw_phase(2, CPU.a[0], 188, pc == 0xd8a8 ? 0xd8de : 0xda18);
    case 0xda80:
        word(3, sub16(CPU.d[3], 1));
        CPU.a[0] = 0x6ba4c;
        return resume(28, 0xda88);
    case 0xda88:
        word(5, CPU.d[5] * 2);
        return draw_phase(0, CPU.a[0] + sx16(CPU.d[5]), 150, 0xdab2);
    case 0xd832: case 0xd8de: case 0xd97a: case 0xda18: case 0xdab2:
        flags_logic16(CPU.d[0]);
        return resume(14, pc + (CPU.z ? 104 : 4));
    case 0xd836: case 0xd8e2: case 0xd97e: case 0xda1c: case 0xdab6: {
        unsigned reg = pc == 0xd97e || pc == 0xdab6 ? 2 : 0;
        CPU.d[reg] = sx16(CPU.d[3]) << 2;
        CPU.a[1] = m68k_read32(TILE_MAP);
        word(reg, lsr16(m68k_read16(CPU.a[1] + CPU.d[reg]), 9));
        CPU.d[reg ^ 2] = 9;
        move_word(4, CPU.d[reg]);
        return resume(106, pc + (cond_le() ? 100 : 28));
    }
    case 0xd852: case 0xd8fe: case 0xd99a: case 0xda38: case 0xdad2:
        return fog_test(4, pc + 72, pc + 14);
    case 0xd860: case 0xd90c: case 0xda46: return reveal(0, 2, 186, pc + 48);
    case 0xd9a8: case 0xdae0: return reveal(2, 0, 186, pc + 48);
    case 0xd890: case 0xd93c: case 0xd9d8: case 0xda76: case 0xdb10:
        CPU.a[7] += 4;
        slot_word(CPU.d[3]);
        return call(52, DRAW, pc + 10);
    default: abort();
    }
}
static uint32_t flag_update(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case CHECK_FLAG:
        cmp16(m68k_read16(b), 73);
        return resume(26, cond_ge() ? 0xdc36 : 0xdb22);
    case 0xdb22:
        CPU.a[3] = FLAG_TIME + sx16(m68k_read16(b));
        flags_logic8(m68k_read8(b + FRAME));
        return resume(54, CPU.n ? 0xdb30 : 0xdb48);
    case 0xdb30:
        m68k_write8(b + FRAME, 1);
        return random_delay(67, 81, 70, 0xdb44);
    case 0xdb44:
        CPU.a[7] += 2;
        m68k_write8(CPU.a[3], CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(24, 0xdb48);
    case 0xdb48: return call(28, STEP, 0xdb4e);
    case 0xdb4e:
        CPU.a[1] = m68k_read32(BUILDING_TYPE_INFO);
        word(4, m68k_read16(CPU.a[1] + FOOTPRINT));
        return tick_down(CPU.a[3], 58, 0xdc36, 0xdb60);
    case 0xdb60:
        m68k_write8(CPU.a[3], 7);
        word(0, sx8(m68k_read8(b + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(54, CPU.z ? 0xdc08 : 0xdb74);
    case 0xdb74: {
        uint16_t tile = base_tile();
        word(3, tile + m68k_read16(0x6b9fc + sx16(CPU.d[4] * 2)));
        CPU.d[5] = sx16(CPU.d[3]) << 2;
        CPU.a[1] = m68k_read32(TILE_MAP);
        word(5, lsr16(m68k_read16(CPU.a[1] + CPU.d[5]), 9));
        CPU.d[0] = 9;
        flags_logic16(CPU.d[5]);
        return resume(272, cond_le() ? 0xdbfa : 0xdbbc);
    }
    case 0xdbbc: return fog_test(5, 0xdbfa, 0xdbca);
    case 0xdbca:
        CPU.d[0] = 10;
        return reveal(2, 3, 182, 0xdbf8);
    case 0xdbf8:
        CPU.a[7] += 4;
        return resume(16, 0xdbfa);
    case 0xdbfa: return fog_test(5, 0xdc36, 0xdc08);
    case 0xdc08:
        CPU.a[1] = b + OBJECT_FLAGS2;
        slot_long(CPU.a[1]);
        word(0, sx8(m68k_read8(b + HOUSE)));
        push_word(CPU.d[0]);
        push_word(CPU.d[4]);
        push_long(m68k_read32(b + POSITION));
        return call(122, 0xb3e0, 0xdc22);
    case 0xdc22:
        CPU.a[7] += 8;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xdc36 : 0xdc28);
    case 0xdc28:
        byte(2, add8(m68k_read8(b + FRAME), 1) & 7);
        m68k_write8(b + FRAME, CPU.d[2]);
        flags_logic8(CPU.d[2]);
        return resume(44, 0xdc36);
    default: abort();
    }
}

static uint32_t test_flags(unsigned field, unsigned bit, uint32_t set, uint32_t clear) {
    CPU.d[2] = m68k_read16(CPU.a[2] + field);
    flags_logic16(CPU.d[2]);
    CPU.z = !(CPU.d[2] & (1 << bit));
    return resume(38, CPU.z ? clear : set);
}

static uint32_t update_status(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0xdc36: case 0xdcee: case 0xdd5a: case 0xdd90: case 0xdd9a: {
        uint32_t target = pc == 0xdc36 ? 0xdea0 : pc == 0xdd90 ? 0x9ad6 :
                          pc == 0xdd9a ? 0x9a32 : 0x9a2e;
        slot_long(b);
        return call(40, target, pc + 8);
    }
    case 0xdc3e:
        word(0, sx8(m68k_read8(b + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0xdc4e : 0xddf6);
    case 0xdc4e:
        flags_logic16(m68k_read16(b + HIT_POINTS));
        return resume(22, CPU.z ? 0xddf6 : 0xdc56);
    case 0xdc56:
        m68k_write16(0xffdbee, m68k_read16(0xffdbee) + 1);
        m68k_write8(b + OBJECT_FLAGS2, m68k_read8(b + OBJECT_FLAGS2) & ~1);
        CPU.d[0] = sub32(sx8(m68k_read8(b + OBJECT_TYPE)), 2);
        return resume(88, CPU.n ? DONE : 0xdc70);
    case 0xdc70:
        cmp32(CPU.d[0], 9);
        return resume(32, cond_gt() ? DONE : 0xdc7a);
    case 0xdc7a: return jump_by_type(0xdc84);
    case 0xdc98:
        flags_logic16(m68k_read16(0xffbea2));
        return resume(26, CPU.z ? 0xdca0 : 0xdca6);
    case 0xdca0: case 0xdd0a: case 0xddd2: case 0xddee: {
        uint8_t old = m68k_read8(b + OBJECT_FLAGS2);
        CPU.z = !(old & 1);
        m68k_write8(b + OBJECT_FLAGS2, old | 1);
        if (pc == 0xdca0 || pc == 0xdd0a) return resume(20, pc + 6);
        return resume(30, DONE);
    }
    case 0xdca6: return test_flags(OBJECT_FLAGS2, 15, 0xdcd0, 0xdcb2);
    case 0xdcb2: return test_flags(OBJECT_FLAGS2, 13, 0xdcbe, 0xdcd0);
    case 0xdcbe: case 0xdcdc: case 0xdd2a: case 0xdd48:
        slot_word(pc < 0xdd00 ? 3 : 6);
        push_long(b);
        return call(54, pc == 0xdcbe || pc == 0xdd2a ? 0x9a62 : 0x9b26, pc + 12);
    case 0xdcca: case 0xdce8: case 0xdd36: case 0xdd54:
        CPU.a[7] += 4;
        return resume(26, DONE);
    case 0xdcd0: return test_flags(OBJECT_FLAGS, 13, 0xdcdc, 0xdcee);
    case 0xdcf6: case 0xdd62: case 0xdd98: case 0xdda2: return resume(10, DONE);
    case 0xdcfa:
        cmp8(m68k_read8(b + HOUSE), 1);
        return resume(30, CPU.z ? 0xdd02 : 0xdd10);
    case 0xdd02:
        flags_logic16(m68k_read16(0xffc72c));
        return resume(26, CPU.z ? 0xdd10 : 0xdd0a);
    case 0xdd10:
        flags_logic16(m68k_read16(b + 0x56));
        return resume(22, CPU.z ? 0xdd16 : 0xdd3c);
    case 0xdd16:
        flags_logic16(m68k_read16(0xffdc4c));
        return resume(26, CPU.z ? 0xdd1e : 0xdd3c);
    case 0xdd1e: return test_flags(OBJECT_FLAGS2, 8, 0xdd3c, 0xdd2a);
    case 0xdd3c: return test_flags(OBJECT_FLAGS, 13, 0xdd48, 0xdd5a);
    case 0xdd66: return test_flags(OBJECT_FLAGS, 13, DONE, 0xdd74);
    case 0xdd74: return test_flags(OBJECT_FLAGS, 1, 0xdd80, 0xdd9a);
    case 0xdd80:
        CPU.a[1] = m68k_read32(0xffc278);
        word(0, m68k_read16(CPU.a[1] + 28));
        cmp16(CPU.d[0], m68k_read16(CPU.a[1] + 26));
        return resume(54, cond_le() ? 0xdd9a : 0xdd90);
    case 0xdda4:
        word(0, sx8(m68k_read8(b + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0xddb2);
    case 0xddb2:
        CPU.a[3] = CPU.a[0];
        flags_logic16(m68k_read16(0xffc72c));
        return resume(30, CPU.z ? 0xddbc : 0xddc6);
    case 0xddbc:
        word(0, m68k_read16(CPU.a[3] + 6));
        cmp16(CPU.d[0], m68k_read16(CPU.a[3] + 8));
        return resume(34, CPU.c ? DONE : 0xddc6);
    case 0xddc6: case 0xdde2: return test_flags(OBJECT_FLAGS2, 1, DONE, pc + 12);
    case 0xddda:
        flags_logic16(m68k_read16(0xffc728));
        return resume(16, 0xdde0);
    case 0xdde0: return resume(10, CPU.z ? 0xdde2 : DONE);
    case 0xddf6: {
        uint16_t count = add16(m68k_read16(0xffdbec), 1);
        m68k_write16(0xffdbec, count);
        return resume(20, DONE);
    }
    case DONE:
        CPU.a[7] += 8;
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

static uint32_t update(void) {
    switch (m68k_cur_block) {
    case STEP:
        move_word(0, m68k_read16(0xfffffe));
        return return_to_caller(28);
    case 0xd656:
        save(CPU.a[3]);
        save(CPU.a[2]);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CURRENT_BUILDING);
        result(sx8(m68k_read8(CPU.a[2] + OBJECT_TYPE)));
        return resume(118, CPU.n ? CHECK_FLAG : 0xd66e);
    case 0xd66e:
        cmp32(CPU.d[0], 16);
        return resume(32, cond_gt() ? CHECK_FLAG : 0xd678);
    case 0xd678: return jump_by_type(0xd682);
    default: abort();
    }
}

native_fn building_update_lookup(uint32_t pc) {
    if (pc == STEP || (pc >= 0xd656 && pc <= 0xd678)) return update;
    if (pc >= 0xd6a4 && pc <= 0xd776) return turret_update;
    if (pc >= 0xd77a && pc < CHECK_FLAG) return animated_cells;
    if (pc >= CHECK_FLAG && pc < 0xdc36) return flag_update;
    if (pc >= 0xdc36 && pc <= DONE) return update_status;
    return NULL;
}
