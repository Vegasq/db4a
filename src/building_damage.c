/* Destruction is staged. $00F8D6 scores the loss and starts the
 * building's script via $00F59E. The later $00F71A callback removes
 * the footprint. Both paths invalidate references via $010CDC. */
#include "unit_internal.h"

enum {
    PROTECTION = 0xffc018, SCORE = 0xffc05e, LOST = 0xffc09a, DESTROYED = 0xffc09c,
    TRACKED = 0xffc578, COST = 0x16, DYING = 0x22, CAPACITY = 0x38
};

static void compare_owner(uint32_t building) {
    word(0, sx8(m68k_read8(building + HOUSE)));
    cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
}

static uint32_t damage_building(void) {
    uint32_t pc = m68k_cur_block, building = CPU.a[2];
    switch (pc) {
    case 0xf8d6:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        result(CPU.a[2]);
        return resume(74, CPU.z ? 0xfa04 : 0xf8e6);
    case 0xf8e6:
        flags_logic16(m68k_read16(CPU.a[7] + 20));
        return resume(22, CPU.z ? 0xfa04 : 0xf8ee);
    case 0xf8ee:
        cmp16(m68k_read16(building + DYING), 1);
        return resume(30, CPU.z ? 0xfa04 : 0xf8f8);
    case 0xf8f8:
        flags_logic16(m68k_read16(PROTECTION));
        return resume(26, CPU.z ? 0xf912 : 0xf900);
    case 0xf900:
        compare_owner(building);
        return resume(42, CPU.z ? 0xf90e : 0xf912);
    case 0xf90e:
        return resume(10, 0xfa04);
    case 0xf912: {
        word(0, m68k_read16(CPU.a[7] + 20));
        uint16_t hp = sub16(m68k_read16(building + HIT_POINTS), CPU.d[0]);
        m68k_write16(building + HIT_POINTS, hp);
        flags_logic16(hp);
        return resume(46, cond_gt() ? 0xfa04 : 0xf922);
    }
    case 0xf922: {
        m68k_write16(building + HIT_POINTS, 0);
        CPU.a[1] = building_type(building);
        int cost = (int16_t)m68k_read16(CPU.a[1] + COST);
        CPU.d[3] = ((uint32_t)(cost % 100) << 16) | (uint16_t)(cost / 100);
        cmp16(CPU.d[3], 1);
        return resume(284, cond_le() ? 0xf950 : 0xf94a);
    }
    case 0xf94a: case 0xf950:
        result(pc == 0xf950 ? 1 : sx16(CPU.d[3]));
        return resume(pc == 0xf950 ? 8 : 18, 0xf952);
    case 0xf952:
        word(3, CPU.d[0]);
        slot_word(m68k_read16(PLAYER_HOUSE));
        word(0, sx8(m68k_read8(building + HOUSE)));
        push_word(CPU.d[0]);
        return call(78, 0x23720, 0xf968);
    case 0xf968:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xf98a : 0xf96e);
    case 0xf96e:
        m68k_write16(LOST, add16(m68k_read16(LOST), 1));
        cmp16(CPU.d[3], m68k_read16(SCORE));
        return resume(46, cond_le() ? 0xf982 : 0xf97c);
    case 0xf97c:
        move_word(3, m68k_read16(SCORE));
        return resume(16, 0xf982);
    case 0xf982:
        m68k_write16(SCORE, sub16(m68k_read16(SCORE), CPU.d[3]));
        return resume(26, 0xf996);
    case 0xf98a:
        m68k_write16(DESTROYED, m68k_read16(DESTROYED) + 1);
        m68k_write16(SCORE, add16(m68k_read16(SCORE), CPU.d[3]));
        return resume(36, 0xf996);
    case 0xf996:
        compare_owner(building);
        return resume(42, CPU.z ? 0xf9a4 : 0xf9b4);
    case 0xf9a4:
        cmp32(building, m68k_read32(TRACKED));
        return resume(32, CPU.z ? 0xf9ac : 0xf9b4);
    case 0xf9ac:
        result(0);
        m68k_write32(TRACKED, 0);
        return resume(28, 0xf9b4);
    case 0xf9b4:
        slot_long(building);
        return call(36, 0xf59e, 0xf9ba);
    case 0xf9ba:
        compare_owner(building);
        return resume(42, CPU.z ? 0xf9c8 : 0xf9ee);
    case 0xf9c8:
        byte(0, m68k_read8(building + HOUSE));
        flags_logic8(CPU.d[0]);
        return resume(22, CPU.z ? 0xf9dc : 0xf9ce);
    case 0xf9ce: case 0xf9d4:
        cmp8(CPU.d[0], pc == 0xf9ce ? 1 : 2);
        return resume(22, CPU.z ? (pc == 0xf9ce ? 0xf9e0 : 0xf9e4) : pc + 6);
    case 0xf9da:
        return resume(10, 0xf9e8);
    case 0xf9dc: case 0xf9e0: case 0xf9e4: case 0xf9e8:
        CPU.d[3] = pc == 0xf9e8 ? UINT32_MAX : 22 + (pc - 0xf9dc) / 4;
        flags_logic32(CPU.d[3]);
        return resume(pc == 0xf9e8 ? 8 : 18, 0xf9ea);
    case 0xf9ea: case 0xf9ee:
        slot_word(pc == 0xf9ea ? CPU.d[3] : 21);
        return resume(pc == 0xf9ea ? 18 : 12, 0xf9f2);
    case 0xf9f2:
        return call(28, 0xa8de, 0xf9f8);
    case 0xf9f8:
        slot_long(building);
        return call(40, 0x10cdc, 0xfa00);
    case 0xfa00: case 0xfa04:
        result(pc == 0xfa00);
        return resume(pc == 0xfa00 ? 18 : 8, 0xfa06);
    case 0xfa06:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(60);
    default: abort();
    }
}
/* Start the death script, detach the building's contents, and adjust
 * credits for its share of occupied storage. Type 8 links another
 * building recursively. Other linked IDs form a chain of units. */
static uint32_t destroy_building(void) {
    uint32_t pc = m68k_cur_block, building = CPU.a[2], house = CPU.a[3];
    switch (pc) {
    case 0xf59e:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        result(CPU.a[2]);
        return resume(82, CPU.z ? 0xf712 : 0xf5ae);
    case 0xf5ae:
        slot_long(building);
        return call(40, 0x9a08, 0xf5b6);
    case 0xf5b6:
        m68k_write16(building + DYING, 1);
        m68k_write16(building + OBJECT_FLAGS, m68k_read16(building + OBJECT_FLAGS) & 0xdffd);
        m68k_write16(building + 0x14, 0);
        slot_long(0xffc1c8);
        save(building + 0x16);
        return call(124, 0x16e78, 0xf5d8);
    case 0xf5d8:
        CPU.a[7] += 4;
        word(0, sx8(m68k_read8(building + OBJECT_TYPE)));
        slot_word(CPU.d[0]);
        save(building + 0x16);
        return call(92, 0x16e9c, 0xf5ec);
    case 0xf5ec:
        CPU.a[7] += 4;
        slot_word(44);
        return call(56, 0xa7d8, 0xf5f8);
    case 0xf5f8:
        byte(3, m68k_read8(building + LINKED_UNIT));
        CPU.d[0] = UINT32_MAX;
        m68k_write8(building + LINKED_UNIT, 255);
        cmp8(CPU.d[3], 255);
        return resume(46, CPU.z ? 0xf642 : 0xf606);
    case 0xf606:
        cmp8(m68k_read8(building + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0xf60e : 0xf63c);
    case 0xf60e: case 0xf626:
        word(3, sx8(CPU.d[3]));
        slot_word(CPU.d[3]);
        return call(40, pc == 0xf60e ? 0xbafe : 0x43656, pc + 10);
    case 0xf618:
        slot_long(CPU.a[0]);
        return call(36, 0xf59e, 0xf61e);
    case 0xf61e:
        m68k_write8(building + LINKED_UNIT, 255);
        flags_logic8(255);
        return resume(26, 0xf642);
    case 0xf630:
        byte(3, m68k_read8(CPU.a[0] + LINKED_UNIT));
        slot_long(CPU.a[0]);
        return call(52, 0x4706a, 0xf63c);
    case 0xf63c:
        cmp8(CPU.d[3], 255);
        return resume(22, CPU.z ? 0xf642 : 0xf626);
    case 0xf642: case 0xf700:
        word(0, sx8(m68k_read8(building + HOUSE)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, pc + 14);
    case 0xf650:
        CPU.a[3] = CPU.a[0];
        CPU.d[0] = m68k_read32(CPU.a[3] + HOUSE_CREDITS);
        slot_word(CPU.d[0]);
        CPU.d[0] = m68k_read32(CPU.a[3] + HOUSE_STORAGE);
        push_word(CPU.d[0]);
        return call(82, 0x199f6, 0xf664);
    case 0xf664:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        CPU.a[0] = building_type(building);
        push_word(m68k_read16(CPU.a[0] + CAPACITY));
        return call(138, 0x199d8, 0xf684);
    case 0xf684:
        CPU.a[7] += 2;
        CPU.d[3] = (uint16_t)CPU.d[0];
        cmp32(CPU.d[3], m68k_read32(house + HOUSE_CREDITS));
        return resume(60, CPU.c ? 0xf694 : 0xf69a);
    case 0xf694:
        CPU.d[0] = (uint16_t)CPU.d[3];
        flags_logic16(CPU.d[0]);
        return resume(22, 0xf69e);
    case 0xf69a:
        result(m68k_read32(house + HOUSE_CREDITS));
        return resume(16, 0xf69e);
    case 0xf69e:
        word(3, CPU.d[0]);
        CPU.d[0] = (uint16_t)CPU.d[3];
        m68k_write32(house + HOUSE_CREDITS, sub32(m68k_read32(house + HOUSE_CREDITS), CPU.d[0]));
        compare_owner(building);
        return resume(78, CPU.z ? 0xf6f8 : 0xf6b6);
    case 0xf6b6:
        CPU.a[1] = building_type(building);
        word(3, m68k_read16(CPU.a[1] + COST));
        cmp16(m68k_read16(0xffc050), 7);
        return resume(114, cond_le() ? 0xf6dc : 0xf6d6);
    case 0xf6d6:
        word(0, lsr16(CPU.d[3], 1));
        word(3, add16(CPU.d[3], CPU.d[0]));
        return resume(22, 0xf6dc);
    case 0xf6dc:
        CPU.d[0] = (uint16_t)CPU.d[3];
        push_long(CPU.d[0]);
        word(0, sx8(m68k_read8(building + HOUSE)));
        push_word(CPU.d[0]);
        return call(80, 0x2291e, 0xf6f0);
    case 0xf6f0: {
        CPU.a[7] += 2;
        CPU.d[0] = restore();
        uint32_t addr = CPU.a[0] + HOUSE_CREDITS;
        m68k_write32(addr, add32(m68k_read32(addr), CPU.d[0]));
        return resume(48, 0xf6f8);
    }
    case 0xf6f8:
        cmp8(m68k_read8(building + OBJECT_TYPE), 9);
        return resume(30, CPU.z ? 0xf700 : 0xf712);
    case 0xf70e:
        m68k_write16(CPU.a[0] + 0x1e, sub16(m68k_read16(CPU.a[0] + 0x1e), 1));
        return resume(16, 0xf712);
    case 0xf712:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(68);
    default: abort();
    }
}
/* Comparisons at $10D22 and $10D70 extend the reference as signed
 * and the building handle as unsigned. Keep the two extensions even
 * when that makes the clear path unreachable for a tagged handle. */
static uint32_t clear_building_refs(void) {
    uint32_t pc = m68k_cur_block, object = CPU.a[2];
    switch (pc) {
    case 0x10cdc:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        result(CPU.a[2]);
        return resume(74, CPU.z ? 0x10cea : 0x10cee);
    case 0x10cea:
        return resume(10, 0x10d96);
    case 0x10cee:
        slot_word(2);
        push_word(m68k_read16(object + OBJECT_ID));
        return call(54, 0x2e17c, 0x10cfa);
    case 0x10cfa:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_long(object);
        return call(60, 0x23e04, 0x10d06);
    case 0x10d06:
        slot_word(0xffff);
        push_word(0xffff);
        CPU.d[0] = 0;
        push_long(0);
        return call(76, 0x4321c, 0x10d16);
    case 0x10d16:
        CPU.a[7] += 6;
        return resume(26, 0x10d58);
    case 0x10d1a: case 0x10d2e:
        slot_long(object);
        return call(40, pc == 0x10d1a ? 0x23df2 : 0x23e04, pc + 8);
    case 0x10d22:
        CPU.d[0] = sx16(CPU.d[0]);
        CPU.d[3] &= 0xffff;
        cmp32(CPU.d[0], CPU.d[3]);
        return resume(32, CPU.z ? 0x10d2e : 0x10d36);
    case 0x10d36: case 0x10d42:
        cmp16(CPU.d[3], m68k_read16(object + (pc == 0x10d36 ? MOVE_TARGET : ATTACK_TARGET)));
        return resume(22, pc + (CPU.z ? 6 : 12));
    case 0x10d3c: case 0x10d48: case 0x10d80: {
        unsigned field = pc == 0x10d3c ? MOVE_TARGET : pc == 0x10d48 ? ATTACK_TARGET : TEAM_TARGET;
        m68k_write16(object + field, 0);
        flags_logic16(0);
        return resume(16, pc + 6);
    }
    case 0x10d4e: case 0x10d86:
        CPU.d[0] = 0;
        slot_long(0);
        return call(48, pc == 0x10d4e ? 0x43246 : 0x2de9e, pc + 10);
    case 0x10d58: case 0x10d90:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        if (pc == 0x10d58) return resume(18, CPU.z ? 0x10d5e : 0x10d1a);
        return resume(18, CPU.z ? 0x10d96 : 0x10d70);
    case 0x10d5e:
        slot_word(0xffff);
        CPU.d[0] = 0;
        push_long(0);
        return call(62, 0x2de7a, 0x10d6c);
    case 0x10d6c:
        CPU.a[7] += 4;
        return resume(26, 0x10d90);
    case 0x10d70:
        CPU.d[0] = sx16(m68k_read16(object + TEAM_TARGET));
        CPU.d[3] &= 0xffff;
        cmp32(CPU.d[0], CPU.d[3]);
        return resume(44, CPU.z ? 0x10d80 : 0x10d86);
    case 0x10d96:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* $00FA28. Walk the appropriate target list, ignoring hidden
 * buildings. Type 4 also satisfies the type 3 prerequisite. */
static uint32_t building_mask(void) {
    switch (m68k_cur_block) {
    case 0xfa28:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.d[3] = 0;
        word(0, m68k_read16(CPU.a[7] + 12));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(74, CPU.z ? 0xfa3a : 0xfa3e);
    case 0xfa3a:
        result(CPU.d[3]);
        return resume(14, 0xfa40);
    case 0xfa3e:
        result(1);
        return resume(8, 0xfa40);
    case 0xfa40:
        push_word(CPU.d[0]);
        return call(38, 0x20654, 0xfa48);
    case 0xfa48:
        CPU.a[7] += 2;
        return resume(26, 0xfa6c);
    case 0xfa4c:
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 4);
        return resume(38, CPU.z ? 0xfa58 : 0xfa66);
    case 0xfa58:
        CPU.d[2] = sx8(m68k_read8(CPU.a[2] + OBJECT_TYPE));
        CPU.d[0] = lsl32(1, CPU.d[2] & 63);
        CPU.d[3] |= CPU.d[0];
        flags_logic32(CPU.d[3]);
        return resume(52, 0xfa66);
    case 0xfa66:
        return call(28, 0x20664, 0xfa6c);
    case 0xfa6c:
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(18, CPU.z ? 0xfa72 : 0xfa4c);
    case 0xfa72:
        CPU.z = !(CPU.d[3] & 16);
        return resume(18, CPU.z ? 0xfa7c : 0xfa78);
    case 0xfa78:
        CPU.z = !(CPU.d[3] & 8);
        CPU.d[3] |= 8;
        return resume(12, 0xfa7c);
    case 0xfa7c:
        result(CPU.d[3]);
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(48);
    default: abort();
    }
}

native_fn building_damage_lookup(uint32_t pc) {
    if (pc >= 0xfa28 && pc <= 0xfa7c) return building_mask;
    if (pc >= 0xf59e && pc <= 0xf712) return destroy_building;
    if (pc >= 0xf8d6 && pc <= 0xfa06) return damage_building;
    if (pc >= 0x10cdc && pc <= 0x10d96) return clear_building_refs;
    return NULL;
}
