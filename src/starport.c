/* Starport inventory, rolled prices and animated panel. Only nonnegative
 * entries in the scenario's 28-word supply list become offers. */
#include "unit_internal.h"

enum { STOCK = 0xffc2a0, OFFERS = 0xffc2d8, GRID = 0xffbfcc, CURSOR = 0xffbfc0,
       PRICE_TIMER = 0xffbf88, ORDER_TOTAL = 0xffbff4, POOL = 0xfffff5b0,
       FRAME = 0xffe01a, WINDOW = 0xffe01e, SHIP = 0xffbffe, LIGHT = 0xffc00a };

static uint32_t price(void) {
    switch (m68k_cur_block) {
    case 0x27330: case 0x2733e:
        if (m68k_cur_block == 0x2733e) {
            CPU.a[7] += 4;
            CPU.d[0] = sx16(CPU.d[0]);
            push_long(CPU.d[0]);
        }
        push_word(50);
        push_word(0);
        return m68k_cur_block == 0x27330 ? call(56, 0x437e, 0x2733e) : call(90, 0x437e, 0x27352);
    case 0x27352: {
        CPU.a[7] += 4;
        uint32_t percent = sx16(CPU.d[0]) + restore() + 60;
        uint16_t base = m68k_read16(CPU.a[7] + 4);
        CPU.d[2] = (percent >> 16) * base;
        CPU.d[0] = (percent & 65535) * base;
        uint16_t high = add16(CPU.d[0] >> 16, CPU.d[2]);
        CPU.d[1] = ((uint32_t)high << 16) | (uint16_t)CPU.d[0];
        push_long(CPU.d[1]);
        result(100);
        return call(290, 0x49b42, 0x2737c);
    }
    case 0x2737c:
        CPU.d[0] = restore();
        move_word(0, CPU.d[1]);
        return return_to_caller(32);
    default: abort();
    }
}

static uint32_t inventory(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x8f10:
        save_regs(3, 6, 2, 5);
        m68k_write32(GRID - 4, 0);
        CPU.a[1] = GRID;
        CPU.d[1] = UINT32_MAX;
        for (unsigned i = 0; i < 16; i += 4) m68k_write32(GRID + i, -1);
        m68k_write16(GRID + 16, -1);
        CPU.d[5] = 0;
        CPU.a[0] = CPU.a[5] = STOCK;
        m68k_write32(GRID, 0x1c1d1eff);
        flags_logic8(m68k_read8(0xffbfb4));
        return resume(256, CPU.z ? 0x8f42 : 0x8f48);
    case 0x8f42: case 0x8f50: {
        unsigned index = pc == 0x8f42 ? 1 : 2;
        m68k_write8(CPU.a[1] + index, 30 + index);
        flags_logic8(30 + index);
        return resume(16, pc + 6);
    }
    case 0x8f48:
        flags_logic8(m68k_read8(0xffbfb5));
        return resume(26, CPU.z ? 0x8f50 : 0x8f56);
    case 0x8f56:
        CPU.a[1] += 3;
        CPU.a[2] = CPU.a[1];
        return resume(20, 0x8f5a);
    case 0x8f5a:
        word(1, add16(CPU.d[1], 1));
        cmp32(CPU.a[0], OFFERS);
        return resume(32, cond_ge() ? 0x8f6e : 0x8f64);
    case 0x8f64:
        flags_logic16(m68k_read16(CPU.a[0]));
        CPU.a[0] += 2;
        return resume(18, cond_lt() ? 0x8f5a : 0x8f68);
    case 0x8f68:
        m68k_write8(CPU.a[1]++, CPU.d[1]);
        word(5, add16(CPU.d[5], 1));
        return resume(26, 0x8f5a);
    case 0x8f6e:
        word(6, m68k_read16(PRICE_TIMER));
        CPU.a[3] = OFFERS;
        CPU.a[4] = 0x6c5b4;
        CPU.d[3] = CPU.d[4] = 0;
        CPU.d[5] = 9;
        flags_logic32(9);
        return resume(80, 0x8f86);
    case 0x8f86:
        byte(3, m68k_read8(CPU.a[2]++));
        flags_logic8(CPU.d[3]);
        return resume(18, cond_ge() ? 0x8f9a : 0x8f8a);
    case 0x8f8a:
        /* Repeated empty slots all invalidate the same end record. */
        CPU.d[1] = UINT32_MAX;
        flags_logic32(-1);
        m68k_write32(CPU.a[3] + 2, -1);
        m68k_write32(CPU.a[3] + 4, -1);
        m68k_write32(CPU.a[3] + 8, -1);
        return resume(66, 0x8fd2);
    case 0x8f9a:
        m68k_write16(CPU.a[3], CPU.d[3]);
        m68k_write8(CPU.a[3] + 2, CPU.d[4]);
        m68k_write8(CPU.a[3] + 3, m68k_read8(CPU.a[5] + 1 + sx16(2 * CPU.d[3])));
        CPU.d[0] = CPU.d[3];
        word(0, lsl16(CPU.d[0], 2));
        CPU.a[0] = m68k_read32(CPU.a[4] + sx16(CPU.d[0]));
        m68k_write32(CPU.a[3] + 8, CPU.a[0]);
        flags_logic16(CPU.d[6]);
        return resume(116, cond_gt() ? 0x8fca : 0x8fba);
    case 0x8fba:
        push_word(m68k_read16(CPU.a[0] + 22));
        return call(46, 0x27330, 0x8fc4);
    case 0x8fc4:
        CPU.a[7] += 2;
        m68k_write16(CPU.a[3] + 4, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(28, 0x8fca);
    case 0x8fca:
        m68k_write16(CPU.a[3] + 6, CPU.d[4]);
        flags_logic16(CPU.d[4]);
        CPU.a[3] += 12;
        return resume(28, 0x8fd2);
    case 0x8fd2: return resume(10, dbra_word(5) ? 0x8f86 : 0x8fd6);
    case 0x8fd6:
        flags_logic16(CPU.d[6]);
        return resume(14, cond_gt() ? 0x8fe2 : 0x8fda);
    case 0x8fda:
        m68k_write16(PRICE_TIMER, 18000);
        flags_logic16(18000);
        return resume(20, 0x8fe2);
    case 0x8fe2:
        restore_regs(3, 6, 2, 5);
        return return_to_caller(92);
    default: abort();
    }
}

static uint32_t make_sprite(uint32_t object, uint32_t shape, unsigned cycles, uint32_t back) {
    CPU.d[0] = object;
    CPU.d[1] = 64;
    flags_logic32(64);
    CPU.a[0] = shape;
    CPU.a[1] = POOL;
    return call(cycles, 0x1000, back);
}

static uint32_t setup(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x8dd4:
        save_regs(2, 2, 2, 4);
        return call(68, 0xfe4, 0x8ddc);
    case 0x8ddc: case 0x8df4:
        if (pc == 0x8ddc) m68k_write16(ORDER_TOTAL, 0);
        CPU.a[0] = pc == 0x8ddc ? 0xa6c90 : 0xa6c50;
        CPU.a[1] = m68k_read32(CPU.a[7] + 20) + (pc == 0x8ddc ? 0 : 64);
        result(pc == 0x8ddc ? 31 : 7);
        return resume(pc == 0x8ddc ? 60 : 76, pc == 0x8ddc ? 0x8dee : 0x8e08);
    case 0x8dee: case 0x8e08: case 0x8e7c: {
        uint32_t pair = m68k_read32(CPU.a[0]);
        CPU.a[0] += 4;
        m68k_write32(CPU.a[1], pair);
        CPU.a[1] += 4;
        flags_logic32(pair);
        return resume(30, dbra_word(0) ? pc : pc + 6);
    }
    case 0x8e0e:
        CPU.a[0] = sx16(0xf3b0);
        CPU.a[1] = POOL;
        return call(56, 0x131e, 0x8e1a);
    case 0x8e1a:
        CPU.a[1] = POOL;
        return call(44, 0x9bc8, 0x8e24);
    case 0x8e24:
        m68k_write8(CURSOR + 4, 255);
        m68k_write32(CURSOR, 0x200030);
        return make_sprite(CURSOR, 0x4a13c, 120, 0x8e46);
    case 0x8e46:
        m68k_write16(CURSOR + 6, CPU.d[0]);
        CPU.a[0] = 0x49fbc;
        CPU.d[1] = 0x7c0000c0;
        result(2);
        return call(80, 0x38e, 0x8e5e);
    case 0x8e5e: return call(18, 0x8f10, 0x8e62);
    case 0x8e62: return call(28, 0x8fe8, 0x8e68);
    case 0x8e68:
        CPU.d[0] = 0;
        move_word(0, sx8(m68k_read8(GRID)));
        return call(46, 0x905a, 0x8e76);
    case 0x8e76:
        CPU.a[1] = m68k_read32(CPU.a[7] + 20);
        result(7);
        return resume(24, 0x8e7c);
    case 0x8e82:
        CPU.a[0] = 0x4f6c0;
        word(0, m68k_read16(0x4f6be));
        CPU.d[2] = CPU.d[0];
        CPU.d[0] = 2;
        CPU.d[1] = 0x80000000 | lsr16(CPU.d[2], 1);
        return call(94, 0x38e, 0x8e9c);
    case 0x8e9c: return call(18, 0x821a, 0x8ea0);
    case 0x8ea0: return make_sprite(SHIP, 0x4a68e, 80, 0x8eb6);
    case 0x8eb6:
        m68k_write16(0xffbff6, CPU.d[0]);
        m68k_write16(0xffbff8, 11);
        m68k_write32(0xffbffa, 0);
        m68k_write16(0xffc004, 0);
        m68k_write16(0xffc006, 0);
        return make_sprite(LIGHT, 0x4a704, 170, 0x8eec);
    case 0x8eec:
        CPU.cycles += 148;
        m68k_write16(0xffc010, CPU.d[0]);
        m68k_write32(0xffbfbc, m68k_read32(FRAME));
        set_sr(0x2700);
        m68k_write32(0xffffe002, 0x4500);
        set_sr(0x2000);
        restore_regs(2, 2, 2, 4);
        return restore();
    case 0x8fe8:
        save_regs(2, 4, 2, 5);
        CPU.a[2] = GRID;
        CPU.a[3] = 0x4a56e;
        CPU.d[4] = 0x6000;
        flags_logic32(CPU.d[4]);
        CPU.a[4] = 0x70c9c;
        return resume(140, 0x9004);
    case 0x9004:
        CPU.a[5] = 0xffbfde;
        CPU.d[2] = 11;
        flags_logic32(11);
        return resume(28, 0x900c);
    case 0x900c:
        CPU.d[3] = m68k_read8(CPU.a[2]++);
        cmp8(CPU.d[3], 255);
        return resume(38, CPU.z ? 0x904e : 0x9016);
    case 0x9016:
        return make_sprite(CPU.a[3], m68k_read32(CPU.a[3] + 4), 68, 0x9026);
    case 0x9026:
        m68k_write16(CPU.a[0] + 6, m68k_read16(CPU.a[0] + 6) | CPU.d[4]);
        m68k_write16(CPU.a[5], CPU.a[0]);
        CPU.a[5] += 2;
        word(3, CPU.d[3] << 2);
        CPU.a[0] = m68k_read32(CPU.a[4] + sx16(CPU.d[3]));
        CPU.d[0] = 2;
        CPU.a[1] = m68k_read32(CPU.a[3] + 4);
        CPU.d[1] = ((uint32_t)lsl16(m68k_read16(CPU.a[1] + 10), 5) << 16) | 192;
        flags_logic16(192);
        return call(138, 0x38e, 0x9048);
    case 0x9048:
        CPU.a[3] += 8;
        return resume(26, dbra_word(2) ? 0x900c : 0x904e);
    case 0x904e:
        restore_regs(2, 4, 2, 5);
        return return_to_caller(84);
    default: abort();
    }
}

static bool count_down(uint32_t address) {
    m68k_write16(address, sub16(m68k_read16(address), 1));
    return cond_ge();
}

static uint32_t animate(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x88d6: return resume(30, count_down(0xffbffa) ? 0x8996 : 0x88e0);
    case 0x88e0:
        m68k_write16(0xffbffa, m68k_read16(0xffbff8));
        return resume(58, count_down(0xffbffc) ? 0x891a : 0x88f2);
    case 0x88f2: case 0x899e: case 0x89fc: case 0x8ab4:
        if (pc == 0x88f2) m68k_write16(0xffbffc, 9);
        CPU.d[0] = pc == 0x8ab4 ? 0 : pc == 0x89fc ? 4 : 7;
        CPU.d[1] = pc == 0x8ab4 ? 3 : pc == 0x89fc ? 11 : pc == 0x88f2 ? 17 : 27;
        flags_logic32(CPU.d[1]);
        return call(pc == 0x88f2 ? 60 : 40, 0xc0c, pc == 0x88f2 ? 0x8902 : pc + 8);
    case 0x8902:
        m68k_write16(0xffbff8, CPU.d[0] & 255);
        result(m68k_read32(FRAME));
        move_word(0, CPU.d[0] & 1);
        m68k_write8(0xffc003, CPU.d[0]);
        return resume(72, 0x891a);
    case 0x891a:
        word(0, m68k_read16(0xffbffc));
        flags_logic8(m68k_read8(0xffc003));
        return resume(42, cond_gt() ? 0x892e : 0x8928);
    case 0x8928:
        word(0, add16(0u - CPU.d[0], 9));
        return resume(16, 0x892e);
    case 0x892e: {
        word(0, lsl16(CPU.d[0], 3));
        uint32_t at = 0x8946 + sx16(CPU.d[0]);
        m68k_write32(SHIP, m68k_read32(at));
        CPU.a[0] = sx16(m68k_read16(0xffbff6));
        uint32_t shape = m68k_read32(at + 4);
        m68k_write32(CPU.a[0] + 8, shape);
        flags_logic32(shape);
        return resume(104, 0x8996);
    }
    case 0x8996: return resume(30, count_down(0xffc004) ? 0x89f2 : 0x899e);
    case 0x89a6: case 0x8a04: {
        bool first = pc == 0x89a6;
        m68k_write16(first ? 0xffc004 : 0xffc006, sx8(CPU.d[0]));
        uint32_t index = m68k_read32(FRAME) & (first ? 3 : 15);
        CPU.a[0] = first ? 0x89d2 + 8*index : 0x8a32 + 6*index;
        CPU.d[0] = 2;
        uint16_t dest = add16(m68k_read16(WINDOW), first ? 0x842 : 0x9a);
        CPU.d[1] = ((uint32_t)dest << 16) | (first ? 4 : 3);
        flags_logic16(CPU.d[1]);
        return call(first ? 148 : 208, 0x38e, first ? 0x89d0 : 0x8a30);
    }
    case 0x89d0: return resume(10, 0x89f2);
    case 0x89f2: return resume(30, count_down(0xffc006) ? 0x8a92 : 0x89fc);
    case 0x8a30: return resume(10, 0x8a92);
    case 0x8a92:
        flags_logic16(m68k_read16(0xffc00e));
        return resume(26, CPU.z ? 0x8aa4 : 0x8a9a);
    case 0x8a9a: return resume(30, count_down(0xffc014) ? 0x8aee : 0x8aa2);
    case 0x8aa2: return resume(10, 0x8ab4);
    case 0x8aa4:
        m68k_write16(0xffc014, add16(m68k_read16(0xffc014), 1));
        cmp16(m68k_read16(0xffc014), 179);
        return resume(54, cond_le() ? 0x8aee : 0x8ab4);
    case 0x8abc:
        CPU.d[1] = 11;
        word(0, lsl16(CPU.d[0], 11));
        CPU.a[0] = sx16(m68k_read16(0xffc010));
        m68k_write16(CPU.a[0] + 6, m68k_read16(CPU.a[0] + 6) & 0xe7ff);
        m68k_write16(CPU.a[0] + 6, m68k_read16(CPU.a[0] + 6) | CPU.d[0]);
        m68k_write16(0xffc014, 0);
        flags_logic16(0);
        return call(110, 0xe42, 0x8ada);
    case 0x8ada:
        move_word(0, CPU.d[0] & 1);
        m68k_write16(0xffc00e, CPU.d[0]);
        return resume(38, CPU.z ? 0x8aee : 0x8ae6);
    case 0x8ae6:
        m68k_write16(0xffc014, 179);
        flags_logic16(179);
        return resume(20, 0x8aee);
    case 0x8aee:
        word(0, lsl16(m68k_read16(0xffc014), 2));
        CPU.a[1] = 0x8b08 + sx16(CPU.d[0]);
        m68k_write16(LIGHT + 2, m68k_read16(CPU.a[1]));
        CPU.a[1] += 2;
        m68k_write16(LIGHT, m68k_read16(CPU.a[1]));
        flags_logic16(m68k_read16(LIGHT));
        return return_to_caller(104);
    default: abort();
    }
}

native_fn starport_lookup(uint32_t pc) {
    if (pc >= 0x88d6 && pc <= 0x8aee) return animate;
    if (pc >= 0x8dd4 && pc <= 0x8eec) return setup;
    if (pc >= 0x8f10 && pc <= 0x8fe2) return inventory;
    if (pc >= 0x8fe8 && pc <= 0x904e) return setup;
    if (pc >= 0x27330 && pc <= 0x2737c) return price;
    return NULL;
}
