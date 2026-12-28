/* Palace actions. Houses select one of three handlers through the
 * 30-byte records at $6C75E. Preserve the stack arguments surrounding
 * nested calls, including the missile's target after removing its unit. */
#include "unit_internal.h"

enum {
    MISSILE = 0xffc1a0, COUNTDOWN = 0xffc1a4, TARGET = 0xffc1a8,
    OVERRIDE = 0xffc148, DELAY = 0x56, DURATION = 0x4e,
    SUCCESS = 0x23124, FINISH = 0x23132
};

static uint32_t center(uint16_t tile) {
    CPU.d[2] = tile & 63;
    return add32(((uint32_t)(tile & 0xfc0) << 18) | (CPU.d[2] << 8), 0x800080);
}

static uint32_t fire_missile(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2313a:
        save(CPU.d[4]);
        save(CPU.d[3]);
        flags_logic32(m68k_read32(MISSILE));
        return resume(58, CPU.z ? 0x2325a : 0x23148);
    case 0x23148:
        CPU.d[0] = center(m68k_read16(CPU.a[7] + 12));
        push_word(0);
        push_word(160);
        push_long(CPU.d[0]);
        return call(218, 0x11688, 0x23180);
    case 0x23180: {
        CPU.a[7] += 8;
        uint32_t position = CPU.d[0];
        CPU.d[3] = add16((position >> 24) * 64, (position >> 8) & 255);
        CPU.a[0] = m68k_read32(MISSILE);
        CPU.d[0] = (uint16_t)sx8(m68k_read8(CPU.a[0] + HOUSE));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(182, CPU.z ? 0x231b6 : 0x231b2);
    }
    case 0x231b2: case 0x231b6:
        result(pc == 0x231b6);
        return resume(pc == 0x231b6 ? 8 : 18, 0x231b8);
    case 0x231b8:
        word(4, CPU.d[0]);
        push_long(m68k_read32(MISSILE));
        return call(62, 0x434fc, 0x231c6);
    case 0x231c6:
        CPU.a[7] += 4;
        push_word(0xfffe);
        return call(58, 0xa8de, 0x231d2);
    case 0x231d2:
        CPU.a[7] += 2;
        push_word(3);
        push_word(CPU.d[3]);
        return call(68, 0x2e17c, 0x231e0);
    case 0x231e0:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        push_word(500);
        CPU.a[1] = m68k_read32(MISSILE);
        word(0, sx8(m68k_read8(CPU.a[1] + HOUSE)));
        push_word(CPU.d[0]);
        push_word(sx8(m68k_read8(CPU.a[1] + OBJECT_TYPE)));
        push_word(CPU.d[0]);
        return call(166, 0x2291e, 0x2320c);
    case 0x2320c:
        CPU.a[7] += 2;
        push_long(m68k_read32(CPU.a[0] + 34));
        return call(70, 0x4834a, 0x23218);
    case 0x23218:
        CPU.a[7] += 12;
        CPU.a[1] = m68k_read32(MISSILE);
        word(0, sx8(m68k_read8(CPU.a[1] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(78, CPU.z ? 0x2323c : 0x23230);
    case 0x23230:
        push_word(27);
        return call(42, 0xa7d8, 0x2323a);
    case 0x2323a: case 0x23258:
        CPU.a[7] += 2;
        return resume(16, pc + 2);
    case 0x2323c:
        CPU.d[0] = 0;
        m68k_write16(COUNTDOWN, 0);
        m68k_write32(MISSILE, 0);
        flags_logic16(CPU.d[4]);
        return resume(58, CPU.z ? 0x2325a : 0x2324e);
    case 0x2324e:
        push_word(4);
        return call(42, 0x203dc, 0x23258);
    case 0x2325a:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

static uint16_t house_field(uint32_t base) {
    CPU.a[0] = base;
    word(2, 2 * sx8(m68k_read8(CPU.a[3] + HOUSE)));
    word(0, sub16(CPU.d[2] << 4, CPU.d[2]));
    return m68k_read16(base + sx16(CPU.d[0]));
}

static void reload(unsigned duration) {
    uint16_t delay = house_field(0x6c75e);
    m68k_write16(CPU.a[3] + DELAY, delay);
    m68k_write16(CPU.a[3] + DURATION, duration);
    flags_logic16(duration);
}

static uint32_t spawn(unsigned type, unsigned cycles, uint32_t next) {
    slot_word(CPU.d[0]);
    if (type == 6) CPU.d[0] = UINT32_MAX;
    save(UINT32_MAX);
    word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
    push_word(CPU.d[0]);
    push_word(type);
    push_word(0xffff);
    return call(cycles, 0x468b2, next);
}

static uint32_t palace(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[3];
    switch (pc) {
    case 0x22cc4:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.a[3] = m68k_read32(CPU.a[7] + 36);
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        slot_word(CPU.d[0]);
        return call(152, 0x2291e, 0x22cdc);
    case 0x22cdc:
        CPU.a[2] = CPU.a[0];
        move_word(0, m68k_read16(CPU.a[2] + OBJECT_FLAGS));
        CPU.z = !(CPU.d[0] & 2);
        return resume(34, CPU.z ? 0x22ce8 : 0x22cec);
    case 0x22ce8: case 0x22cec:
        result(pc == 0x22cec);
        return resume(pc == 0x22cec ? 8 : 18, 0x22cee);
    case 0x22cee:
        move_word(3, CPU.d[0]);
        return resume(14, CPU.z ? 0x22cf2 : 0x22d02);
    case 0x22cf2:
        move_word(0, m68k_read16(CPU.a[2] + OBJECT_FLAGS));
        CPU.z = !(CPU.d[0] & 1);
        return resume(30, CPU.z ? 0x22cfc : 0x22d02);
    case 0x22cfc: case 0x22d74: case 0x2311c: case 0x23120:
        result(0);
        return resume(18, FINISH);
    case 0x22d02:
        word(0, house_field(0x6c764));
        cmp16(CPU.d[0], 1);
        return resume(98, CPU.z ? 0x22d34 : 0x22d20);
    case 0x22d20:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x22e38 : 0x22d28);
    case 0x22d28:
        cmp16(CPU.d[0], 3);
        return resume(22, CPU.z ? 0x23022 : 0x22d30);
    case 0x22d30: return resume(10, 0x23120);
    case 0x22d34: case 0x22eb6: case 0x2302a:
        m68k_write16(OVERRIDE, add16(m68k_read16(OVERRIDE), 1));
        return call(48, 0x4396, pc + 12);

    /* Missile. A human player gets seven ticks to choose a target. The
     * computer launches at the first hostile building in iteration order. */
    case 0x22d40: return spawn(18, 114, 0x22d5c);
    case 0x22d5c:
        CPU.a[7] += 10;
        m68k_write32(MISSILE, CPU.a[0]);
        m68k_write16(OVERRIDE, sub16(m68k_read16(OVERRIDE), 1));
        flags_logic32(m68k_read32(MISSILE));
        return resume(86, CPU.z ? 0x22d74 : 0x22d7a);
    case 0x22d7a:
        reload(300);
        flags_logic16(CPU.d[3]);
        return resume(114, CPU.z ? 0x22db4 : 0x22d9e);
    case 0x22d9e:
        m68k_write16(COUNTDOWN, 7);
        slot_word(1);
        return call(60, 0x203dc, 0x22db0);
    case 0x22db0: return resume(10, SUCCESS);
    case 0x22db4:
        slot_word(0xffff);
        push_word(0xffff);
        CPU.d[0] = 0;
        push_long(0);
        return call(76, 0xb850, 0x22dc4);
    case 0x22dc4:
        CPU.a[7] += 6;
        return resume(26, 0x22e1a);
    case 0x22dc8:
        slot_word(sx8(m68k_read8(b + HOUSE)));
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        push_word(CPU.d[0]);
        return call(78, 0x23720, 0x22dde);
    case 0x22dde:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x22de4 : 0x22e10);
    case 0x22de4:
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        slot_word(CPU.d[0]);
        return call(160, 0x2313a, 0x22e0a);
    case 0x22e0a:
        result(1);
        return resume(18, FINISH);
    case 0x22e10:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, 0xb87a, 0x22e1a);
    case 0x22e1a:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0x22e20 : 0x22dc8);
    case 0x22e20:
        slot_long(m68k_read32(MISSILE));
        return call(56, 0x434fc, 0x22e2c);
    case 0x22e2c:
        result(0);
        m68k_write32(MISSILE, 0);
        return resume(38, SUCCESS);
/* Reinforcements. Pick independent coordinates outside the view,
     * scatter around that point, and double each successful spawn's HP. */
    case 0x22e38:
        slot_word(0xffff);
        push_word(4);
        return call(54, 0x1ad6c, 0x22e46);
    case 0x22e46:
        CPU.a[7] += 2;
        CPU.d[0] = sx16(CPU.d[0]);
        save(CPU.d[0]);
        push_word(0xffff);
        push_word(4);
        return call(90, 0x1ad6c, 0x22e5a);
    case 0x22e5a:
        CPU.a[7] += 4;
        CPU.d[0] = center((CPU.d[0] & 0xfc0) | (restore() & 63));
        CPU.d[4] = CPU.d[0];
        slot_long(CPU.d[0]);
        return call(192, 0x5de6, 0x22e86);
    case 0x22e86:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x22e8a : 0x22e38);
    case 0x22e8a:
        CPU.a[2] = m68k_read32(0x4aa12);
        word(0, sx8(m68k_read8(CPU.a[2] + 5)));
        word(3, add16(sx8(m68k_read8(CPU.a[2] + 3)), CPU.d[0]));
        CPU.a[1] = 0x95cd8;
        word(6, sx8(m68k_read8(CPU.a[1] + sx16(CPU.d[3]))));
        CPU.d[5] = 0;
        flags_logic32(0);
        CPU.a[4] = 0x95cd0;
        return resume(132, 0x22ff8);
    case 0x22ec2:
        slot_word(CPU.d[0]);
        push_word(1);
        push_word(30);
        push_long(CPU.d[4]);
        return call(78, 0x11688, 0x22ed4);
    case 0x22ed4:
        CPU.a[7] += 8;
        save(CPU.d[0]);
        CPU.d[0] = 3;
        push_word(3);
        push_word(3);
        push_word(0);
        return call(100, 0x437e, 0x22ee8);
    case 0x22ee8:
        CPU.a[7] += 4;
        word(0, add16(CPU.d[0], CPU.d[0]));
        push_word(m68k_read16(CPU.a[4] + sx16(CPU.d[0])));
        push_word(0xffff);
        return call(82, 0x468b2, 0x22efa);
    case 0x22efa:
        CPU.a[7] += 10;
        CPU.a[2] = CPU.a[0];
        m68k_write16(OVERRIDE, sub16(m68k_read16(OVERRIDE), 1));
        result(CPU.a[2]);
        return resume(54, CPU.z ? 0x22ff6 : 0x22f0c);
    case 0x22f0c:
        CPU.a[1] = CPU.a[2] + HIT_POINTS;
        word(0, m68k_read16(CPU.a[1]));
        word(0, add16(CPU.d[0], CPU.d[0]));
        m68k_write16(CPU.a[1], CPU.d[0]);
        flags_logic16(m68k_read16(TARGET));
        return resume(62, CPU.z ? 0x22ff6 : 0x22f20);
    case 0x22f20:
        CPU.d[0] = lsl32(m68k_read16(TARGET), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        /* BSET unconditionally sets bit 5 after AND #$10. The following
         * test therefore never selects the tile-order alternative. */
        byte(0, (m68k_read8(CPU.a[1] + CPU.d[0] + 2) & 16) | 32);
        flags_logic8(CPU.d[0]);
        return resume(112, CPU.z ? 0x22fa4 : 0x22f40);
    case 0x22f40: case 0x22fa4:
        slot_word(pc == 0x22fa4);
        push_long(CPU.a[2]);
        return call(54, 0x436a0, pc + 12);
    case 0x22f4c:
        CPU.a[7] += 4;
        CPU.d[0] = lsl32(m68k_read16(TARGET), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[1] + CPU.d[0] + 2) & 16);
        return resume(104, CPU.z ? 0x22f82 : 0x22f66);
    case 0x22f66: case 0x22f82:
        slot_word(pc == 0x22f66 ? 1 : 2);
        if (pc == 0x22f82) CPU.a[1] = m68k_read32(TILE_MAP);
        CPU.a[1] += 4 * m68k_read16(TARGET);
        CPU.d[0] = sub32(m68k_read8(CPU.a[1] + 3), 1);
        push_word(CPU.d[0]);
        return resume(pc == 0x22f66 ? 116 : 136, 0x22fbc);
    case 0x22fb0:
        CPU.a[7] += 4;
        slot_word(3);
        push_word(m68k_read16(TARGET));
        return resume(50, 0x22fbc);
    case 0x22fbc: return call(28, 0x2e17c, 0x22fc2);
    case 0x22fc2:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        compare_kind(CPU.d[3], 3);
        return resume(104, CPU.z ? 0x22fde : 0x22fea);
    case 0x22fde: case 0x22fea:
        slot_word(CPU.d[3]);
        push_long(CPU.a[2]);
        return call(50, pc == 0x22fde ? 0x47d18 : 0x47bcc, pc + 10);
    case 0x22fe8: return resume(10, 0x22ff4);
    case 0x22ff4:
        CPU.a[7] += 4;
        return resume(16, 0x22ff6);
    case 0x22ff6:
        word(5, add16(CPU.d[5], 1));
        return resume(8, 0x22ff8);
    case 0x22ff8:
        cmp16(CPU.d[5], CPU.d[6]);
        return resume(14, cond_lt() ? 0x22eb6 : 0x22ffe);
    case 0x22ffe:
        reload(180);
        return resume(110, SUCCESS);

    /* Saboteur. Keep the linked unit for a retry if all exits are blocked. */
    case 0x23022:
        cmp8(m68k_read8(b + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x2302a : 0x23060);
    case 0x23036: return spawn(6, 112, 0x23052);
    case 0x23052:
        CPU.a[7] += 10;
        CPU.a[2] = CPU.a[0];
        m68k_write16(OVERRIDE, sub16(m68k_read16(OVERRIDE), 1));
        return resume(50, 0x23070);
    case 0x23060:
        word(0, sx8(m68k_read8(b + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(52, 0x43656, 0x2306e);
    case 0x2306e:
        CPU.a[2] = CPU.a[0];
        return resume(4, 0x23070);
    case 0x23070:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x2311c : 0x23076);
    case 0x23076:
        word(0, m68k_read16(CPU.a[2]));
        m68k_write8(b + LINKED_UNIT, CPU.d[0]);
        slot_word(0);
        push_long(b);
        return call(74, 0x108ce, 0x23088);
    case 0x23088:
        CPU.a[7] += 4;
        move_word(3, CPU.d[0]);
        return resume(30, CPU.z ? 0x23112 : 0x23090);
    case 0x23090:
        m68k_write8(b + LINKED_UNIT, 255);
        reload(240);
        CPU.d[0] = center(CPU.d[3]);
        CPU.d[3] = CPU.d[2];
        CPU.d[2] = 10;
        slot_long(CPU.d[0]);
        push_long(CPU.a[2]);
        return call(298, 0x48534, 0x230e2);
    case 0x230e2:
        CPU.a[7] += 4;
        slot_word(9);
        push_long(CPU.a[2]);
        return call(70, 0x436a0, 0x230f0);
    case 0x230f0:
        CPU.a[7] += 4;
        slot_word(3);
        push_word(m68k_read16(TARGET));
        return call(78, 0x2e17c, 0x23102);
    case 0x23102:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_long(CPU.a[2]);
        return call(66, 0x47bcc, 0x2310e);
    case 0x2310e:
        CPU.a[7] += 4;
        return resume(26, SUCCESS);
    case 0x23112:
        m68k_write16(b + DELAY, 1);
        result(0);
        return resume(34, FINISH);
    case SUCCESS:
        result(1);
        return resume(40, FINISH);
    case FINISH:
        CPU.a[7] += 4;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(100);
    default: abort();
    }
}

native_fn palace_lookup(uint32_t pc) {
    if (pc >= 0x22cc4 && pc <= FINISH) return palace;
    if (pc >= 0x2313a && pc <= 0x2325a) return fire_missile;
    return NULL;
}
