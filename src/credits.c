/* $11F34 animates the balance toward the house's current credits.
 * Keep the last published value, rolling counter and signed fraction
 * separate. They need not agree, particularly while counting down. */
#include "unit_internal.h"

enum {
    SHOWN = 0xffc058, TICKS = 0xffc594, CADENCE = 0xffd6b4, NEXT_TICK = 0xffd6b8,
    FRACTION = 0xffd6bc, ROLLING = 0xffd6c0, DIGITS = 0xffc85a, WARNING = 0xffc862,
    VISIBLE_TIME = 0xffc864, DELAY = 0xffc866, PANEL = 0xffc752, STEP = 0xffc757
};

static uint32_t warning(void) {
    switch (m68k_cur_block) {
    case 0x99a8:
        CPU.a[0] = sx16(m68k_read16(WARNING));
        flags_logic16(m68k_read16(CPU.a[7] + 4));
        return resume(38, CPU.z ? 0x99e8 : 0x99b4);
    case 0x99b4:
        CPU.z = !(m68k_read8(CPU.a[0] + 7) & 1);
        return resume(26, CPU.z ? 0x9a06 : 0x99bc);
    case 0x99bc:
        word(0, m68k_read16(0xfffffe));
        flags_logic16(m68k_read16(DELAY));
        return resume(38, cond_ge() ? 0x9a00 : 0x99c8);
    case 0x99c8:
        m68k_write16(VISIBLE_TIME, sub16(m68k_read16(VISIBLE_TIME), CPU.d[0]));
        return resume(26, CPU.n ? 0x99d4 : 0x99d0);
    case 0x99d0: return resume(16, 0x13e4);
    case 0x99d4:
        m68k_write16(DELAY, 900);
        m68k_write16(VISIBLE_TIME, 60);
        flags_logic16(60);
        return resume(56, 0x1316);
    case 0x99e8: {
        m68k_write16(VISIBLE_TIME, 90);
        m68k_write16(DELAY, 0);
        flags_logic16(0);
        uint8_t old = m68k_read8(CPU.a[0] + 7);
        m68k_write8(CPU.a[0] + 7, old | 1);
        CPU.z = !(old & 1);
        return resume(72, 0x1316);
    }
    case 0x9a00:
        m68k_write16(DELAY, sub16(m68k_read16(DELAY), CPU.d[0]));
        return resume(16, 0x9a06);
    case 0x9a06: return return_to_caller(16);
    default: abort();
    }
}

/* Skip the unchanged prefix, then queue every remaining glyph. */
static uint32_t glyphs(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xa5d6:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        CPU.d[0] = 0;
        CPU.a[3] = DIGITS;
        CPU.d[2] = 0x10f6c0;
        flags_logic32(CPU.d[2]);
        return resume(92, 0xa5ec);
    case 0xa5ec: case 0xa5fe:
        byte(0, m68k_read8(CPU.a[2]++));
        flags_logic8(CPU.d[0]);
        return resume(18, CPU.z ? 0xa628 : pc + 4);
    case 0xa5f0:
        cmp8(CPU.d[0], m68k_read8(CPU.a[3]++));
        return resume(18, CPU.z ? 0xa5f4 : 0xa5fa);
    case 0xa5f4: case 0xa622:
        word(2, add16(CPU.d[2], 32));
        return resume(22, pc == 0xa5f4 ? 0xa5ec : 0xa5fe);
    case 0xa5fa:
        --CPU.a[2];
        --CPU.a[3];
        return resume(32, 0xa5fe);
    case 0xa602:
        m68k_write8(CPU.a[3]++, CPU.d[0]);
        word(0, sub16(CPU.d[0], ' '));
        return resume(30, CPU.z ? 0xa610 : 0xa60a);
    case 0xa60a:
        word(0, lsl16(CPU.d[0] - 15, 5));
        return resume(26, 0xa610);
    case 0xa610:
        CPU.a[0] = 0x50acc + CPU.d[0];
        CPU.d[0] = 2;
        CPU.d[1] = (CPU.d[2] << 16) | (CPU.d[2] >> 16);
        flags_logic32(CPU.d[1]);
        return call(68, 0x38e, 0xa622);
    case 0xa628:
        CPU.d[2] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(52);
    case 0xa62e:
        m68k_write8(STEP, sub8(m68k_read8(STEP), 1));
        return resume(30, cond_ge() ? 0xa660 : 0xa636);
    case 0xa636:
        CPU.d[0] = m68k_read32(PANEL);
        word(0, sub16(CPU.d[0], 1));
        cmp16(CPU.d[0], 176);
        return resume(50, cond_lt() ? 0xa660 : 0xa644);
    case 0xa644:
        m68k_write32(PANEL, CPU.d[0]);
        m68k_write8(STEP, 2);
        flags_logic8(2);
        CPU.a[0] = sx16(m68k_read16(0xfffff3ac));
        return call(76, 0x1088, 0xa65a);
    case 0xa65a: return resume(20, 0x4500);
    case 0xa660: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t update(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6], balance = CPU.a[2] + HOUSE_CREDITS;
    switch (pc) {
    case 0x11f34:
        fp = link_frame(52);
        for (int i = 3; i <= 6; ++i) m68k_write32(fp - 20 + 4*(i-3), CPU.d[i]);
        m68k_write32(fp - 4, CPU.a[2]);
        word(3, m68k_read16(fp + 10));
        CPU.d[0] = m68k_read32(TICKS);
        cmp32(CPU.d[0], m68k_read32(NEXT_TICK));
        return resume(136, CPU.c ? 0x11f50 : 0x11f58);
    case 0x11f50:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x11f54 : 0x11f58);
    case 0x11f54: case 0x11fa6: case 0x11ff2: return resume(10, 0x12138);
    case 0x11f58:
        CPU.d[0] = add32(m68k_read32(TICKS), 1);
        m68k_write32(NEXT_TICK, CPU.d[0]);
        slot_word(m68k_read16(fp + 8));
        return call(100, 0x2291e, 0x11f70);
    case 0x11f70:
        CPU.a[2] = CPU.a[0];
        cmp32(m68k_read32(SHOWN), 50);
        return resume(52, CPU.c ? 0x11f7e : 0x11f90);
    case 0x11f7e: case 0x11f9a:
        CPU.d[0] = m68k_read32(SHOWN);
        cmp32(CPU.d[0], m68k_read32(balance));
        if (pc == 0x11f7e) return resume(48, CPU.z ? 0x11f8a : 0x11f9a);
        return resume(48, CPU.z ? 0x11fa6 : 0x11faa);
    case 0x11f8a: case 0x11f90:
        slot_word(pc == 0x11f8a);
        return resume(pc == 0x11f8a ? 22 : 12, 0x11f94);
    case 0x11f94: return call(28, 0x99a8, 0x11f9a);
    case 0x11faa:
        cmp16(CPU.d[3], 2);
        return resume(22, CPU.z ? 0x11fb0 : 0x11fc0);
    case 0x11fb0:
        m68k_write32(SHOWN, m68k_read32(balance));
        result(0);
        m68k_write32(ROLLING, 0);
        return resume(60, 0x11fc0);
    case 0x11fc0:
        cmp16(CPU.d[3], 3);
        return resume(22, CPU.z ? 0x11fc6 : 0x11ff6);
    case 0x11fc6:
        m68k_write32(ROLLING, m68k_read32(SHOWN));
        slot_long(m68k_read32(ROLLING));
        save(0x11f2c);
        save(fp - 40);
        return call(140, 0x491c2, 0x11fe4);
    case 0x11fe4: case 0x12106:
        CPU.a[7] += 8;
        CPU.a[1] = fp - 40;
        slot_long(CPU.a[1]);
        return call(72, 0xa5d6, pc + 14);
    case 0x11ff6:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x11ffa : 0x12008);
    case 0x11ffa:
        CPU.d[0] = m68k_read32(ROLLING);
        cmp32(CPU.d[0], m68k_read32(balance));
        return resume(48, CPU.z ? 0x12138 : 0x12008);
    case 0x12138:
        for (int i = 3; i <= 6; ++i) CPU.d[i] = m68k_read32(fp - 20 + 4*(i-3));
        CPU.a[2] = m68k_read32(fp - 4);
        return leave_frame(80);
    default: abort();
    }
}

/* The rate uses the low word of the difference. The fractional
 * accumulator is in eighths and caps each increment at ±128. */
static uint32_t count_balance(void) {
    uint32_t pc = m68k_cur_block, balance = CPU.a[2] + HOUSE_CREDITS;
    switch (pc) {
    case 0x12008:
        CPU.d[3] = sub32(m68k_read32(balance), m68k_read32(ROLLING));
        flags_logic16(CPU.d[3]);
        return resume(54, CPU.z ? 0x1204a : 0x12016);
    case 0x12016:
        word(3, asr16(CPU.d[3], 2));
        flags_logic16(CPU.d[3]);
        return resume(28, CPU.z ? 0x1201c : 0x1201e);
    case 0x1201c:
        CPU.d[3] = 1;
        flags_logic32(1);
        return resume(8, 0x1201e);
    case 0x1201e:
        cmp16(CPU.d[3], 128);
        return resume(22, cond_le() ? 0x1202a : 0x12024);
    case 0x12024:
        move_word(0, 128);
        return resume(18, 0x1202e);
    case 0x1202a: case 0x1203a:
        result(sx16(CPU.d[3]));
        return resume(8, pc + 4);
    case 0x1202e:
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], -128);
        return resume(26, cond_ge() ? 0x1203a : 0x12036);
    case 0x12036:
        result(-128);
        return resume(18, 0x1203e);
    case 0x1203e:
        CPU.d[3] = sx16(CPU.d[0]);
        m68k_write32(FRACTION, add32(m68k_read32(FRACTION), CPU.d[3]));
        return resume(42, 0x12052);
    case 0x1204a: case 0x12062:
        result(0);
        m68k_write32(FRACTION, 0);
        return resume(28, pc + 8);
    case 0x12052:
        flags_logic32(m68k_read32(FRACTION));
        return resume(30, CPU.n ? 0x1205a : 0x1206a);
    case 0x1205a:
        flags_logic32(m68k_read32(ROLLING));
        return resume(30, CPU.z ? 0x12062 : 0x1206a);
    case 0x1206a:
        CPU.d[0] = asr32(m68k_read32(FRACTION), 3);
        m68k_write32(ROLLING, add32(m68k_read32(ROLLING), CPU.d[0]));
        flags_logic32(m68k_read32(FRACTION));
        return resume(90, CPU.n ? 0x12080 : 0x12086);
    case 0x12080:
        m68k_write32(ROLLING, add32(m68k_read32(ROLLING), 1));
        return resume(32, 0x12086);
    case 0x12086:
        flags_logic32(m68k_read32(FRACTION));
        return resume(30, cond_le() ? 0x12096 : 0x1208e);
    case 0x1208e: case 0x1209e: {
        uint32_t value = m68k_read32(FRACTION);
        if (pc == 0x1208e) {
            CPU.d[0] = 7;
            value &= 7;
        } else value |= 0xfff8;
        m68k_write32(FRACTION, value);
        flags_logic32(value);
        return resume(pc == 0x1208e ? 32 : 40, pc == 0x1208e ? 0x12096 : 0x120a8);
    }
    case 0x12096:
        flags_logic32(m68k_read32(FRACTION));
        return resume(30, CPU.n ? 0x1209e : 0x120a8);
    case 0x120a8:
        flags_logic32(m68k_read32(ROLLING));
        return resume(30, CPU.n ? 0x120b0 : 0x120c6);
    case 0x120b0:
        CPU.d[0] = 0;
        m68k_write32(ROLLING, 0);
        cmp32(m68k_read32(balance), 100000000);
        return resume(72, cond_hi() ? 0x120c2 : 0x120c6);
    case 0x120c2:
        m68k_write32(balance, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(16, 0x120c6);
    case 0x120c6:
        CPU.d[5] = CPU.d[4] = m68k_read32(ROLLING);
        CPU.d[6] = 1;
        flags_logic32(m68k_read32(FRACTION));
        return resume(62, CPU.n ? 0x120d8 : 0x120e6);
    case 0x120d8:
        CPU.d[4] = sub32(CPU.d[4], 1);
        return resume(26, CPU.n ? 0x120dc : 0x120e0);
    case 0x120dc: case 0x120e0:
        result(pc == 0x120dc ? 0 : CPU.d[4]);
        return resume(pc == 0x120dc ? 18 : 4, 0x120e2);
    case 0x120e2:
        CPU.d[4] = CPU.d[0];
        word(6, sub16(CPU.d[6], 8));
        return resume(12, 0x120e6);
    case 0x120e6:
        flags_logic32(m68k_read32(FRACTION));
        return resume(30, cond_le() ? 0x120f0 : 0x120ee);
    case 0x120ee:
        CPU.d[5] = add32(CPU.d[5], 1);
        return resume(16, 0x120f0);
    case 0x120f0:
        m68k_write32(SHOWN, CPU.d[4]);
        slot_long(CPU.d[5]);
        save(0x11f30);
        save(CPU.a[6] - 40);
        return call(108, 0x491c2, 0x12106);
    case 0x12114:
        word(0, m68k_read16(CADENCE));
        byte(0, CPU.d[0] & 3);
        flags_logic8(CPU.d[0]);
        return resume(38, CPU.z ? 0x12120 : 0x12132);
    case 0x12120:
        flags_logic16(CPU.d[3]);
        return resume(14, cond_le() ? 0x12128 : 0x12124);
    case 0x12124: case 0x12128:
        result(pc == 0x12124 ? 52 : 53);
        return resume(pc == 0x12124 ? 18 : 8, 0x1212a);
    case 0x1212a:
        slot_word(CPU.d[0]);
        return call(36, 0xa7d8, 0x12132);
    case 0x12132:
        m68k_write16(CADENCE, add16(m68k_read16(CADENCE), 1));
        return resume(20, 0x12138);
    default: abort();
    }
}

native_fn credits_lookup(uint32_t pc) {
    if (pc >= 0x99a8 && pc <= 0x9a06) return warning;
    if (pc >= 0xa5d6 && pc <= 0xa660) return glyphs;
    if (pc < 0x11f34 || pc > 0x12138) return NULL;
    if (pc < 0x12008 || pc == 0x12106 || pc == 0x12138) return update;
    return count_balance;
}
