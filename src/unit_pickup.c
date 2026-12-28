/* UNIT[34]. A2 is the carrier. A building pickup removes the first
 * occupant and may give the carrier a new destination. A map pickup
 * first needs a suitable receiving building for the proposed cargo. */
#include "unit_internal.h"

static uint32_t start_pickup(void) {
    switch (m68k_cur_block) {
    case 0x43fe0:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CURRENT_UNIT);
        cmp8(m68k_read8(CPU.a[2] + LINKED_UNIT), 0xff);
        return resume(126, CPU.z ? 0x43ff6 : 0x4434e);
    case 0x43ff6:
        compare_kind(m68k_read16(CPU.a[2] + MOVE_TARGET), 1);
        return resume(92, CPU.z ? 0x44164 : 0x44012);
    case 0x44012:
        cmp32(CPU.d[0], 2);
        return resume(32, CPU.z ? 0x4401e : 0x4401a);
    case 0x4401a:
        return resume(10, 0x4434e);
    case 0x4434e:
        result(0);
        CPU.a[7] += 4;
        return resume(24, 0x44352);
    case 0x44352:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* A3 is the building, A4 is its first occupant. If the occupant has
 * no saved destination, a non-player harvester may need a spice tile. */
static uint32_t pickup_from_building(void) {
    uint32_t pc = m68k_cur_block, carrier = CPU.a[2], building = CPU.a[3], cargo = CPU.a[4];
    switch (pc) {
    case 0x4401e:
        slot_word(m68k_read16(carrier + MOVE_TARGET));
        return call(44, 0x2e1d0, 0x44028);
    case 0x44028:
        CPU.a[3] = CPU.a[0];
        cmp16(m68k_read16(CPU.a[3] + BUILDING_STATE), 2);
        return resume(34, CPU.z ? 0x44034 : 0x4414e);
    case 0x44034:
        m68k_write8(carrier + OBJECT_FLAGS, m68k_read8(carrier + OBJECT_FLAGS) | 1);
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(76, 0x23e04, 0x44046);
    case 0x44046:
        m68k_write16(carrier + MOVE_TARGET, 0);
        word(0, sx8(m68k_read8(building + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(68, 0x43656, 0x4405a);
    case 0x4405a:
        CPU.a[4] = CPU.a[0];
        word(0, m68k_read16(CPU.a[4] + OBJECT_ID));
        m68k_write8(carrier + LINKED_UNIT, CPU.d[0]);
        m68k_write8(building + LINKED_UNIT, m68k_read8(CPU.a[4] + LINKED_UNIT));
        m68k_write8(CPU.a[4] + LINKED_UNIT, 0xff);
        slot_word(m68k_read16(CPU.a[4] + 0x10));
        return call(104, 0x4362, 0x44078);
    case 0x44078:
        cmp8(m68k_read8(building + LINKED_UNIT), 0xff);
        return resume(30, CPU.z ? 0x44080 : 0x4408e);
    case 0x44080:
        slot_word(0);
        push_long(building);
        return call(54, 0xfa0e, 0x4408c);
    case 0x4408c:
        CPU.a[7] += 4;
        return resume(16, 0x4408e);
    case 0x4408e:
        flags_logic32(m68k_read32(cargo + 0x60));
        return resume(26, CPU.z ? 0x440c6 : 0x44094);
    case 0x44094:
        slot_word(3);
        CPU.d[0] = position_tile(m68k_read32(cargo + 0x60));
        push_word(CPU.d[0]);
        return call(174, 0x2e17c, 0x440be);
    case 0x440be: case 0x4412c:
        CPU.a[7] += 2;
        m68k_write16(carrier + MOVE_TARGET, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(38, 0x4413a);
    case 0x440c6:
        cmp8(m68k_read8(cargo + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x440ce : 0x4413a);
    case 0x440ce:
        word(0, sx8(m68k_read8(cargo + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x4413a : 0x440dc);
    case 0x440dc:
        m68k_write16(carrier + MOVE_TARGET, 0);
        test_word_bit(carrier + OBJECT_FLAGS2, 32);
        return resume(54, CPU.z ? 0x440ee : 0x4413a);
    case 0x440ee:
        slot_word(m68k_read16(carrier + OBJECT_ID));
        push_word(32);
        CPU.d[0] = position_tile(m68k_read32(carrier + POSITION));
        push_word(CPU.d[0]);
        return call(188, 0x1a146, 0x4411a);
    case 0x4411a:
        CPU.a[7] += 4;
        move_word(3, CPU.d[0]);
        return resume(30, CPU.z ? 0x44134 : 0x44120);
    case 0x44120:
        slot_word(3);
        push_word(CPU.d[3]);
        return call(50, 0x2e17c, 0x4412c);
    case 0x44134: {
        uint32_t addr = carrier + OBJECT_FLAGS2 + 1;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 32);
        m68k_write8(addr, flags | 32);
        return resume(20, 0x4413a);
    }
    case 0x4413a:
        slot_long(carrier);
        push_word(2);
        return call(54, 0x19b48, 0x44146);
    case 0x44146:
        CPU.a[7] += 6;
        result(1);
        return resume(34, 0x44352);
    case 0x4414e:
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(56, 0x23e04, 0x4415a);
    case 0x4415a:
        m68k_write16(carrier + MOVE_TARGET, 0);
        flags_logic16(0);
        return resume(26, 0x4434e);
    default: abort();
    }
}

/* A5 is the proposed cargo. A harvester takes the first free type 12
 * building. The other scan keeps the nearest free type 13 building.
 * Both scans use zero as the initial distance, but only the second
 * updates D4 and advances past a matching building. */
static uint32_t find_receiver(void) {
    uint32_t pc = m68k_cur_block, building = CPU.a[3], cargo = CPU.a[5];
    switch (pc) {
    case 0x44164:
        slot_word(m68k_read16(CPU.a[2] + MOVE_TARGET));
        return call(44, 0x2e38c, 0x4416e);
    case 0x4416e:
        CPU.a[5] = CPU.a[0];
        cmp32(CPU.a[5], m68k_read32(SELECTED_UNIT));
        return resume(36, CPU.z ? 0x44178 : 0x44196);
    case 0x44178:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(56, 0x4c58, 0x44186);
    case 0x44186:
        slot_word(0xffff);
        push_word(0);
        return call(54, 0x4b34, 0x44194);
    case 0x44194:
        CPU.a[7] += 2;
        return resume(16, 0x44196);
    case 0x44196:
        test_word_bit(cargo + OBJECT_FLAGS, 2);
        return resume(38, CPU.z ? 0x441a2 : 0x441aa);
    case 0x441a2:
        result(0);
        CPU.a[7] += 4;
        return resume(34, 0x44352);
    case 0x441aa:
        CPU.a[4] = CPU.d[4] = 0;
        slot_word(m68k_read16(PLAYER_HOUSE));
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        push_word(CPU.d[0]);
        return call(90, 0x23720, 0x441c2);
    case 0x441c2:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x441cc : 0x441c8);
    case 0x441c8: case 0x441cc:
        result(pc == 0x441cc);
        return resume(pc == 0x441cc ? 8 : 18, 0x441ce);
    case 0x441ce:
        slot_word(CPU.d[0]);
        return call(36, 0x20654, 0x441d6);
    case 0x441d6:
        CPU.a[3] = CPU.a[0];
        cmp8(m68k_read8(cargo + OBJECT_TYPE), HARVESTER);
        return resume(34, CPU.z ? 0x441e2 : 0x4426e);
    case 0x441e2:
        flags_logic16(m68k_read16(cargo + ATTACK_TARGET));
        return resume(22, CPU.z ? 0x4422e : 0x441e8);
    case 0x441e8:
        slot_word(m68k_read16(cargo + ATTACK_TARGET));
        return call(44, 0x4362, 0x441f2);
    case 0x441f2:
        return resume(10, 0x4422e);
    case 0x441f4: case 0x44234:
        cmp8(m68k_read8(building + OBJECT_TYPE), pc == 0x441f4 ? 12 : 13);
        return resume(30, pc + (CPU.z ? 8 : 50));
    case 0x441fc: case 0x4423c:
        flags_logic16(m68k_read16(building + BUILDING_STATE));
        return resume(22, pc + (CPU.z ? 6 : 42));
    case 0x44202: case 0x44242:
        flags_logic16(m68k_read16(building + OBJECT_LINK));
        return resume(22, pc + (CPU.z ? 6 : 36));
    case 0x44208: case 0x44248:
        slot_long(m68k_read32(CPU.a[2] + POSITION));
        push_long(m68k_read32(building + POSITION));
        return call(78, 0x115c2, pc + 14);
    case 0x44216: case 0x44256:
        CPU.a[7] += 4;
        word(3, CPU.d[0]);
        flags_logic16(CPU.d[4]);
        return resume(34, pc + (CPU.z ? 12 : 8));
    case 0x4421e: case 0x4425e:
        cmp16(CPU.d[3], CPU.d[4]);
        if (pc == 0x4421e) return resume(14, cond_ge() ? 0x44272 : 0x44222);
        return resume(14, cond_ge() ? 0x44266 : 0x44262);
    case 0x44222:
        CPU.a[4] = building;
        return resume(14, 0x44272);
    case 0x44262:
        move_word(4, CPU.d[3]);
        CPU.a[4] = building;
        return resume(8, 0x44266);
    case 0x44226: case 0x44266:
        return call(28, 0x20664, pc + 6);
    case 0x4422c: case 0x4426c:
        CPU.a[3] = CPU.a[0];
        return resume(4, pc + 2);
    case 0x4422e:
        result(building);
        return resume(14, CPU.z ? 0x44272 : 0x44232);
    case 0x44232:
        return resume(10, 0x441f4);
    case 0x4426e:
        result(building);
        return resume(14, CPU.z ? 0x44272 : 0x44234);
    default: abort();
    }
}
/* For map pickup the success path also returns zero. The cargo byte
 * and the carrier's new building link record the outcome. */
static uint32_t load_cargo(void) {
    uint32_t carrier = CPU.a[2], cargo = CPU.a[5];
    switch (m68k_cur_block) {
    case 0x44272:
        result(CPU.a[4]);
        return resume(14, CPU.z ? 0x4434e : 0x44278);
    case 0x44278:
        cmp32(cargo, m68k_read32(SELECTED_UNIT));
        return resume(32, CPU.z ? 0x44280 : 0x4428e);
    case 0x44280:
        return call(28, 0x4c58, 0x44286);
    case 0x44286:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return resume(28, 0x4428e);
    case 0x4428e:
        word(0, m68k_read16(cargo + OBJECT_ID));
        m68k_write8(carrier + LINKED_UNIT, CPU.d[0]);
        m68k_write8(carrier + OBJECT_FLAGS, m68k_read8(carrier + OBJECT_FLAGS) | 1);
        slot_long(cargo);
        push_word(0);
        return call(94, 0x19b48, 0x442a6);
    case 0x442a6:
        CPU.a[7] += 2;
        slot_long(cargo);
        return call(56, 0x4869c, 0x442b0);
    case 0x442b0:
        slot_word(2);
        push_word(m68k_read16(CPU.a[4] + OBJECT_ID));
        return call(54, 0x2e17c, 0x442bc);
    case 0x442bc:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        push_word(1);
        push_word(m68k_read16(carrier + OBJECT_ID));
        return call(80, 0x2e17c, 0x442cc);
    case 0x442cc:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        return call(54, 0x23ccc, 0x442d6);
    case 0x442d6:
        CPU.a[7] += 2;
        slot_long(m68k_read32(SCRIPT_OBJECT));
        return call(72, 0x23df2, 0x442e4);
    case 0x442e4:
        m68k_write16(carrier + MOVE_TARGET, CPU.d[0]);
        slot_long(carrier);
        push_word(2);
        return call(66, 0x19b48, 0x442f4);
    case 0x442f4:
        CPU.a[7] += 2;
        cmp8(m68k_read8(cargo + OBJECT_TYPE), HARVESTER);
        return resume(46, CPU.z ? 0x442fe : 0x44344);
    case 0x442fe:
        slot_word(m68k_read16(cargo + OBJECT_ID));
        push_word(4);
        CPU.d[0] = position_tile(m68k_read32(cargo + POSITION));
        push_word(CPU.d[0]);
        return call(188, 0x1a146, 0x4432a);
    case 0x4432a:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x44330 : 0x4433a);
    case 0x44330:
        result(0);
        m68k_write32(cargo + 0x64, 0);
        m68k_write32(cargo + 0x60, 0);
        return resume(40, 0x4433a);
    case 0x4433a:
        slot_word(m68k_read16(carrier + ATTACK_TARGET));
        return call(44, 0x4362, 0x44344);
    case 0x44344:
        slot_word(m68k_read16(cargo + 0x10));
        return call(44, 0x4362, 0x4434e);
    default: abort();
    }
}

/* $04869C. Remove the unit from the map while keeping its pool slot.
 * The script is reset before the service which clears other references. */
static uint32_t hide_unit(void) {
    uint32_t unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x4869c:
        push_long(unit);
        CPU.a[2] = m68k_read32(CPU.a[7] + 8);
        result(CPU.a[2]);
        return resume(44, CPU.z ? 0x486a6 : 0x486a8);
    case 0x486a6:
        return resume(10, 0x48706);
    case 0x486a8:
        m68k_write8(unit + 5, m68k_read8(unit + 5) | 64);
        push_long(unit);
        push_word(0);
        return call(76, 0x19b48, 0x486ba);
    case 0x486ba: {
        CPU.a[7] += 6;
        uint8_t flags = m68k_read8(unit + 5);
        CPU.z = !(flags & 64);
        m68k_write8(unit + 5, flags & ~64);
        save(0xffc1b0);
        save(unit + 0x16);
        return call(118, 0x16e78, 0x486d2);
    }
    case 0x486d2:
        CPU.a[7] += 8;
        push_long(unit);
        return call(58, 0x4900e, 0x486dc);
    case 0x486dc:
        CPU.a[7] += 4;
        m68k_write8(unit + 5, m68k_read8(unit + 5) | 4);
        push_word(m68k_read16(PLAYER_HOUSE));
        push_long(unit);
        return call(100, 0x2344c, 0x486f2);
    case 0x486f2:
        CPU.a[7] += 6;
        push_word(m68k_read16(unit + 0x10));
        return call(62, 0x4362, 0x486fe);
    case 0x486fe:
        CPU.a[7] += 2;
        result(UINT32_MAX);
        m68k_write32(unit + POSITION, CPU.d[0]);
        return resume(40, 0x48706);
    case 0x48706:
        CPU.a[2] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

native_fn pickup_lookup(uint32_t pc) {
    if (pc >= 0x4869c && pc <= 0x48706) return hide_unit;
    if (pc < 0x43fe0 || pc > 0x44352) return NULL;
    if (pc < 0x4401e || pc >= 0x4434e) return start_pickup;
    if (pc < 0x44164) return pickup_from_building;
    return pc < 0x44272 ? find_receiver : load_cargo;
}
