/* $02375C. House clocks, reinforcements, storage and maintenance.
 * Stack locals are shared with the ROM's building and house iterators. */
#include "unit_internal.h"

enum {
    NOW = 0xffc598, CURRENT = 0xffc204, HUMAN = 0xffc278, STORAGE = 0xffc054,
    STOCK = 0xffc2a0, SCHEDULE = 0xffc0a2, MISSILE = 0xffc1a4,
    PRODUCED = 26, USED = 28, SHIPMENT = 48, WAIT = 46, RETRY = 2
};

/* $10594. Compare each owned building with a power-dependent health
 * ceiling. The ceiling cannot fall below half the type's base HP. */
static uint32_t shortage(void) {
    uint32_t b = CPU.a[2], info = CPU.a[3];
    switch (m68k_cur_block) {
    case 0x10594:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        word(4, m68k_read16(CPU.a[7] + 32));
        slot_word(CPU.d[4]);
        return call(124, 0x2291e, 0x105a6);
    case 0x105a6:
        word(3, m68k_read16(CPU.a[0] + PRODUCED));
        word(5, m68k_read16(CPU.a[0] + USED));
        cmp16(CPU.d[4], m68k_read16(PLAYER_HOUSE));
        return resume(50, CPU.z ? 0x105b6 : 0x105be);
    case 0x105b6:
        slot_word(CPU.d[4]);
        return call(36, 0x1a7fa, 0x105be);
    case 0x105be:
        slot_word(CPU.d[3]);
        push_word(CPU.d[5]);
        return call(46, 0x199f6, 0x105c8);
    case 0x105c8:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], 256);
        return resume(42, CPU.c ? 0x105d2 : 0x105d8);
    case 0x105d2: result((uint16_t)CPU.d[3]); return resume(22, 0x105dc);
    case 0x105d8: move_word(0, 256); return resume(8, 0x105dc);
    case 0x105dc:
        word(5, CPU.d[0]);
        slot_word(-1);
        push_word(CPU.d[4]);
        result(0);
        push_long(0);
        return call(76, 0xb850, 0x105ee);
    case 0x105ee:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        CPU.a[4] = BUILDING_TYPES;
        return resume(50, 0x1067a);
    case 0x105fc:
        word(0, lsl16(sx8(m68k_read8(b + OBJECT_TYPE)), 2));
        CPU.a[3] = m68k_read32(CPU.a[4] + sx16(CPU.d[0]));
        word(0, sx8(m68k_read8(b + HOUSE)));
        cmp16(CPU.d[0], CPU.d[4]);
        return resume(78, CPU.z ? 0x10612 : 0x1066e);
    case 0x10612:
        slot_word(CPU.d[5]);
        push_word(m68k_read16(info + MAX_HIT_POINTS));
        return call(54, 0x199d8, 0x1061e);
    case 0x1061e:
        CPU.a[7] += 2;
        m68k_write16(b + 94, CPU.d[0]);
        word(0, asr16(m68k_read16(info + MAX_HIT_POINTS), 1));
        cmp16(CPU.d[0], m68k_read16(b + 94));
        return resume(76, cond_ge() ? 0x10636 : 0x10630);
    case 0x10630:
        move_word(0, m68k_read16(b + 94));
        return resume(22, 0x1063c);
    case 0x10636:
        word(0, asr16(m68k_read16(info + MAX_HIT_POINTS), 1));
        return resume(26, 0x1063c);
    case 0x1063c:
        m68k_write16(b + 94, CPU.d[0]);
        cmp16(CPU.d[0], m68k_read16(b + HIT_POINTS));
        return resume(46, cond_ge() ? 0x1066e : 0x1064a);
    case 0x1064a:
        CPU.d[2] = sx16(m68k_read16(b + 94));
        CPU.d[0] = asr32(sx16(m68k_read16(b + HIT_POINTS)) - CPU.d[2], 3);
        word(0, add16(CPU.d[0], 1));
        move_word(3, CPU.d[0]);
        return resume(78, cond_le() ? 0x1066e : 0x10660);
    case 0x10660:
        slot_word(0);
        push_word(CPU.d[3]);
        push_long(b);
        return call(60, 0xf8d6, 0x1066c);
    case 0x1066c: CPU.a[7] += 6; return resume(16, 0x1066e);
    case 0x1066e:
        result(0);
        slot_long(0);
        return call(48, 0xb87a, 0x10678);
    case 0x10678: CPU.a[2] = CPU.a[0]; return resume(4, 0x1067a);
    case 0x1067a:
        result(b);
        return resume(14, CPU.z ? 0x10680 : 0x105fc);
    case 0x10680:
        CPU.a[7] += 4;
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(92);
    default: abort();
    }
}

static void compare_clock(uint32_t address) {
    CPU.d[0] = m68k_read32(NOW);
    cmp32(CPU.d[0], m68k_read32(address));
}

static void arm(uint32_t address, uint32_t delay) {
    CPU.d[0] = add32(CPU.d[0], delay);
    m68k_write32(address, CPU.d[0]);
    flags_logic32(CPU.d[0]);
}

static uint32_t clocks(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x2375c:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 36;
        CPU.d[4] = CPU.d[5] = CPU.d[6] = CPU.d[7] = 0;
        m68k_write16(CPU.a[7] + 12, 0);
        compare_clock(0xffdc44);
        return resume(184, CPU.c ? 0x2378c : 0x2377e);
    case 0x2377e:
        CPU.d[6] = 1;
        arm(0xffdc44, 900);
        return resume(52, 0x2378c);
    case 0x2378c:
        compare_clock(0xffc150);
        return resume(52, cond_lt() ? 0x237b4 : 0x2379a);
    case 0x2379a:
        cmp32(CPU.d[0], m68k_read32(0xffdc40));
        return resume(32, cond_ls() ? 0x237b4 : 0x237a2);
    case 0x237a2:
        m68k_write16(sp + 12, 1);
        arm(0xffdc40, 10800);
        return resume(60, 0x237b4);
    case 0x237b4:
        compare_clock(0xffdc3c);
        return resume(52, CPU.c ? 0x237d0 : 0x237c2);
    case 0x237c2:
        CPU.d[7] = 1;
        arm(0xffdc3c, 60);
        return resume(52, 0x237d0);
    case 0x237d0:
        compare_clock(0xffdc38);
        return resume(52, cond_lt() ? 0x237ec : 0x237de);
    case 0x237de:
        CPU.d[5] = 1;
        arm(0xffdc38, 600);
        return resume(52, 0x237ec);
    case 0x237ec:
        compare_clock(0xffdc34);
        return resume(52, cond_lt() ? 0x23802 : 0x237fa);
    case 0x237fa:
        arm(0xffdc34, 5);
        return resume(36, 0x23802);
    case 0x23802:
        compare_clock(0xffdc30);
        return resume(52, cond_lt() ? 0x2381e : 0x23810);
    case 0x23810:
        CPU.d[4] = 1;
        arm(0xffdc30, 60);
        return resume(52, 0x2381e);
    case 0x2381e:
        compare_clock(0xffdc2c);
        return resume(52, cond_lt() ? 0x23878 : 0x2382c);
    case 0x2382c:
        slot_word(26);
        push_word(0);
        return call(54, 0x437e, 0x2383a);
    case 0x2383a:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        CPU.a[0] = STOCK;
        word(0, add16(CPU.d[3], CPU.d[3]));
        flags_logic16(m68k_read16(STOCK + sx16(CPU.d[0])));
        return resume(72, CPU.n ? 0x23866 : 0x2384e);
    case 0x2384e:
        word(0, add16(CPU.d[3], CPU.d[3]));
        cmp16(m68k_read16(CPU.a[0] + sx16(CPU.d[0])), 10);
        return resume(40, cond_ge() ? 0x23866 : 0x2385a);
    case 0x2385a: {
        CPU.a[0] = STOCK;
        word(3, add16(CPU.d[3], CPU.d[3]));
        uint32_t slot = STOCK + sx16(CPU.d[3]);
        m68k_write16(slot, add16(m68k_read16(slot), 1));
        return resume(42, 0x23866);
    }
    case 0x23866:
        CPU.d[0] = m68k_read32(NOW);
        arm(0xffdc2c, 1800);
        return resume(64, 0x23878);
    case 0x23878:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x238a6 : 0x2387c);
    case 0x2387c:
        flags_logic16(m68k_read16(MISSILE));
        return resume(26, CPU.z ? 0x238a6 : 0x23884);
    case 0x23884:
        m68k_write16(MISSILE, sub16(m68k_read16(MISSILE), 1));
        return resume(30, CPU.z ? 0x2388c : 0x238a6);
    case 0x2388c:
        slot_word(m68k_read16(PLAYER_HOUSE));
        push_word(4);
        return call(62, 0x1ad6c, 0x2389c);
    case 0x2389c:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        return call(52, 0x2313a, 0x238a6);
    case 0x238a6:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x23a74 : 0x238ac);
    default: abort();
    }
}
/* Sixteen scheduled entries, ten bytes apiece. A3 caches a carrier
 * for the whole batch. The ROM loads strategy 7 unconditionally,
 * leaving the direct ground placement branch dormant. */
static uint32_t scheduled(void) {
    uint32_t sp = CPU.a[7], unit = CPU.a[4], timer = CPU.a[5];
    switch (m68k_cur_block) {
    case 0x238ac:
        CPU.a[3] = 0;
        m68k_write16(sp + 14, 0);
        m68k_write32(sp + 32, SCHEDULE);
        CPU.a[5] = SCHEDULE + 4;
        m68k_write32(sp + 28, SCHEDULE);
        m68k_write32(sp + 24, 0x4aa16);
        m68k_write32(sp + 20, SCHEDULE + 8);
        m68k_write32(sp + 16, SCHEDULE + 6);
        flags_logic32(SCHEDULE + 6);
        return resume(164, 0x238e2);
    case 0x238e2:
        CPU.a[0] = m68k_read32(sp + 32);
        cmp16(m68k_read16(CPU.a[0]), -1);
        return resume(42, CPU.z ? 0x23a50 : 0x238ee);
    case 0x238ee:
        flags_logic16(m68k_read16(timer));
        return resume(18, CPU.z ? 0x23a50 : 0x238f4);
    case 0x238f4:
        CPU.a[1] = m68k_read32(sp + 28);
        m68k_write16(CPU.a[1] + 4, sub16(m68k_read16(CPU.a[1] + 4), 1));
        flags_logic16(m68k_read16(timer));
        return resume(50, CPU.z ? 0x23902 : 0x23a50);
    case 0x23902:
        CPU.a[0] = m68k_read32(sp + 32);
        slot_word(m68k_read16(CPU.a[0]));
        return call(56, 0x43656, 0x2390e);
    case 0x2390e:
        CPU.a[4] = CPU.a[0];
        CPU.d[3] = 0;
        cmp16(m68k_read16(0xffc050), 8);
        return resume(46, cond_ge() ? 0x2393a : 0x2391c);
    case 0x2391c:
        cmp8(m68k_read8(unit + HOUSE), 4);
        return resume(30, CPU.z ? 0x23924 : 0x2393a);
    case 0x23924:
        CPU.a[2] = m68k_read32(m68k_read32(sp + 24));
        for (int i = 3; i <= 5; i += 2) {
            word(0, sx8(m68k_read8(CPU.a[2] + i)));
            word(3, add16(CPU.d[3], CPU.d[0]));
        }
        return resume(68, 0x2393a);
    case 0x2393a:
        cmp16(CPU.d[3], 10);
        return resume(22, cond_ge() ? 0x23a4c : 0x23942);
    case 0x23942:
        CPU.d[4] = 7;
        CPU.d[5] = 0;
        word(0, sx8(m68k_read8(unit + HOUSE)));
        slot_word(CPU.d[0]);
        push_word(CPU.d[4]);
        return call(78, 0x1ad6c, 0x23956);
    case 0x23956:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_word(CPU.d[3]);
        return call(56, 0x5798, 0x23962);
    case 0x23962:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x23a4c : 0x23968);
    case 0x23968:
        cmp16(CPU.d[4], 4);
        return resume(22, cond_lt() ? 0x239ca : 0x2396e);
    case 0x2396e:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x23972 : 0x23998);
    case 0x23972:
        slot_word(3);
        push_word(CPU.d[3]);
        return call(50, 0x2e17c, 0x2397e);
    case 0x2397e:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_word(0);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        return call(92, 0x48102, 0x23994);
    case 0x23994:
        CPU.a[7] += 4;
        CPU.a[3] = CPU.a[0];
        return resume(20, 0x23998);
    case 0x23998:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x239c4 : 0x2399c);
    case 0x2399c:
        byte(0, m68k_read8(CPU.a[3] + HOUSE));
        cmp8(CPU.d[0], m68k_read8(unit + HOUSE));
        return resume(34, CPU.z ? 0x239a6 : 0x239c4);
    case 0x239a6: {
        uint32_t aircraft = CPU.a[3];
        m68k_write8(unit + LINKED_UNIT, m68k_read8(aircraft + LINKED_UNIT));
        word(0, m68k_read16(unit));
        m68k_write8(aircraft + LINKED_UNIT, CPU.d[0]);
        m68k_write8(aircraft + OBJECT_FLAGS, m68k_read8(aircraft + OBJECT_FLAGS) | 1);
        CPU.a[0] = m68k_read32(sp + 32);
        m68k_write16(CPU.a[0], -1);
        CPU.d[5] = 1;
        flags_logic32(1);
        return resume(106, 0x239fa);
    }
    case 0x239c4:
        m68k_write16(timer, 1);
        flags_logic16(1);
        return resume(22, 0x239fa);
    case 0x239ca: {
        uint32_t y = (CPU.d[3] & 0xfc0) << 18;
        CPU.d[2] = 10;
        CPU.d[3] &= 63;
        CPU.d[0] = add32(y | (CPU.d[3] << 8), 0x800080);
        slot_long(CPU.d[0]);
        push_long(unit);
        return call(182, 0x48534, 0x239f6);
    }
    case 0x239f6:
        CPU.a[7] += 4;
        move_word(5, CPU.d[0]);
        return resume(20, 0x239fa);
    case 0x239fa:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x23a50 : 0x239fe);
    case 0x239fe:
        CPU.a[0] = m68k_read32(sp + 20);
        flags_logic16(m68k_read16(CPU.a[0]));
        return resume(34, CPU.z ? 0x23a50 : 0x23a06);
    case 0x23a06:
        m68k_write16(0xffc148, add16(m68k_read16(0xffc148), 1));
        slot_word(0);
        save(UINT32_MAX);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        word(0, sx8(m68k_read8(unit + OBJECT_TYPE)));
        push_word(CPU.d[0]);
        push_word(-1);
        return call(150, 0x468b2, 0x23a2e);
    case 0x23a2e:
        CPU.a[7] += 10;
        CPU.a[2] = CPU.a[0];
        m68k_write16(0xffc148, sub16(m68k_read16(0xffc148), 1));
        result(CPU.a[2]);
        return resume(54, CPU.z ? 0x23a50 : 0x23a3e);
    case 0x23a3e:
        CPU.a[0] = m68k_read32(sp + 32);
        m68k_write16(CPU.a[0], m68k_read16(CPU.a[2]));
        CPU.a[0] = m68k_read32(sp + 16);
        m68k_write16(timer, m68k_read16(CPU.a[0]));
        flags_logic16(m68k_read16(timer));
        return resume(66, 0x23a50);
    case 0x23a4c:
        m68k_write16(timer, 10);
        flags_logic16(10);
        return resume(12, 0x23a50);
    case 0x23a50:
        CPU.d[0] = 10;
        CPU.a[5] += 10;
        for (int i = 32; i >= 16; i -= 4)
            if (i != 24) m68k_write32(sp + i, m68k_read32(sp + i) + 10);
        m68k_write16(sp + 14, add16(m68k_read16(sp + 14), 1));
        cmp16(m68k_read16(sp + 14), 16);
        return resume(150, cond_lt() ? 0x238e2 : 0x23a74);
    default: abort();
    }
}
/* Cap the previously current house before opening a new iterator.
 * The player's initial storage allowance can exceed built capacity. */
static uint32_t capacity(void) {
    uint32_t h = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x23a74:
        CPU.a[2] = m68k_read32(CURRENT);
        word(0, m68k_read16(CPU.a[2]));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(54, CPU.z ? 0x23a96 : 0x23a84);
    case 0x23a84:
        CPU.d[0] = m68k_read32(h + HOUSE_STORAGE);
        cmp32(CPU.d[0], m68k_read32(h + HOUSE_CREDITS));
        return resume(44, CPU.c ? 0x23a8e : 0x23aba);
    case 0x23a8e:
        m68k_write32(h + HOUSE_CREDITS, m68k_read32(h + HOUSE_STORAGE));
        flags_logic32(m68k_read32(h + HOUSE_CREDITS));
        return resume(38, 0x23aba);
    case 0x23a96:
        CPU.d[0] = m68k_read32(h + HOUSE_STORAGE);
        cmp32(CPU.d[0], m68k_read32(STORAGE));
        return resume(48, cond_ls() ? 0x23aa8 : 0x23aa2);
    case 0x23aa2:
        result(m68k_read32(h + HOUSE_STORAGE));
        return resume(26, 0x23aae);
    case 0x23aa8:
        result(m68k_read32(STORAGE));
        return resume(20, 0x23aae);
    case 0x23aae:
        CPU.d[3] = CPU.d[0];
        cmp32(CPU.d[3], m68k_read32(h + HOUSE_CREDITS));
        return resume(32, CPU.c ? 0x23ab6 : 0x23aba);
    case 0x23ab6:
        m68k_write32(h + HOUSE_CREDITS, CPU.d[3]);
        flags_logic32(CPU.d[3]);
        return resume(16, 0x23aba);
    case 0x23aba: case 0x23c88:
        CPU.a[1] = CPU.a[7] + 6;
        slot_long(CPU.a[1]);
        return m68k_cur_block == 0x23aba ? call(56, 0x2295a, 0x23ac6) :
                                           call(56, 0x2297a, 0x23c94);
    case 0x23ac6:
        CPU.a[2] = CPU.a[0];
        return resume(14, 0x23ca0);
    case 0x23acc:
        m68k_write32(CURRENT, h);
        flags_logic16(CPU.d[6]);
        return resume(34, CPU.z ? 0x23afc : 0x23ad6);
    case 0x23ad6:
        word(0, m68k_read16(h));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(34, CPU.z ? 0x23ae0 : 0x23af4);
    case 0x23ae0:
        CPU.d[0] = m68k_read32(STORAGE);
        cmp32(CPU.d[0], m68k_read32(h + HOUSE_STORAGE));
        return resume(48, CPU.c ? 0x23aec : 0x23af4);
    case 0x23aec:
        result(0);
        m68k_write32(STORAGE, 0);
        return resume(28, 0x23af4);
    case 0x23af4:
        slot_word(m68k_read16(h));
        return call(40, 0x48060, 0x23afc);
    default: abort();
    }
}

/* Send the waiting cargo chain to a starport using aircraft 26.
 * Try the selected port first, then the house's free ports. */
static uint32_t shipment(void) {
    uint32_t pc = m68k_cur_block, h = CPU.a[2], port = CPU.a[3];
    switch (pc) {
    case 0x23afc:
        cmp16(m68k_read16(h + SHIPMENT), -1);
        return resume(30, CPU.z ? 0x23c12 : 0x23b06);
    case 0x23b06:
        flags_logic16(CPU.d[7]);
        return resume(14, CPU.z ? 0x23c12 : 0x23b0c);
    case 0x23b0c:
        m68k_write16(h + WAIT, sub16(m68k_read16(h + WAIT), 1));
        flags_logic16(m68k_read16(h + WAIT));
        return resume(38, cond_le() ? 0x23b1c : 0x23b16);
    case 0x23b16:
        move_word(0, m68k_read16(h + WAIT));
        return resume(22, 0x23b1e);
    case 0x23b1c: result(0); return resume(8, 0x23b1e);
    case 0x23b1e:
        m68k_write16(h + WAIT, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(34, CPU.z ? 0x23b2a : 0x23c12);
    case 0x23b2a:
        CPU.a[4] = 0;
        slot_word(m68k_read16(0xffc17c));
        return call(56, 0xbafe, 0x23b38);
    case 0x23b38:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x23b8a : 0x23b3e);
    case 0x23b3e:
        cmp8(m68k_read8(port + OBJECT_TYPE), 11);
        return resume(30, CPU.z ? 0x23b46 : 0x23b8a);
    case 0x23b46:
        word(0, sx8(m68k_read8(port + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(h));
        return resume(34, CPU.z ? 0x23b50 : 0x23b8a);
    case 0x23b50: case 0x23ba6:
        slot_word(2);
        push_word(m68k_read16(port));
        return call(54, 0x2e17c, pc + 12);
    case 0x23b5c: case 0x23bb2:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_word(26);
        push_word(m68k_read16(h));
        return call(80, 0x48102, pc + 16);
    case 0x23b6c: case 0x23bc2:
        CPU.a[7] += 4;
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(34, CPU.z ? 0x23bf0 : pc + 8);
    case 0x23b74: case 0x23bca: {
        uint32_t plane = CPU.a[4];
        move_word(0, m68k_read16(h + SHIPMENT));
        m68k_write8(plane + LINKED_UNIT, CPU.d[0]);
        m68k_write16(h + SHIPMENT, -1);
        flags_logic16(-1);
        uint8_t flags = m68k_read8(plane + OBJECT_FLAGS);
        CPU.z = !(flags & 1);
        m68k_write8(plane + OBJECT_FLAGS, flags | 1);
        return resume(70, 0x23bf0);
    }
    case 0x23b8a:
        slot_word(11);
        push_word(m68k_read16(h));
        result(0);
        push_long(0);
        return call(76, 0xb850, 0x23b9a);
    case 0x23b9a: CPU.a[7] += 6; return resume(26, 0x23bea);
    case 0x23b9e:
        cmp8(m68k_read8(port + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x23ba6 : 0x23be0);
    case 0x23be0:
        result(0);
        slot_long(0);
        return call(48, 0xb87a, 0x23bea);
    case 0x23bea:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x23bf0 : 0x23b9e);
    case 0x23bf0:
        result(CPU.a[4]);
        return resume(14, CPU.z ? 0x23c0c : 0x23bf4);
    case 0x23bf4:
        CPU.a[1] = 0x6c760;
        word(2, m68k_read16(h) * 2);
        word(0, sub16(CPU.d[2] << 4, CPU.d[2]));
        m68k_write16(h + WAIT, m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        flags_logic16(m68k_read16(h + WAIT));
        return resume(86, 0x23c12);
    case 0x23c0c:
        m68k_write16(h + WAIT, 1);
        flags_logic16(1);
        return resume(16, 0x23c12);
    default: abort();
    }
}

static uint32_t maintain(void) {
    uint32_t pc = m68k_cur_block, h = CPU.a[2];
    switch (pc) {
    case 0x23c12:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x23c64 : 0x23c16);
    case 0x23c16: case 0x23c1e:
        slot_word(m68k_read16(h));
        return call(40, pc == 0x23c16 ? 0x1048c : 0x10594, pc + 8);
    case 0x23c26: case 0x23c30: case 0x23c3a:
        flags_logic16(m68k_read16(h + 40 + (pc - 0x23c26) / 5));
        return resume(22, CPU.z ? pc + 10 : pc + 6);
    case 0x23c2c: case 0x23c36: case 0x23c40: {
        uint32_t counter = h + 40 + (pc - 0x23c2c) / 5;
        m68k_write16(counter, sub16(m68k_read16(counter), 1));
        return resume(16, pc + 4);
    }
    case 0x23c44:
        flags_logic16(m68k_read16(h + RETRY));
        return resume(22, cond_ls() ? 0x23c64 : 0x23c4a);
    case 0x23c4a:
        slot_word(0);
        push_word(HARVESTER);
        push_word(m68k_read16(h));
        return call(68, 0x48102, 0x23c5a);
    case 0x23c5a:
        CPU.a[7] += 4;
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x23c64 : 0x23c60);
    case 0x23c60:
        m68k_write16(h + RETRY, sub16(m68k_read16(h + RETRY), 1));
        return resume(16, 0x23c64);
    case 0x23c64:
        flags_logic16(m68k_read16(CPU.a[7] + 12));
        return resume(22, CPU.z ? 0x23c88 : 0x23c6a);
    case 0x23c6a:
        CPU.d[0] = add32(sx16(asr16(m68k_read16(h + USED), 5)), 1);
        CPU.d[3] = CPU.d[0];
        cmp32(CPU.d[3], m68k_read32(h + HOUSE_CREDITS));
        return resume(78, CPU.c ? 0x23c7c : 0x23c80);
    case 0x23c7c: result(CPU.d[3]); return resume(14, 0x23c84);
    case 0x23c80: result(m68k_read32(h + HOUSE_CREDITS)); return resume(16, 0x23c84);
    case 0x23c84:
        m68k_write32(h + HOUSE_CREDITS, sub32(m68k_read32(h + HOUSE_CREDITS), CPU.d[0]));
        return resume(20, 0x23c88);
    case 0x23c94:
        CPU.a[2] = CPU.a[0];
        flags_logic16(m68k_read16(0xffc02c));
        return resume(30, CPU.z ? 0x23ca0 : 0x23c9e);
    case 0x23c9e: CPU.a[2] = 0; return resume(8, 0x23ca0);
    case 0x23ca0:
        result(h);
        return resume(14, CPU.z ? 0x23ca6 : 0x23acc);
    case 0x23ca6:
        CPU.a[1] = m68k_read32(HUMAN);
        cmp32(m68k_read32(CPU.a[1] + HOUSE_CREDITS), 1000);
        return resume(64, CPU.c ? 0x23cb6 : 0x23cc0);
    case 0x23cb6:
        m68k_write32(STORAGE, 1000);
        flags_logic32(1000);
        return resume(28, 0x23cc0);
    case 0x23cc0:
        CPU.a[7] += 36;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}

native_fn house_tick_lookup(uint32_t pc) {
    if (pc >= 0x10594 && pc <= 0x10680) return shortage;
    if (pc < 0x2375c || pc > 0x23cc0) return NULL;
    if (pc <= 0x238a6) return clocks;
    if (pc <= 0x23a50) return scheduled;
    if (pc < 0x23afc || pc == 0x23c88) return capacity;
    if (pc < 0x23c12) return shipment;
    return maintain;
}
