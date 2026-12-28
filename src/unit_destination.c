/* UNIT[5] and the general move-target setter. An EMC target can be
 * a tile, a unit or a building. Preserve the distinction between the
 * original script argument and the occupant found at that location. */
#include "unit_internal.h"

static void set_destination(uint32_t unit, uint16_t target) {
    m68k_write16(unit + MOVE_TARGET, target);
    m68k_write8(unit + ROUTE, 0xff);
    flags_logic8(0xff);
}

/* $044D7E. A harvester keeps a non-building reference verbatim,
 * even if the tile is occupied. Skip buildings already linked. */
static uint32_t script_destination(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x44d7e:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        CPU.a[3] = m68k_read32(CURRENT_UNIT);
        move_word(3, unit_argument(CPU.a[2]));
        return resume(116, CPU.z ? 0x44df6 : 0x44d9a);
    case 0x44d9a: case 0x44db0:
        push_word(CPU.d[3]);
        return call(38, pc == 0x44d9a ? 0x2e2fa : 0x2e1d0, pc + 8);
    case 0x44da2:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x44df6 : 0x44da8);
    case 0x44da8:
        cmp8(m68k_read8(CPU.a[3] + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x44db0 : 0x44de8);
    case 0x44db8:
        CPU.a[7] += 2;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x44dc0 : 0x44dcc);
    case 0x44dc0:
        set_destination(CPU.a[3], CPU.d[3]);
        return resume(38, 0x44dfc);
    case 0x44dcc:
        push_long(CPU.a[2]);
        return call(42, 0x23dd0, 0x44dd4);
    case 0x44dd4:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x44dda : 0x44dfc);
    case 0x44dda: case 0x44de8:
        push_word(CPU.d[3]);
        push_long(CPU.a[3]);
        return call(52, 0x47d18, pc + 10);
    case 0x44de4: case 0x44df2:
        CPU.a[7] += 6;
        return resume(26, 0x44dfc);
    case 0x44df6:
        m68k_write16(CPU.a[3] + MOVE_TARGET, 0);
        flags_logic16(0);
        return resume(16, 0x44dfc);
    case 0x44dfc:
        result(0);
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

/* $047D18. An unchanged request keeps its route. For a new tile
 * prefer another unit, then a building. Linking a building to the
 * moving unit is a separate operation from assigning the target. */
static uint32_t assign_destination(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x47d18:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        word(3, m68k_read16(CPU.a[7] + 28));
        result(CPU.a[2]);
        return resume(102, CPU.z ? 0x47e14 : 0x47d2c);
    case 0x47d2c:
        slot_word(CPU.d[3]);
        return call(36, 0x2e2fa, 0x47d34);
    case 0x47d34:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x47d38 : 0x47d3c);
    case 0x47d38: case 0x47d42:
        return resume(10, 0x47e14);
    case 0x47d3c:
        cmp16(CPU.d[3], m68k_read16(CPU.a[2] + MOVE_TARGET));
        return resume(22, CPU.z ? 0x47d42 : 0x47d46);
    case 0x47d46:
        compare_kind(CPU.d[3], 3);
        return resume(84, CPU.z ? 0x47d5e : 0x47d9e);
    case 0x47d5e:
        slot_word(CPU.d[3]);
        return call(36, 0x2e3b2, 0x47d66);
    case 0x47d66:
        word(4, CPU.d[0]);
        slot_word(CPU.d[4]);
        return call(40, 0x1a934, 0x47d70);
    case 0x47d70: case 0x47d88: case 0x47da6:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        if (pc == 0x47d70) return resume(18, CPU.z ? 0x47d80 : 0x47d76);
        if (pc == 0x47d88) return resume(18, CPU.z ? 0x47d9e : 0x47d8e);
        return resume(18, CPU.z ? 0x47e0a : 0x47dac);
    case 0x47d76:
        cmp32(CPU.a[3], CPU.a[2]);
        return resume(16, CPU.z ? 0x47d9e : 0x47d7a);
    case 0x47d7a: case 0x47d8e:
        slot_word(pc == 0x47d7a ? 1 : 2);
        return resume(pc == 0x47d7a ? 22 : 12, 0x47d92);
    case 0x47d80:
        slot_word(CPU.d[4]);
        return call(36, 0x1a96e, 0x47d88);
    case 0x47d92:
        push_word(m68k_read16(CPU.a[3] + OBJECT_ID));
        return call(42, 0x2e17c, 0x47d9a);
    case 0x47d9a:
        CPU.a[7] += 2;
        move_word(3, CPU.d[0]);
        return resume(20, 0x47d9e);
    case 0x47d9e:
        slot_word(CPU.d[3]);
        return call(36, 0x2e1d0, 0x47da6);
    case 0x47dac:
        byte(0, m68k_read8(CPU.a[3] + HOUSE));
        cmp8(CPU.d[0], m68k_read8(CPU.a[2] + HOUSE));
        return resume(34, CPU.z ? 0x47db6 : 0x47dc8);
    case 0x47db6:
        slot_long(CPU.a[3]);
        push_long(CPU.a[2]);
        return call(54, 0x556a, 0x47dc0);
    case 0x47dc0:
        CPU.a[7] += 4;
        cmp16(CPU.d[0], 1);
        return resume(38, CPU.z ? 0x47de2 : 0x47dc8);
    case 0x47dc8:
        CPU.a[0] = type_record(CPU.a[2]);
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        return resume(98, CPU.z ? 0x47de2 : 0x47e0a);
    case 0x47de2:
        slot_word(2);
        push_word(m68k_read16(CPU.a[3] + OBJECT_ID));
        return call(54, 0x2e17c, 0x47dee);
    case 0x47dee:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_word(1);
        push_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        return call(80, 0x2e17c, 0x47dfe);
    case 0x47dfe:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        return call(54, 0x23ccc, 0x47e08);
    case 0x47e08:
        CPU.a[7] += 2;
        return resume(16, 0x47e0a);
    case 0x47e0a:
        set_destination(CPU.a[2], CPU.d[3]);
        return resume(28, 0x47e14);
    case 0x47e14:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* $00556A. Return 0 for rejected, 1 for available or 2 for a
 * destination already assigned. Friendly buildings use the accepted
 * unit mask. A nonzero byte at +5F substitutes house 2. */
static uint32_t building_entry(void) {
    uint32_t unit = CPU.a[2], building = CPU.a[3];
    switch (m68k_cur_block) {
    case 0x556a:
        save(CPU.a[6]);
        save(CPU.a[5]);
        save(building);
        save(unit);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        result(m68k_read32(CPU.a[7] + 32));
        return resume(102, CPU.z ? 0x561c : 0x5578);
    case 0x5578:
        CPU.a[2] = CPU.d[0];
        result(m68k_read32(CPU.a[7] + 36));
        return resume(30, CPU.z ? 0x561c : 0x5582);
    case 0x5582: {
        CPU.a[3] = CPU.d[0];
        CPU.a[6] = m68k_read32(BUILDING_TYPES + 4 * m68k_read8(CPU.a[3] + OBJECT_TYPE));
        uint16_t index = lsl16(m68k_read8(unit + OBJECT_TYPE), 2);
        CPU.a[5] = m68k_read32(UNIT_TYPES + index);
        word(3, m68k_read16(unit + OBJECT_ID) | UNIT_TAG);
        word(4, m68k_read16(CPU.a[3] + OBJECT_ID) | BUILDING_TAG);
        CPU.d[0] = 2;
        flags_logic8(m68k_read8(unit + 0x5f));
        return resume(218, CPU.z ? 0x55bc : 0x55c0);
    }
    case 0x55bc:
        byte(0, m68k_read8(unit + HOUSE));
        flags_logic8(CPU.d[0]);
        return resume(12, 0x55c0);
    case 0x55c0:
        cmp8(CPU.d[0], m68k_read8(building + HOUSE));
        return resume(22, CPU.z ? 0x55f8 : 0x55c6);
    case 0x55c6:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(30, CPU.z ? 0x55ce : 0x55d6);
    case 0x55ce:
        CPU.d[0] = 2;
        cmp16(CPU.d[4], m68k_read16(unit + MOVE_TARGET));
        return resume(30, CPU.z ? 0x561c : 0x55d6);
    case 0x55d6:
        flags_logic16(m68k_read16(CPU.a[5] + MOVEMENT_CLASS));
        return resume(22, CPU.z ? 0x55dc : 0x561a);
    case 0x55dc:
        move_word(0, m68k_read16(CPU.a[6] + TYPE_FLAGS));
        CPU.z = !(CPU.d[0] & 0x80);
        return resume(30, CPU.z ? 0x561a : 0x55e6);
    case 0x55e6:
        word(1, m68k_read16(building + OBJECT_ID) | BUILDING_TAG);
        CPU.d[0] = 1;
        cmp16(CPU.d[1], m68k_read16(unit + MOVE_TARGET));
        return resume(50, CPU.z ? 0x55f4 : 0x561c);
    case 0x55f4:
        result(2);
        return resume(18, 0x561c);
    case 0x55f8:
        CPU.d[1] = m68k_read8(unit + OBJECT_TYPE);
        result(lsl32(1, CPU.d[1] & 63) & m68k_read32(CPU.a[6] + ACCEPTED_UNITS));
        return resume(74, CPU.z ? 0x561a : 0x5608);
    case 0x5608:
        CPU.d[0] = 2;
        cmp16(CPU.d[3], m68k_read16(building + OBJECT_LINK));
        return resume(30, CPU.z ? 0x561c : 0x5610);
    case 0x5610:
        CPU.d[0] = 1;
        cmp8(m68k_read8(building + LINKED_UNIT), 0xff);
        return resume(38, CPU.z ? 0x561c : 0x561a);
    case 0x561a:
        result(0);
        return resume(8, 0x561c);
    case 0x561c:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[5] = restore();
        CPU.a[6] = restore();
        return return_to_caller(92);
    default: abort();
    }
}

native_fn destination_lookup(uint32_t pc) {
    if (pc >= 0x44d7e && pc <= 0x44dfc) return script_destination;
    if (pc >= 0x47d18 && pc <= 0x47e14) return assign_destination;
    if (pc >= 0x556a && pc <= 0x561c) return building_entry;
    return NULL;
}
