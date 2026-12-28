/* Delivery chains. A building and a carrier both store the first
 * unit's byte index at +03. Moving the front unit to the map makes
 * its successor the new head. */
#include "unit_internal.h"

static void detach_first(uint32_t owner, uint32_t first) {
    m68k_write8(owner + LINKED_UNIT, m68k_read8(first + LINKED_UNIT));
    m68k_write8(first + LINKED_UNIT, 0xff);
}

/* BUILD[3]. Request a carrier when the building is ready. A player's
 * harvester with no +60 position can instead take an available exit. */
static uint32_t call_carrier(void) {
    switch (m68k_cur_block) {
    case 0xc6c0:
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 20);
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        cmp16(m68k_read16(CPU.a[0] + BUILDING_STATE), 2);
        return resume(118, CPU.z ? 0xc6da : 0xc7c2);
    case 0xc6da:
        CPU.a[0] = m68k_read32(SCRIPT_OBJECT);
        cmp8(m68k_read8(CPU.a[0] + LINKED_UNIT), 0xff);
        return resume(50, CPU.z ? 0xc7c2 : 0xc6ea);
    case 0xc6ea:
        word(3, unit_argument(CPU.a[2]));
        slot_word(0);
        push_long(m68k_read32(CURRENT_BUILDING));
        return call(104, 0x108ce, 0xc706);
    case 0xc706:
        CPU.a[7] += 4;
        word(4, CPU.d[0]);
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(76, 0x48eb4, 0xc716);
    case 0xc716:
        CPU.a[2] = CPU.a[0];
        CPU.a[0] = m68k_read32(CURRENT_BUILDING);
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(66, CPU.z ? 0xc72c : 0xc744);
    case 0xc72c:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0xc744 : 0xc730);
    case 0xc730:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0xc738 : 0xc744);
    case 0xc738:
        flags_logic32(m68k_read32(CPU.a[2] + 0x60));
        return resume(26, CPU.z ? 0xc73e : 0xc744);
    case 0xc73e:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0xc744 : 0xc742);
    case 0xc742:
        return resume(10, 0xc7c2);
    case 0xc744:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0xc748 : 0xc74c);
    case 0xc748: case 0xc74c:
        result(m68k_cur_block == 0xc748);
        return resume(CPU.z ? 8 : 18, 0xc74e);
    case 0xc74e:
        slot_word(CPU.d[0]);
        push_word(2);
        CPU.a[0] = m68k_read32(SCRIPT_OBJECT);
        push_word(m68k_read16(CPU.a[0] + OBJECT_ID));
        return call(84, 0x2e17c, 0xc762);
    case 0xc762:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        CPU.a[0] = m68k_read32(SCRIPT_OBJECT);
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        push_word(CPU.d[0]);
        push_word(CPU.d[3]);
        return call(110, 0x4875a, 0xc77c);
    case 0xc77c:
        CPU.a[7] += 6;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0xc7c2 : 0xc784);
    case 0xc784:
        slot_word(1);
        push_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        return call(54, 0x2e17c, 0xc790);
    case 0xc790:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        slot_word(CPU.d[3]);
        push_long(m68k_read32(SCRIPT_OBJECT));
        return call(86, 0x23d70, 0xc7a2);
    case 0xc7a2: {
        CPU.a[7] += 4;
        CPU.a[2] = m68k_read32(CURRENT_BUILDING);
        uint32_t flags = CPU.a[2] + OBJECT_FLAGS2;
        m68k_write16(flags, m68k_read16(flags) & 0x1fff);
        cmp32(CPU.a[2], m68k_read32(0xffc578));
        return resume(88, CPU.z ? 0xc7b8 : 0xc7be);
    }
    case 0xc7b8: {
        uint32_t addr = CPU.a[2] + OBJECT_FLAGS2;
        uint16_t flags = m68k_read16(addr) | 0x8000;
        m68k_write16(addr, flags);
        flags_logic16(flags);
        return resume(20, 0xc7be);
    }
    case 0xc7be:
        move_word(0, CPU.d[3]);
        return resume(14, 0xc7c4);
    case 0xc7c2:
        result(0);
        return resume(8, 0xc7c4);
    case 0xc7c4:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* BUILD[7]. Try the building position first for class 4. Otherwise
 * find an exit cell, transfer visibility, place the unit and align
 * both headings to the nearest lower multiple of 32. */
static uint32_t leave_building(void) {
    uint32_t pc = m68k_cur_block, building = CPU.a[2], unit = CPU.a[3];
    switch (pc) {
    case 0xc818:
        save(unit);
        save(building);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CURRENT_BUILDING);
        cmp8(m68k_read8(CPU.a[2] + LINKED_UNIT), 0xff);
        return resume(102, CPU.z ? 0xca02 : 0xc82e);
    case 0xc82e:
        slot_long(building);
        return call(40, 0x48eb4, 0xc836);
    case 0xc836:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0xc83c : 0xc858);
    case 0xc83c:
        m68k_write8(building + LINKED_UNIT, 0xff);
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(72, 0x23e04, 0xc84e);
    case 0xc84e: case 0xc8c8: case 0xc9aa: {
        uint16_t flags = m68k_read16(building + OBJECT_FLAGS2) & 0x9fff;
        m68k_write16(building + OBJECT_FLAGS2, flags);
        if (pc == 0xc84e) {
            flags_logic16(flags);
            return resume(30, 0xca02);
        }
        if (pc == 0xc8c8) {
            result(1);
            return resume(38, 0xca04);
        }
        word(0, sx8(m68k_read8(building + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(62, CPU.z ? 0xc9be : 0xc9f4);
    }
    case 0xc858:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0xc860 : 0xc86e);
    case 0xc860:
        cmp8(m68k_read8(building + OBJECT_TYPE), 13);
        return resume(30, CPU.z ? 0xc868 : 0xc86e);
    case 0xc868: {
        uint16_t target = m68k_read16(building + 0x4e);
        m68k_write16(unit + ATTACK_TARGET, target);
        flags_logic16(target);
        return resume(20, 0xc86e);
    }
    case 0xc86e:
        CPU.a[0] = type_record(unit);
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        return resume(98, CPU.z ? 0xc888 : 0xc8d4);
    case 0xc888:
        slot_long(m68k_read32(building + POSITION));
        push_long(unit);
        return call(66, 0x48534, 0xc894);
    case 0xc894:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xc8d4 : 0xc89a);
    case 0xc89a: case 0xc986:
        if (pc == 0xc89a) detach_first(building, unit);
        else CPU.a[7] += 8;
        cmp8(m68k_read8(building + LINKED_UNIT), 0xff);
        if (pc == 0xc89a) return resume(66, CPU.z ? 0xc8ae : 0xc8bc);
        return resume(46, CPU.z ? 0xc990 : 0xc99e);
    case 0xc8ae: case 0xc990:
        slot_word(0);
        push_long(building);
        return call(54, 0xfa0e, pc + 12);
    case 0xc8ba: case 0xc99c:
        CPU.a[7] += 4;
        return resume(16, pc + 2);
    case 0xc8bc: case 0xc99e:
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(56, 0x23e04, pc + 12);
    case 0xc8d4:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0xc8e0 : 0xc8dc);
    case 0xc8dc: case 0xc8e0:
        result(pc == 0xc8e0);
        return resume(pc == 0xc8e0 ? 8 : 18, 0xc8e2);
    case 0xc8e2:
        slot_word(CPU.d[0]);
        push_long(building);
        return call(50, 0x108ce, 0xc8ec);
    case 0xc8ec:
        CPU.a[7] += 4;
        move_word(3, CPU.d[0]);
        return resume(30, CPU.z ? 0xca02 : 0xc8f4);
    case 0xc8f4: {
        m68k_write8(unit + VISIBILITY, m68k_read8(unit + VISIBILITY) | m68k_read8(building + VISIBILITY));
        CPU.d[2] = 10;
        uint32_t y = (CPU.d[3] & 0xfc0) << 18;
        CPU.d[3] &= 63;
        CPU.d[0] = add32(y | (CPU.d[3] << 8), 0x00800080);
        slot_long(CPU.d[0]);
        push_long(unit);
        return call(254, 0x48534, 0xc934);
    }
    case 0xc934:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0xca02 : 0xc93c);
    case 0xc93c:
        detach_first(building, unit);
        slot_word(0);
        push_word(1);
        push_long(m68k_read32(unit + POSITION));
        push_long(m68k_read32(building + POSITION));
        return call(142, 0x115f4, 0xc95e);
    case 0xc95e:
        CPU.a[7] += 8;
        word(0, CPU.d[0] & 0xe0);
        push_word(CPU.d[0]);
        push_long(unit);
        return call(80, 0x47e1c, 0xc96e);
    case 0xc96e:
        CPU.a[7] += 8;
        slot_word(1);
        push_word(1);
        CPU.d[0] = m68k_read8(unit + BODY_DIRECTION);
        push_word(CPU.d[0]);
        push_long(unit);
        return call(110, 0x47e1c, 0xc986);
    case 0xc9be:
        cmp8(m68k_read8(building + OBJECT_TYPE), 13);
        return resume(30, CPU.z ? 0xc9f4 : 0xc9c6);
    case 0xc9c6:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0xc9ce : 0xc9de);
    case 0xc9ce: case 0xc9de:
        CPU.d[0] = add32(sx16(m68k_read16(PLAYER_HOUSE)), pc == 0xc9ce ? 68 : 30);
        return resume(pc == 0xc9ce ? 54 : 44, 0xc9ec);
    case 0xc9ec:
        slot_word(CPU.d[0]);
        return call(36, 0xa8de, 0xc9f4);
    case 0xc9f4:
        slot_word(m68k_read16(unit + 0x10));
        return call(44, 0x43d6, 0xc9fe);
    case 0xc9fe:
        result(1);
        return resume(18, 0xca04);
    case 0xca02:
        result(0);
        return resume(8, 0xca04);
    case 0xca04:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(68);
    default: abort();
    }
}
/* UNIT[20]. A building can accept the carried unit directly. For
 * ground delivery, place it at the carrier's tile centre and copy both
 * headings before advancing the chain. Failed placement keeps the cargo. */
static uint32_t unload(void) {
    uint32_t pc = m68k_cur_block, carrier = CPU.a[2], cargo = CPU.a[3];
    switch (pc) {
    case 0x43d80:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CURRENT_UNIT);
        cmp8(m68k_read8(CPU.a[2] + LINKED_UNIT), 0xff);
        return resume(118, CPU.z ? 0x43fd6 : 0x43d96);
    case 0x43d96:
        word(0, sx8(m68k_read8(carrier + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(52, 0x43656, 0x43da4);
    case 0x43da4:
        CPU.a[3] = CPU.a[0];
        compare_kind(m68k_read16(carrier + MOVE_TARGET), 1);
        return resume(96, CPU.z ? 0x43ed2 : 0x43dc2);
    case 0x43dc2:
        cmp32(CPU.d[0], 2);
        return resume(32, CPU.z ? 0x43dd8 : 0x43dca);
    case 0x43dca:
        cmp32(CPU.d[0], 3);
        return resume(32, CPU.z ? 0x43ee0 : 0x43dd4);
    case 0x43dd4:
        return resume(10, 0x43ee0);
    case 0x43dd8:
        slot_word(m68k_read16(carrier + MOVE_TARGET));
        return call(44, 0x2e1d0, 0x43de2);
    case 0x43de2:
        CPU.a[4] = CPU.a[0];
        CPU.a[5] = building_type(CPU.a[4]);
        cmp8(m68k_read8(CPU.a[4] + OBJECT_TYPE), 11);
        return resume(102, CPU.z ? 0x43dfe : 0x43e5c);
    case 0x43dfe: case 0x43e96: {
        bool direct = pc == 0x43dfe;
        if (direct) m68k_write8(CPU.a[4] + LINKED_UNIT, m68k_read8(carrier + LINKED_UNIT));
        else m68k_write16(carrier + MOVE_TARGET, 0);
        m68k_write8(carrier + LINKED_UNIT, 0xff);
        m68k_write8(carrier + OBJECT_FLAGS, m68k_read8(carrier + OBJECT_FLAGS) & ~1);
        m68k_write8(carrier + AMOUNT, 0);
        slot_long(carrier);
        push_word(2);
        return call(direct ? 128 : 124, 0x19b48, direct ? 0x43e22 : 0x43eba);
    }
    case 0x43e22:
        CPU.a[7] += 2;
        m68k_write8(carrier + OBJECT_FLAGS2, m68k_read8(carrier + OBJECT_FLAGS2) | 2);
        slot_long(m68k_read32(0xffc260));
        return call(92, 0x1220c, 0x43e36);
    case 0x43e36:
        slot_word(2);
        push_long(CPU.a[4]);
        return call(54, 0xfa0e, 0x43e42);
    case 0x43e42: case 0x43e88:
        CPU.a[7] += 4;
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(72, 0x23e04, pc + 14);
    case 0x43e50:
        m68k_write16(carrier + MOVE_TARGET, 0);
        result(1);
        return resume(34, 0x43fd8);
    case 0x43e5c:
        flags_logic16(m68k_read16(CPU.a[4] + BUILDING_STATE));
        return resume(22, CPU.z ? 0x43e76 : 0x43e62);
    case 0x43e62:
        test_word_bit(CPU.a[5] + TYPE_FLAGS, 16);
        return resume(38, CPU.z ? 0x43ec2 : 0x43e6e);
    case 0x43e6e:
        cmp16(m68k_read16(CPU.a[4] + BUILDING_STATE), 1);
        return resume(30, CPU.z ? 0x43e76 : 0x43ec2);
    case 0x43e76:
        cmp8(m68k_read8(CPU.a[4] + LINKED_UNIT), 0xff);
        return resume(30, CPU.z ? 0x43e7e : 0x43ec2);
    case 0x43e7e:
        slot_long(CPU.a[4]);
        push_long(cargo);
        return call(54, 0x48802, 0x43e88);
    case 0x43eba:
        CPU.a[7] += 6;
        result(1);
        return resume(34, 0x43fda);
    case 0x43ec2:
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(56, 0x23e04, 0x43ece);
    case 0x43ece:
        return resume(10, 0x43fd0);
    case 0x43ed2:
        result(0);
        m68k_write16(carrier + MOVE_TARGET, 0);
        m68k_write16(carrier + ATTACK_TARGET, 0);
        return resume(42, 0x43fd6);
    case 0x43ee0:
        CPU.d[3] = position_tile(m68k_read32(carrier + POSITION));
        slot_word(CPU.d[3]);
        return call(256, 0x5798, 0x43f1e);
    case 0x43f1e:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x43fd0 : 0x43f24);
    case 0x43f24:
        CPU.d[0] = add32(m68k_read32(carrier + POSITION) & 0xff00ff00, 0x00800080);
        slot_long(CPU.d[0]);
        push_long(cargo);
        return call(118, 0x48534, 0x43f3e);
    case 0x43f3e:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x43fd6 : 0x43f46);
    case 0x43f46:
        word(0, sx8(m68k_read8(cargo + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x43f54 : 0x43f5e);
    case 0x43f54:
        slot_word(24);
        return call(40, 0xa7d8, 0x43f5e);
    case 0x43f5e: case 0x43f76: {
        bool turret = pc == 0x43f76;
        if (turret) CPU.a[7] += 8;
        slot_word(turret);
        push_word(1);
        if (turret) CPU.d[0] = 0;
        word(0, m68k_read8(carrier + BODY_DIRECTION));
        push_word(CPU.d[0]);
        push_long(cargo);
        return call(turret ? 110 : 94, 0x47e1c, pc + 24);
    }
    case 0x43f8e:
        CPU.a[7] += 8;
        slot_word(0);
        push_long(cargo);
        return call(70, 0x47f44, 0x43f9c);
    case 0x43f9c:
        CPU.a[7] += 4;
        detach_first(carrier, cargo);
        cmp8(m68k_read8(carrier + LINKED_UNIT), 0xff);
        return resume(82, CPU.z ? 0x43fb2 : 0x43fca);
    case 0x43fb2:
        m68k_write8(carrier + OBJECT_FLAGS, m68k_read8(carrier + OBJECT_FLAGS) & ~1);
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(78, 0x23e04, 0x43fc4);
    case 0x43fc4: case 0x43fd0:
        m68k_write16(carrier + MOVE_TARGET, 0);
        flags_logic16(0);
        return resume(16, pc + 6);
    case 0x43fca:
        result(1);
        CPU.a[7] += 4;
        return resume(34, 0x43fda);
    case 0x43fd6:
        result(0);
        return resume(8, 0x43fd8);
    case 0x43fd8:
        CPU.a[7] += 4;
        return resume(16, 0x43fda);
    case 0x43fda:
        CPU.d[3] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* $0108CE. Look for an exit on the building's footprint perimeter.
 * The ROM advances the candidate twice when the next slot is nonzero.
 * For harvesters with a spice destination it keeps the closest exit,
 * otherwise it takes the first usable tile from the random start. */
static void choose_offset(void) {
    CPU.d[0] = add32(sx16(CPU.d[7]), sx16(CPU.d[7]));
    flags_logic16(m68k_read16(CPU.a[3] + CPU.d[0]));
}

static uint32_t building_exit(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7], building = CPU.a[2];
    switch (pc) {
    case 0x108ce:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(sp + 4);
        word(3, m68k_read16(sp + 8));
        result(CPU.a[2]);
        return resume(142, CPU.z ? 0x108e0 : 0x108e6);
    case 0x108e0: case 0x108ee:
        result(0);
        return resume(18, 0x10a90);
    case 0x108e6:
        cmp8(m68k_read8(building + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x108ee : 0x108f4);
    case 0x108f4: {
        uint32_t index = sx8(m68k_read8(building + LINKED_UNIT));
        CPU.d[0] = lsl32(index, 2);
        CPU.a[1] = m68k_read32(UNIT_TABLE + CPU.d[0]);
        word(4, sx8(m68k_read8(CPU.a[1] + OBJECT_TYPE)));
        uint32_t type = building_type(building);
        CPU.d[5] = position_tile(m68k_read32(building + POSITION));
        word(0, lsl16(m68k_read16(type + FOOTPRINT), 5));
        CPU.a[3] = 0x6b834 + sx16(CPU.d[0]);
        CPU.d[6] = 0;
        flags_logic16(CPU.d[3]);
        return resume(454, CPU.z ? 0x109a6 : 0x1096a);
    }
    case 0x1096a:
        cmp8(m68k_read8(building + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x109a4 : 0x10972);
    case 0x10972:
        CPU.a[0] = UNIT_TABLE;
        CPU.d[0] = lsl32(sx8(m68k_read8(building + LINKED_UNIT)), 2);
        CPU.a[2] = m68k_read32(UNIT_TABLE + CPU.d[0]);
        slot_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        push_word(32);
        push_word(CPU.d[5]);
        return call(138, 0x1a146, 0x10994);
    case 0x10994:
        CPU.a[7] += 4;
        move_word(6, CPU.d[0]);
        return resume(30, CPU.z ? 0x1099a : 0x1099c);
    case 0x1099a:
        return resume(10, 0x109a4);
    case 0x1099c: {
        uint32_t addr = CPU.a[2] + OBJECT_FLAGS2 + 1;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 32);
        m68k_write8(addr, flags & ~32);
        return resume(32, 0x109a6);
    }
    case 0x109a4:
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(8, 0x109a6);
    case 0x109a6:
        CPU.a[4] = CPU.a[5] = 0;
        return call(44, 0x4396, 0x109b0);
    case 0x109b0:
        word(0, CPU.d[0] & 15);
        word(7, CPU.d[0]);
        m68k_write16(sp + 6, 16);
        word(4, lsl16(CPU.d[4], 2));
        CPU.a[2] = UNIT_TYPES + sx16(CPU.d[4]);
        return resume(78, 0x109c8);
    case 0x109c8:
        choose_offset();
        return resume(40, CPU.z ? 0x10a5e : 0x109d6);
    case 0x109d6:
        CPU.d[0] = add32(sx16(CPU.d[7]), sx16(CPU.d[7]));
        word(4, add16(CPU.d[5], m68k_read16(CPU.a[3] + CPU.d[0])));
        slot_word(CPU.d[4]);
        return call(70, 0x57e6, 0x109ea);
    case 0x109ea:
        m68k_write16(sp + 4, CPU.d[0]);
        CPU.d[0] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        byte(0, m68k_read8(CPU.a[0] + CPU.d[0] + 2) & 0x30);
        flags_logic8(CPU.d[0]);
        return resume(92, CPU.z ? 0x10a04 : 0x10a5e);
    case 0x10a04:
        slot_word(CPU.d[4]);
        return call(36, 0x5798, 0x10a0c);
    case 0x10a0c:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x10a5e : 0x10a10);
    case 0x10a10:
        cmp16(m68k_read16(sp + 4), 11);
        return resume(30, CPU.z ? 0x10a5e : 0x10a18);
    case 0x10a18:
        cmp16(m68k_read16(sp + 4), 6);
        return resume(30, CPU.z ? 0x10a28 : 0x10a20);
    case 0x10a20:
        cmp16(m68k_read16(sp + 4), 7);
        return resume(30, CPU.z ? 0x10a28 : 0x10a30);
    case 0x10a28:
        CPU.a[0] = m68k_read32(CPU.a[2]);
        flags_logic16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS));
        return resume(34, CPU.z ? 0x10a30 : 0x10a5e);
    case 0x10a30:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x10a5a : 0x10a34);
    case 0x10a34:
        move_word(0, CPU.a[5]);
        return resume(14, CPU.z ? 0x10a48 : 0x10a38);
    case 0x10a38: case 0x10a48:
        if (pc == 0x10a48) CPU.a[4] = sx16(CPU.d[4]);
        slot_word(CPU.d[6]);
        push_word(CPU.d[4]);
        return pc == 0x10a38 ? call(46, 0x114ec, 0x10a42) : call(50, 0x114ec, 0x10a54);
    case 0x10a42:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], CPU.a[5]);
        return resume(30, cond_ge() ? 0x10a5e : 0x10a48);
    case 0x10a54:
        CPU.a[7] += 2;
        CPU.a[5] = sx16(CPU.d[0]);
        return resume(30, 0x10a5e);
    case 0x10a5a:
        CPU.a[4] = sx16(CPU.d[4]);
        return resume(14, 0x10a8e);
    case 0x10a5e:
        word(7, add16(CPU.d[7], 1));
        m68k_write16(sp + 6, sub16(m68k_read16(sp + 6), 1));
        cmp16(CPU.d[7], 15);
        return resume(46, cond_gt() ? 0x10a76 : 0x10a6a);
    case 0x10a6a:
        choose_offset();
        return resume(40, CPU.z ? 0x10a76 : 0x10a84);
    case 0x10a76:
        word(7, add16(sub16(0, CPU.d[7]), 16));
        m68k_write16(sp + 6, sub16(m68k_read16(sp + 6), CPU.d[7]));
        CPU.d[7] = 0;
        flags_logic32(0);
        return resume(46, 0x10a86);
    case 0x10a84:
        word(7, add16(CPU.d[7], 1));
        return resume(8, 0x10a86);
    case 0x10a86:
        flags_logic16(m68k_read16(sp + 6));
        return resume(22, cond_gt() ? 0x109c8 : 0x10a8e);
    case 0x10a8e:
        move_word(0, CPU.a[4]);
        return resume(4, 0x10a90);
    case 0x10a90:
        CPU.a[7] += 8;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(116);
    default: abort();
    }
}

native_fn delivery_lookup(uint32_t pc) {
    if (pc >= 0x108ce && pc <= 0x10a90) return building_exit;
    if (pc >= 0xc6c0 && pc <= 0xc7c4) return call_carrier;
    if (pc >= 0xc818 && pc <= 0xca04) return leave_building;
    if (pc >= 0x43d80 && pc <= 0x43fda) return unload;
    return NULL;
}
