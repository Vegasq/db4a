/* Unit ownership changes and invalidation of references. */
#include "unit_internal.h"

enum {
    TEAM_CURSOR = 0xffdc54, TEAM_TOTAL = 0xffdc5c, TEAMS = 0xffdc60,
    DEVIATION = 0x5f, ORIGINAL_HOUSE = 0x74, TARGET_NODE = 0x4c,
    UNIT_COUNTS = 0x4aa06, HOUSE_INFO = 0x6c756
};

/* $02DE7A / $02DE9E. A team cursor has a house filter and an index.
 * Unlike the object cursors, it has no type or hidden-object check. */
static uint32_t find_team(void) {
    uint32_t cursor = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x2de7a:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x2de82 : 0x2de88);
    case 0x2de82:
        CPU.a[0] = TEAM_CURSOR;
        return resume(20, 0x2de88);
    case 0x2de88:
        m68k_write16(CPU.a[0], m68k_read16(CPU.a[7] + 8));
        m68k_write16(CPU.a[0] + 4, 0xffff);
        push_long(CPU.a[0]);
        return call(74, 0x2de9e, 0x2de9a);
    case 0x2de9a:
        CPU.a[7] += 4;
        return return_to_caller(32);
    case 0x2de9e:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        result(CPU.a[2]);
        return resume(66, CPU.z ? 0x2deaa : 0x2deb0);
    case 0x2deaa:
        CPU.a[2] = TEAM_CURSOR;
        return resume(20, 0x2deb0);
    case 0x2deb0:
        word(1, m68k_read16(cursor));
        word(2, m68k_read16(cursor + 4));
        cmp16(CPU.d[2], m68k_read16(TEAM_TOTAL));
        return resume(46, cond_ge() ? 0x2dec0 : 0x2debe);
    case 0x2debe:
        word(2, add16(CPU.d[2], 1));
        return resume(8, 0x2dec0);
    case 0x2dec0:
        word(0, lsl16(CPU.d[2], 2));
        CPU.a[4] = TEAMS + sx16(CPU.d[0]);
        CPU.a[1] = UINT32_MAX;
        return resume(64, 0x2deea);
    case 0x2ded2:
        CPU.a[3] = m68k_read32(CPU.a[4]);
        cmp16(CPU.d[1], CPU.a[1]);
        return resume(26, CPU.z ? 0x2dede : 0x2ded8);
    case 0x2ded8:
        cmp16(CPU.d[1], m68k_read16(CPU.a[3] + TEAM_HOUSE));
        return resume(22, CPU.z ? 0x2dede : 0x2dee6);
    case 0x2dede: case 0x2def2:
        m68k_write16(cursor + 4, CPU.d[2]);
        flags_logic16(CPU.d[2]);
        CPU.a[0] = m68k_cur_block == 0x2dede ? CPU.a[3] : 0;
        return resume(m68k_cur_block == 0x2dede ? 26 : 20, 0x2def8);
    case 0x2dee6:
        CPU.a[4] += 4;
        word(2, add16(CPU.d[2], 1));
        return resume(24, 0x2deea);
    case 0x2deea:
        cmp16(CPU.d[2], m68k_read16(TEAM_TOTAL));
        return resume(26, cond_lt() ? 0x2ded2 : 0x2def2);
    case 0x2def8:
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* $04900E. D3 holds a tagged unit id. A single private iterator at
 * A6-18 is reused for all three passes. Harvesters keep their resource
 * target. Only building types 15 and 16 have the target at +26. */
static uint32_t clear_references(void) {
    uint32_t pc = m68k_cur_block, object = CPU.a[2], unit = CPU.a[3];
    uint32_t cursor = CPU.a[6] - 18;
    switch (pc) {
    case 0x4900e:
        save(CPU.a[6]);
        CPU.a[6] = CPU.a[7];
        m68k_write32(CPU.a[6] - 12, CPU.d[3]);
        m68k_write32(CPU.a[6] - 8, object);
        m68k_write32(CPU.a[6] - 4, unit);
        CPU.a[7] -= 24;
        CPU.a[3] = m68k_read32(CPU.a[6] + 8);
        result(CPU.a[3]);
        return resume(86, CPU.z ? 0x49020 : 0x49024);
    case 0x49020:
        return resume(10, 0x4912c);
    case 0x49024:
        slot_word(1);
        push_word(m68k_read16(unit + OBJECT_ID));
        return call(54, 0x2e17c, 0x49030);
    case 0x49030:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_long(unit);
        return call(60, 0x23e04, 0x4903c);
    case 0x4903c: case 0x4909e:
        CPU.d[0] = UINT32_MAX;
        slot_word(0xffff);
        push_word(0xffff);
        save(cursor);
        return pc == 0x4903c ? call(78, 0x4321c, 0x4904c) : call(78, 0xb850, 0x490ae);
    case 0x4904c: case 0x490ae: case 0x49100:
        CPU.a[7] += pc == 0x49100 ? 4 : 6;
        return resume(26, pc == 0x4904c ? 0x49098 : (pc == 0x490ae ? 0x490e4 : 0x49126));
    case 0x49050: case 0x4905c:
        cmp16(CPU.d[3], m68k_read16(object + (pc == 0x49050 ? MOVE_TARGET : ATTACK_TARGET)));
        if (pc == 0x49050) return resume(22, CPU.z ? 0x49056 : 0x4905c);
        return resume(22, CPU.z ? 0x49062 : 0x49070);
    case 0x49056: case 0x4906a: case 0x490d2: case 0x49114: {
        unsigned offset = pc == 0x49056 ? MOVE_TARGET : pc == 0x4906a ? ATTACK_TARGET :
                          pc == 0x490d2 ? 0x26 : TEAM_TARGET;
        m68k_write16(object + offset, 0);
        flags_logic16(0);
        return resume(16, pc + 6);
    }
    case 0x49062:
        cmp8(m68k_read8(object + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x49070 : 0x4906a);
    case 0x49070: case 0x49084:
        slot_long(object);
        return call(40, pc == 0x49070 ? 0x23df2 : 0x23e04, pc + 8);
    case 0x49078: case 0x490c2: case 0x49104:
        if (pc != 0x49078)
            word(0, m68k_read16(object + (pc == 0x490c2 ? 0x26 : TEAM_TARGET)));
        CPU.d[0] = sx16(CPU.d[0]);
        CPU.d[3] &= 0xffff;
        cmp32(CPU.d[0], CPU.d[3]);
        if (pc == 0x49078) return resume(32, CPU.z ? 0x49084 : 0x4908c);
        return resume(44, CPU.z ? pc + 16 : pc + 22);
    case 0x4908c: case 0x490d8: case 0x4911a:
        CPU.a[0] = cursor;
        slot_long(cursor);
        if (pc == 0x4908c) return call(56, 0x43246, 0x49098);
        if (pc == 0x490d8) return call(56, 0xb87a, 0x490e4);
        return call(56, 0x2de9e, 0x49126);
    case 0x49098: case 0x490e4: case 0x49126:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        if (pc == 0x49098) return resume(18, CPU.z ? 0x4909e : 0x49050);
        if (pc == 0x490e4) return resume(18, CPU.z ? 0x490ea : 0x490b2);
        return resume(18, CPU.z ? 0x4912c : 0x49104);
    case 0x490b2: case 0x490ba:
        cmp8(m68k_read8(object + OBJECT_TYPE), pc == 0x490b2 ? 15 : 16);
        return resume(30, CPU.z ? 0x490c2 : (pc == 0x490b2 ? 0x490ba : 0x490d8));
    case 0x490ea:
        slot_long(unit);
        return call(40, 0x2e406, 0x490f2);
    case 0x490f2:
        slot_word(0xffff);
        save(cursor);
        return call(64, 0x2de7a, 0x49100);
    case 0x4912c:
        CPU.a[7] = CPU.a[6] - 12;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[6] = restore();
        return return_to_caller(64);
    default: abort();
    }
}

/* $049136. Remove the player's order flag and team assignment. */
static uint32_t release_control(void) {
    uint32_t unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x49136:
        push_long(unit);
        CPU.a[2] = m68k_read32(CPU.a[7] + 8);
        result(CPU.a[2]);
        return resume(44, CPU.z ? 0x4919c : 0x49140);
    case 0x49140:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x4914e : 0x4919c);
    case 0x4914e:
        test_word_bit(unit + OBJECT_FLAGS, 2);
        return resume(38, CPU.z ? 0x4919c : 0x4915a);
    case 0x4915a:
        m68k_write8(unit + OBJECT_FLAGS + 1, m68k_read8(unit + OBJECT_FLAGS + 1) & ~2);
        push_long(unit);
        return call(64, 0x2e406, 0x49168);
    case 0x49168:
        CPU.a[7] += 4;
        cmp32(unit, m68k_read32(SELECTED_UNIT));
        return resume(48, CPU.z ? 0x49172 : 0x49198);
    case 0x49172:
        cmp16(m68k_read16(0xffc264), 1);
        return resume(34, CPU.z ? 0x4917c : 0x49198);
    case 0x4917c:
        CPU.d[0] = 0;
        m68k_write32(0xffc18c, 0);
        m68k_write16(0xffc190, 0xffff);
        push_word(4);
        return call(90, 0x203dc, 0x49196);
    case 0x49196:
        CPU.a[7] += 2;
        return resume(16, 0x49198);
    case 0x49198: case 0x4919c:
        result(m68k_cur_block == 0x49198);
        return resume(CPU.z ? 8 : 18, 0x4919e);
    case 0x4919e:
        CPU.a[2] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

/* $00476E changes only the two palette bits in a sprite attribute. */
static uint32_t set_palette(void) {
    CPU.a[0] = sx16(m68k_read16(CPU.a[7] + 4));
    uint32_t addr = CPU.a[0] + 6;
    uint16_t value = m68k_read16(addr) & 0x9fff;
    m68k_write16(addr, value);
    uint16_t house = m68k_read16(CPU.a[7] + 6);
    word(0, m68k_read16(0x4788 + sx16(add16(house, house))));
    value |= CPU.d[0];
    m68k_write16(addr, value);
    flags_logic16(value);
    return return_to_caller(90);
}

static void change_count(uint32_t unit, bool add) {
    uint32_t house = sx8(m68k_read8(unit + HOUSE));
    CPU.d[0] = lsl32(house, 2);
    CPU.a[4] = m68k_read32(UNIT_COUNTS + CPU.d[0]);
    word(0, sx8(m68k_read8(unit + OBJECT_TYPE)));
    uint32_t counter = CPU.a[4] + sx16(CPU.d[0]);
    uint8_t n = m68k_read8(counter);
    m68k_write8(counter, add ? add8(n, 1) : sub8(n, 1));
}

/* $047A5A. Reduce the signed counter by the requested amount or by
 * the current house's default. On expiry, remove the old target node
 * before restoring the original owner and registering a replacement. */
static uint32_t reduce_deviation(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], type = CPU.a[3];
    switch (pc) {
    case 0x47a5a:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[3]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CPU.a[7] + 28);
        word(3, m68k_read16(CPU.a[7] + 32));
        result(CPU.a[2]);
        return resume(102, CPU.z ? 0x47a6c : 0x47a70);
    case 0x47a6c: case 0x47a76: case 0x47ab4:
        return resume(10, 0x47bc2);
    case 0x47a70:
        flags_logic8(m68k_read8(unit + DEVIATION));
        return resume(22, CPU.z ? 0x47a76 : 0x47a7a);
    case 0x47a7a:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x47a7e : 0x47a96);
    case 0x47a7e: {
        CPU.a[0] = HOUSE_INFO;
        uint16_t twice = 2 * sx8(m68k_read8(unit + HOUSE));
        word(2, twice);
        word(0, sub16(twice << 4, twice));
        move_word(3, m68k_read16(HOUSE_INFO + sx16(CPU.d[0])));
        return resume(76, 0x47a96);
    }
    case 0x47a96:
        CPU.a[1] = type_record(unit);
        test_word_bit(CPU.a[1] + 0x38, 0x8000);
        return resume(106, CPU.z ? 0x47ab4 : 0x47ab8);
    case 0x47ab8:
        CPU.a[3] = type_record(unit);
        word(0, sx8(m68k_read8(unit + DEVIATION)));
        cmp16(CPU.d[0], CPU.d[3]);
        return resume(98, cond_gt() ? 0x47bbe : 0x47ad6);
    case 0x47ad6:
        m68k_write8(unit + DEVIATION, 1);
        change_count(unit, false);
        slot_word(m68k_read16(unit + TARGET_NODE));
        return call(168, 0x207dc, 0x47b04);
    case 0x47b04:
        m68k_write8(unit + HOUSE, m68k_read8(unit + ORIGINAL_HOUSE));
        slot_long(unit);
        return call(60, 0x2058a, 0x47b12);
    case 0x47b12:
        m68k_write16(unit + TARGET_NODE, CPU.d[0]);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        slot_word(CPU.d[0]);
        push_word(m68k_read16(unit + 0x10));
        return call(82, 0x476e, 0x47b28);
    case 0x47b28:
        CPU.a[7] += 2;
        change_count(unit, true);
        m68k_write8(unit + DEVIATION, 0);
        m68k_write8(unit + OBJECT_FLAGS + 1, m68k_read8(unit + OBJECT_FLAGS + 1) | 64);
        slot_long(unit);
        push_word(2);
        return call(214, 0x19b48, 0x47b60);
    case 0x47b60:
        CPU.a[7] += 2;
        m68k_write8(unit + OBJECT_FLAGS + 1, m68k_read8(unit + OBJECT_FLAGS + 1) & ~64);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(80, CPU.z ? 0x47b76 : 0x47b82);
    case 0x47b76:
        m68k_write8(unit + VISIBILITY, 255);
        slot_word(m68k_read16(type + 0x28));
        return resume(42, 0x47b94);
    case 0x47b82:
        word(2, sx8(m68k_read8(unit + HOUSE)));
        CPU.d[0] = lsl16(1, CPU.d[2] & 63);
        m68k_write8(unit + VISIBILITY, CPU.d[0]);
        slot_word(m68k_read16(type + 0x4a));
        return resume(66, 0x47b94);
    case 0x47b94:
        push_long(unit);
        return call(42, 0x436a0, 0x47b9c);
    case 0x47b9c:
        CPU.a[7] += 4;
        slot_long(unit);
        return call(56, 0x4900e, 0x47ba6);
    case 0x47ba6:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x47bb4 : 0x47bae);
    case 0x47bae:
        m68k_write16(unit + ATTACK_TARGET, 0);
        flags_logic16(0);
        return resume(16, 0x47bb4);
    case 0x47bb4:
        m68k_write16(unit + MOVE_TARGET, 0);
        result(1);
        return resume(34, 0x47bc4);
    case 0x47bbe:
        m68k_write8(unit + DEVIATION, sub8(m68k_read8(unit + DEVIATION), CPU.d[3]));
        return resume(12, 0x47bc2);
    case 0x47bc2:
        result(0);
        return resume(8, 0x47bc4);
    case 0x47bc4:
        CPU.a[7] += 8;
        CPU.d[3] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* $047882. A successful deviation changes ownership for 120 ticks.
 * The probability is based on the old house. Only one random draw
 * is consumed, after all immunity and timer checks have passed. */
static uint32_t deviate(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x47882:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 28);
        word(3, m68k_read16(CPU.a[7] + 32));
        result(CPU.a[2]);
        return resume(110, CPU.z ? 0x47894 : 0x47898);
    case 0x47894: case 0x478b6: case 0x478d8:
        return resume(10, 0x47a50);
    case 0x47898:
        CPU.a[3] = type_record(unit);
        test_word_bit(CPU.a[3] + 0x38, 0x8000);
        return resume(106, CPU.z ? 0x478b6 : 0x478ba);
    case 0x478ba:
        flags_logic8(m68k_read8(unit + DEVIATION));
        return resume(22, CPU.z ? 0x478c2 : 0x47a50);
    case 0x478c2:
        test_word_bit(info + 0x38, 0x1000);
        return resume(38, CPU.z ? 0x478d0 : 0x47a50);
    case 0x478d0:
        cmp8(m68k_read8(unit + HOUSE), 3);
        return resume(30, CPU.z ? 0x478d8 : 0x478dc);
    case 0x478dc: {
        CPU.a[1] = HOUSE_INFO;
        uint16_t twice = 2 * sx8(m68k_read8(unit + HOUSE));
        word(2, twice);
        uint16_t offset = sub16(twice << 4, twice);
        word(4, m68k_read16(HOUSE_INFO + sx16(offset)));
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(118, CPU.z ? 0x47908 : 0x47902);
    }
    case 0x47902:
        word(0, lsr16(CPU.d[4], 3));
        word(4, sub16(CPU.d[4], CPU.d[0]));
        return resume(22, 0x47908);
    case 0x47908:
        return call(28, 0x4396, 0x4790e);
    case 0x4790e:
        CPU.d[0] &= 255;
        CPU.d[4] &= 65535;
        cmp32(CPU.d[0], CPU.d[4]);
        return resume(44, cond_ge() ? 0x47a50 : 0x47920);
    case 0x47920:
        change_count(unit, false);
        slot_word(m68k_read16(unit + TARGET_NODE));
        return call(152, 0x207dc, 0x47948);
    case 0x47948:
        m68k_write8(unit + HOUSE, CPU.d[3]);
        slot_long(unit);
        return call(52, 0x2058a, 0x47954);
    case 0x47954:
        m68k_write16(unit + TARGET_NODE, CPU.d[0]);
        slot_word(CPU.d[3]);
        push_word(m68k_read16(unit + 0x10));
        return call(66, 0x476e, 0x47964);
    case 0x47964: {
        CPU.a[7] += 2;
        CPU.d[3] = lsl32(CPU.d[3] & 65535, 2);
        CPU.a[4] = m68k_read32(UNIT_COUNTS + CPU.d[3]);
        word(0, sx8(m68k_read8(unit + OBJECT_TYPE)));
        uint32_t addr = CPU.a[4] + sx16(CPU.d[0]);
        m68k_write8(addr, add8(m68k_read8(addr), 1));
        m68k_write8(unit + DEVIATION, 120);
        slot_long(unit);
        push_word(2);
        return call(186, 0x19b48, 0x47994);
    }
    case 0x47994:
        CPU.a[7] += 2;
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(58, CPU.z ? 0x479a4 : 0x479ac);
    case 0x479a4:
        m68k_write8(unit + VISIBILITY, 255);
        flags_logic8(255);
        return resume(26, 0x479ba);
    case 0x479ac:
        word(2, sx8(m68k_read8(unit + HOUSE)));
        CPU.d[0] = lsl16(1, CPU.d[2] & 63);
        m68k_write8(unit + VISIBILITY, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(50, 0x479ba);
    case 0x479ba:
        CPU.d[0] = lsl32(position_tile(m68k_read32(unit + POSITION)), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[1] + CPU.d[0] + 2) & 8);
        return resume(288, CPU.z ? 0x47a12 : 0x47a02);
    case 0x47a02:
        slot_word(m68k_read16(PLAYER_HOUSE));
        push_long(unit);
        return call(62, 0x23260, 0x47a10);
    case 0x47a10:
        CPU.a[7] += 4;
        return resume(16, 0x47a12);
    case 0x47a12:
        cmp16(m68k_read16(PLAYER_HOUSE), 2);
        return resume(34, CPU.z ? 0x47a1c : 0x47a22);
    case 0x47a1c: case 0x47a22:
        slot_word(m68k_read16(info + (pc == 0x47a1c ? 0x28 : 0x4a)));
        return resume(pc == 0x47a1c ? 26 : 16, 0x47a26);
    case 0x47a26:
        push_long(unit);
        return call(42, 0x436a0, 0x47a2e);
    case 0x47a2e:
        CPU.a[7] += 4;
        slot_long(unit);
        return call(56, 0x4900e, 0x47a38);
    case 0x47a38:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x47a46 : 0x47a40);
    case 0x47a40:
        m68k_write16(unit + ATTACK_TARGET, 0);
        flags_logic16(0);
        return resume(16, 0x47a46);
    case 0x47a46:
        m68k_write16(unit + MOVE_TARGET, 0);
        result(1);
        return resume(34, 0x47a52);
    case 0x47a50:
        result(0);
        return resume(8, 0x47a52);
    case 0x47a52:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

/* $00ADBE. The incoming A2 still points to the projectile. Choose
 * the opposing candidate list, then save the successor before any
 * ownership change can remove a node from that list. */
static uint32_t deviation_cloud(void) {
    uint32_t frame = CPU.a[6], unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0xadbe:
        save(frame);
        CPU.a[6] = frame = CPU.a[7];
        CPU.a[7] -= 20;
        for (int i = 3; i <= 5; ++i) m68k_write32(frame - 16 + (i-3)*4, CPU.d[i]);
        m68k_write32(frame - 4, unit);
        CPU.d[3] = m68k_read32(frame + 10);
        word(4, m68k_read16(frame + 14));
        push_word(57);
        return call(134, 0xa7d8, 0xadda);
    case 0xadda:
        CPU.a[7] += 2;
        push_word(3);
        push_long(CPU.d[3]);
        push_word(m68k_read16(frame + 8));
        return call(90, 0xaeda, 0xadec);
    case 0xadec:
        CPU.a[7] += 8;
        push_word(m68k_read16(PLAYER_HOUSE));
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        return call(92, 0x23720, 0xae02);
    case 0xae02:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        return call(54, 0x20708, 0xae0c);
    case 0xae0c:
        return resume(10, 0xae46);
    case 0xae0e:
        push_word(m68k_read16(unit + TARGET_NODE));
        return call(46, 0x20688, 0xae18);
    case 0xae18:
        CPU.a[7] += 2;
        word(5, CPU.d[0]);
        push_long(m68k_read32(unit + POSITION));
        push_long(CPU.d[3]);
        return call(88, 0x115ce, 0xae28);
    case 0xae28:
        CPU.a[7] += 8;
        word(0, asr16(CPU.d[0], 4));
        cmp16(CPU.d[0], 32);
        return resume(52, cond_ge() ? 0xae3e : 0xae32);
    case 0xae32:
        push_word(CPU.d[4]);
        push_long(unit);
        return call(52, 0x47882, 0xae3c);
    case 0xae3c:
        CPU.a[7] += 6;
        return resume(16, 0xae3e);
    case 0xae3e:
        push_word(CPU.d[5]);
        return call(38, 0x20716, 0xae46);
    case 0xae46:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0xae4e : 0xae0e);
    case 0xae4e:
        for (int i = 3; i <= 5; ++i) CPU.d[i] = m68k_read32(frame - 16 + (i-3)*4);
        CPU.a[2] = m68k_read32(frame - 4);
        CPU.a[7] = frame;
        CPU.a[6] = restore();
        return return_to_caller(72);
    default: abort();
    }
}

native_fn control_lookup(uint32_t pc) {
    if (pc >= 0x47882 && pc <= 0x47a52) return deviate;
    if (pc >= 0xadbe && pc <= 0xae4e) return deviation_cloud;
    if (pc == 0x476e) return set_palette;
    if (pc >= 0x2de7a && pc <= 0x2def8) return find_team;
    if (pc >= 0x47a5a && pc <= 0x47bc4) return reduce_deviation;
    if (pc >= 0x4900e && pc <= 0x4912c) return clear_references;
    if (pc >= 0x49136 && pc <= 0x4919e) return release_control;
    return NULL;
}
