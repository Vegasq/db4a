/* BUILD callbacks for turret targeting, turning and projectile launch. */
#include "unit_internal.h"

enum { TARGET = 0x26, FACING = 0x4e, ICONS = 0x4aa24, ROCKET_TURRET = 16 };

static void save_turret(void) {
    for (int i = 4; i >= 2; --i) save(CPU.a[i]);
    for (int i = 7; i >= 3; --i) save(CPU.d[i]);
    CPU.a[2] = m68k_read32(CPU.a[7] + 36);
    CPU.a[3] = m68k_read32(CURRENT_BUILDING);
}

static uint32_t finish_turret(void) {
    for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
    for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
    return return_to_caller(92);
}

/* BUILD[6] unlinks the unit before clearing its movement target. */
static uint32_t cancel_move(void) {
    switch (m68k_cur_block) {
    case 0xcd6e:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        word(3, unit_argument(CPU.a[2]));
        push_word(CPU.d[3]);
        return call(116, 0x2e2fa, 0xcd8a);
    case 0xcd8a:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xcdc8 : 0xcd90);
    case 0xcd90:
        compare_kind(CPU.d[3], 1);
        return resume(84, CPU.z ? 0xcda8 : 0xcdc8);
    case 0xcda8:
        push_word(CPU.d[3]);
        return call(38, 0x2e38c, 0xcdb0);
    case 0xcdb0:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        push_long(CPU.a[2]);
        return call(62, 0x23e04, 0xcdbc);
    case 0xcdbc:
        CPU.a[7] += 4;
        result(CPU.a[2]);
        return resume(30, CPU.z ? 0xcdc8 : 0xcdc2);
    case 0xcdc2:
        m68k_write16(CPU.a[2] + MOVE_TARGET, 0);
        flags_logic16(0);
        return resume(16, 0xcdc8);
    case 0xcdc8:
        result(0);
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* BUILD[8]. Keep an in-range target, otherwise scan for the closest
 * visible unit. A hidden type 1 beats the current best at up to triple
 * range and ends the search immediately. D4 is the closest distance. */
static uint32_t acquire(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xca0c:
        save_turret();
        CPU.d[5] = sx16(unit_argument(CPU.a[2]));
        CPU.d[0] = CPU.d[5];
        CPU.d[6] = add32(CPU.d[5] * 2, CPU.d[5]);
        push_word(m68k_read16(CPU.a[3] + TARGET));
        return call(220, 0x2e38c, 0xca3a);
    case 0xca3a:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0xca94 : 0xca42);
    case 0xca42: case 0xcaca:
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 2);
        if (pc == 0xca42) return resume(38, CPU.z ? 0xca94 : 0xca4e);
        return resume(38, CPU.z ? 0xcb5c : 0xcad8);
    case 0xca4e: case 0xcb12: case 0xcb3c:
        push_long(m68k_read32(CPU.a[2] + POSITION));
        push_long(m68k_read32(CPU.a[3] + POSITION));
        return call(80, 0x115ce, pc + 14);
    case 0xca5c:
        CPU.a[7] += 8;
        CPU.d[3] = sx16(CPU.d[0]);
        CPU.a[0] = type_record(CPU.a[2]);
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        return resume(122, CPU.z ? 0xca7c : 0xca88);
    case 0xca7c: case 0xca88:
        cmp32(CPU.d[3], CPU.d[pc == 0xca7c ? 6 : 5]);
        return resume(16, cond_ge() ? 0xca94 : pc + 4);
    case 0xca80: case 0xca8c:
        move_word(0, m68k_read16(CPU.a[3] + TARGET));
        return resume(22, 0xcb8c);
    case 0xca94:
        CPU.a[4] = 0;
        CPU.d[4] = 32000;
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        CPU.d[7] = lsl16(1, CPU.d[0] & 63);
        push_word(m68k_read16(PLAYER_HOUSE));
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        push_word(CPU.d[0]);
        return call(134, 0x23720, 0xcaba);
    case 0xcaba:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        return call(54, 0x2069e, 0xcac4);
    case 0xcac4:
        CPU.a[7] += 2;
        return resume(26, 0xcb62);
    case 0xcad8:
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        push_word(CPU.d[0]);
        return call(162, 0x5798, 0xcafe);
    case 0xcafe:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xcb5c : 0xcb04);
    case 0xcb04:
        word(7, CPU.d[7] & 255);
        move_word(0, m68k_read8(CPU.a[2] + VISIBILITY) & CPU.d[7]);
        return resume(42, CPU.z ? 0xcb34 : 0xcb12);
    case 0xcb20: case 0xcb4a:
        CPU.a[7] += 8;
        CPU.d[3] = sx16(CPU.d[0]);
        cmp32(CPU.d[3], CPU.d[4]);
        return resume(40, cond_ge() ? 0xcb5c : pc + 10);
    case 0xcb2a: case 0xcb54:
        cmp32(CPU.d[3], CPU.d[pc == 0xcb2a ? 5 : 6]);
        return resume(16, cond_ge() ? 0xcb5c : pc + 4);
    case 0xcb2e:
        CPU.a[4] = CPU.a[2];
        CPU.d[4] = CPU.d[3];
        flags_logic32(CPU.d[4]);
        return resume(18, 0xcb5c);
    case 0xcb34:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 1);
        return resume(30, CPU.z ? 0xcb3c : 0xcb5c);
    case 0xcb58:
        CPU.a[4] = CPU.a[2];
        return resume(14, 0xcb6a);
    case 0xcb5c:
        return call(28, 0x206ae, 0xcb62);
    case 0xcb62:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0xcb6a : 0xcaca);
    case 0xcb6a:
        result(CPU.a[4]);
        return resume(14, CPU.z ? 0xcb84 : 0xcb6e);
    case 0xcb6e: {
        uint32_t addr = CPU.a[3] + 7;
        m68k_write8(addr, m68k_read8(addr) | 0x80);
        push_word(1);
        push_word(m68k_read16(CPU.a[4]));
        return call(76, 0x2e17c, 0xcb80);
    }
    case 0xcb80:
        CPU.a[7] += 4;
        return resume(26, 0xcb8c);
    case 0xcb84:
        m68k_write8(CPU.a[3] + 7, m68k_read8(CPU.a[3] + 7) & 0x7f);
        result(0);
        return resume(30, 0xcb8c);
    case 0xcb8c:
        return finish_turret();
    default: abort();
    }
}

/* BUILD[9]. The map icon gives the initial facing. Change it by at
 * most one eighth-turn, preserving the other seven bits of the cell. */
static uint32_t turn_turret(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xcb92:
        save(CPU.a[2]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        move_word(3, unit_argument(CPU.a[2]));
        return resume(112, CPU.z ? 0xcba8 : 0xcbac);
    case 0xcba8:
        return resume(10, 0xccfe);
    case 0xcbac:
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        m68k_write8(CPU.a[0] + 15, 30);
        push_word(CPU.d[3]);
        return call(74, 0x2e1f6, 0xcbc0);
    case 0xcbc0:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        CPU.d[5] = position_tile(m68k_read32(CPU.a[0] + POSITION));
        cmp8(m68k_read8(CPU.a[0] + OBJECT_TYPE), ROCKET_TURRET);
        return resume(194, CPU.z ? 0xcbf0 : 0xcbfe);
    case 0xcbf0: case 0xcbfe:
        CPU.a[0] = m68k_read32(ICONS);
        CPU.d[6] = m68k_read16(CPU.a[0] + (pc == 0xcbf0 ? 0x30 : 0x2e));
        flags_logic16(CPU.d[6]);
        return resume(pc == 0xcbf0 ? 50 : 40, 0xcc0a);
    case 0xcc0a:
        CPU.d[6] *= 2;
        word(6, m68k_read16(CPU.a[0] + 4 + CPU.d[6]));
        CPU.d[0] = sx16(CPU.d[5]) << 2;
        CPU.a[0] = m68k_read32(TILE_MAP);
        word(0, sub16(m68k_read16(CPU.a[0] + CPU.d[0]) & 511, CPU.d[6]));
        move_word(4, CPU.d[0]);
        return resume(110, CPU.n ? 0xcc30 : 0xcc2a);
    case 0xcc2a:
        cmp16(CPU.d[4], 8);
        return resume(22, cond_lt() ? 0xcc36 : 0xcc30);
    case 0xcc30:
        result(1);
        return resume(18, 0xcd00);
    case 0xcc36:
        CPU.d[2] = ((CPU.d[3] & 0xfc0) << 18) + ((CPU.d[3] & 63) << 8) + 0x800080;
        CPU.d[3] &= 63;
        push_long(CPU.d[2]);
        CPU.d[0] = CPU.d[5] & 63;
        CPU.d[2] = add32(((CPU.d[5] & 0xfc0) << 18) + (CPU.d[0] << 8), 0x800080);
        push_long(CPU.d[2]);
        return call(308, 0x115f4, 0xcc84);
    case 0xcc84:
        CPU.a[7] += 8;
        word(3, asr16((CPU.d[0] + 16) & 255, 5));
        cmp16(CPU.d[3], CPU.d[4]);
        return resume(84, CPU.z ? 0xccfe : 0xcc9a);
    case 0xcc9a:
        word(3, sub16(CPU.d[3], CPU.d[4]));
        CPU.a[0] = 4;
        return resume(22, 0xcca4);
    case 0xcca2: case 0xccae:
        word(3, pc == 0xcca2 ? sub16(CPU.d[3], 8) : add16(CPU.d[3], 8));
        return resume(8, pc + 2);
    case 0xcca4: case 0xccb0:
        cmp16(CPU.d[3], CPU.a[0]);
        if (pc == 0xcca4) return resume(14, cond_gt() ? 0xcca2 : 0xcca8);
        return resume(14, cond_lt() ? 0xccae : 0xccb4);
    case 0xcca8:
        CPU.a[0] = sx16(-4);
        return resume(18, 0xccb0);
    case 0xccb4:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.n ? 0xccb8 : 0xccbc);
    case 0xccb8: case 0xccbc:
        word(4, pc == 0xccb8 ? sub16(CPU.d[4], 1) : add16(CPU.d[4], 1));
        return resume(pc == 0xccb8 ? 18 : 8, 0xccbe);
    case 0xccbe:
        word(4, CPU.d[4] & 7);
        word(6, CPU.d[6] + CPU.d[4]);
        CPU.d[2] = sx16(CPU.d[5]) << 2;
        CPU.a[0] = m68k_read32(TILE_MAP) + CPU.d[2];
        word(6, CPU.d[6] & 511);
        word(2, add16(m68k_read16(CPU.a[0]) & 0xfe00, CPU.d[6]));
        m68k_write16(CPU.a[0], CPU.d[2]);
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        m68k_write16(CPU.a[0] + FACING, CPU.d[4]);
        result(0);
        push_word(0);
        push_word(0);
        push_word(CPU.d[5]);
        return call(210, 0x19a8c, 0xccf8);
    case 0xccf8:
        CPU.a[7] += 6;
        result(1);
        return resume(24, 0xccfc);
    case 0xccfc:
        return resume(10, 0xcd00);
    case 0xccfe:
        result(0);
        return resume(8, 0xcd00);
    case 0xcd00:
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* BUILD[11]. Type 16 fires a rocket at three tiles and beyond, and
 * uses the same short-range projectile as a gun turret otherwise. */
static uint32_t fire_turret(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0xcdd0:
        save_turret();
        CPU.d[3] = m68k_read32(CPU.a[3] + POSITION);
        move_word(7, m68k_read16(CPU.a[3] + TARGET));
        return resume(150, CPU.z ? 0xcde8 : 0xcdec);
    case 0xcde8: case 0xce04:
        return resume(10, 0xcfda);
    case 0xcdec: case 0xce08: case 0xcea4:
        if (pc == 0xcea4) CPU.d[4] = 20;
        push_word(CPU.d[7]);
        if (pc == 0xcea4) return call(46, 0x2e256, 0xceae);
        return call(38, pc == 0xcdec ? 0x2e1f6 : 0x2e38c, pc + 8);
    case 0xcdf4:
        CPU.a[7] += 2;
        push_word(CPU.d[0]);
        return call(54, 0x5798, 0xcdfe);
    case 0xcdfe:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xce04 : 0xce08);
    case 0xce10:
        CPU.a[7] += 2;
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(34, CPU.z ? 0xce82 : 0xce18);
    case 0xce18:
        cmp8(m68k_read8(CPU.a[4] + OBJECT_TYPE), 1);
        return resume(30, CPU.z ? 0xce82 : 0xce20);
    case 0xce20:
        push_long(m68k_read32(CPU.a[4] + POSITION));
        push_long(CPU.d[3]);
        return call(68, 0x115ce, 0xce2c);
    case 0xce2c:
        CPU.a[7] += 8;
        word(2, CPU.d[0]);
        cmp16(CPU.d[2], unit_argument(CPU.a[2]));
        return resume(64, cond_ge() ? 0xce72 : 0xce3e);
    case 0xce3e: case 0xce4a:
        CPU.d[2] = m68k_read16(CPU.a[4] + OBJECT_FLAGS);
        flags_logic16(CPU.d[2]);
        CPU.z = !(CPU.d[2] & (pc == 0xce3e ? 2 : 4));
        if (pc == 0xce3e) return resume(38, CPU.z ? 0xce72 : 0xce4a);
        return resume(38, CPU.z ? 0xce56 : 0xce72);
    case 0xce56:
        word(0, sx8(m68k_read8(CPU.a[4] + HOUSE)));
        push_word(CPU.d[0]);
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        push_word(CPU.d[0]);
        return call(80, 0x23720, 0xce6c);
    case 0xce6c:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xce82 : 0xce72);
    case 0xce72: {
        uint32_t addr = CPU.a[3] + 7;
        m68k_write16(CPU.a[3] + TARGET, 0);
        flags_logic16(0);
        CPU.z = !(m68k_read8(addr) & 128);
        m68k_write8(addr, m68k_read8(addr) & 127);
        return resume(48, 0xcfda);
    }
    case 0xce82:
        CPU.d[0] = (CPU.d[3] >> 8) & 255;
        CPU.d[6] = add16((CPU.d[3] >> 24) * 64, CPU.d[0]);
        cmp8(m68k_read8(CPU.a[3] + OBJECT_TYPE), ROCKET_TURRET);
        return resume(130, CPU.z ? 0xcea4 : 0xcf0e);
    case 0xceae:
        CPU.a[7] += 2;
        push_long(CPU.d[0]);
        push_long(CPU.d[3]);
        return call(72, 0x115ce, 0xceba);
    case 0xceba:
        CPU.a[7] += 8;
        cmp16(CPU.d[0], 0x300);
        return resume(38, cond_ge() ? 0xcf5e : 0xcec4);
    case 0xcec4: case 0xcf0e: {
        bool rocket = pc == 0xcec4;
        unsigned reg = rocket ? 0 : 2;
        CPU.d[4] = 23;
        CPU.d[reg] = sx16(CPU.d[6]) << 2;
        word(reg, m68k_read16(m68k_read32(TILE_MAP) + CPU.d[reg]) & 511);
        CPU.a[0] = m68k_read32(ICONS);
        uint32_t index = 2 * m68k_read16(CPU.a[0] + (rocket ? 0x30 : 0x2e));
        CPU.d[2 - reg] = index;
        uint16_t base = m68k_read16(CPU.a[0] + index + 4);
        word(reg, add16(CPU.d[reg] - base, rocket ? 35 : 27));
        if (rocket) word(5, CPU.d[0]);
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        push_word(CPU.d[0]);
        CPU.a[0] = m68k_read32(BUILDING_TYPE_INFO);
        push_word(m68k_read16(CPU.a[0] + FOOTPRINT));
        push_word(CPU.d[6]);
        push_word(0);
        push_word(CPU.d[rocket ? 5 : 2]);
        return resume(rocket ? 264 : 250, 0xcf54);
    }
    case 0xcf54:
        return call(28, 0xae58, 0xcf5a);
    case 0xcf5a:
        CPU.a[7] += 10;
        return resume(16, 0xcf5e);
    case 0xcf5e:
        CPU.d[3] = add32(CPU.d[3], 0x800080);
        CPU.d[5] = CPU.d[6] = 0;
        word(0, CPU.d[4]);
        cmp16(CPU.d[0], 20);
        return resume(62, CPU.z ? 0xcf78 : 0xcf70);
    case 0xcf70:
        cmp16(CPU.d[0], 23);
        return resume(22, CPU.z ? 0xcf88 : 0xcf76);
    case 0xcf76:
        return resume(10, 0xcf96);
    case 0xcf78: case 0xcf88:
        CPU.d[5] = pc == 0xcf78 ? 30 : 20;
        CPU.a[0] = m68k_read32(UNIT_TYPES + (pc == 0xcf78 ? 28 : 36));
        move_word(6, m68k_read16(CPU.a[0] + RELOAD));
        if (pc == 0xcf78) word(6, add16(CPU.d[6], CPU.d[5]));
        return resume(pc == 0xcf78 ? 54 : 50, 0xcf98);
    case 0xcf96:
        CPU.d[4] = UINT32_MAX;
        flags_logic32(CPU.d[4]);
        return resume(8, 0xcf98);
    case 0xcf98:
        cmp16(CPU.d[4], 0xffff);
        return resume(22, CPU.z ? 0xcfda : 0xcf9e);
    case 0xcf9e:
        push_word(CPU.d[7]);
        push_word(CPU.d[5]);
        word(0, sx8(m68k_read8(CPU.a[3] + HOUSE)));
        push_word(CPU.d[0]);
        push_word(CPU.d[4]);
        push_long(CPU.d[3]);
        return call(98, 0x4834a, 0xcfb4);
    case 0xcfb4:
        CPU.a[7] += 12;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0xcfda : 0xcfbe);
    case 0xcfbe:
        push_word(2);
        push_word(m68k_read16(CPU.a[3]));
        return call(56, 0x2e17c, 0xcfca);
    case 0xcfca:
        CPU.a[7] += 4;
        m68k_write16(CPU.a[2] + ORIGIN, CPU.d[0]);
        m68k_write8(CPU.a[2] + LINKED_UNIT, 9);
        move_word(0, CPU.d[6]);
        return resume(58, 0xcfdc);
    case 0xcfda:
        result(0);
        return resume(8, 0xcfdc);
    case 0xcfdc:
        return finish_turret();
    default: abort();
    }
}

native_fn building_combat_lookup(uint32_t pc) {
    if (pc >= 0xca0c && pc <= 0xcb8c) return acquire;
    if (pc >= 0xcb92 && pc <= 0xcd00) return turn_turret;
    if (pc >= 0xcd6e && pc <= 0xcdc8) return cancel_move;
    if (pc >= 0xcdd0 && pc <= 0xcfdc) return fire_turret;
    return NULL;
}
