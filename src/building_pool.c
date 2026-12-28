/* $00B906. Reserve records 70..72 for wall and slab placement.
 * The remaining 70 records may be requested by number or searched
 * in order. Freeing and active-list compaction live in building_remove. */
#include "unit_internal.h"

enum { COUNT = 0xffd318, LIST = 0xffd31c, BASE = 0xffd4b4, SIZE = 98 };

static uint32_t allocate(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0xb906:
        save(CPU.a[3]);
        save(b);
        save(CPU.d[3]);
        word(3, m68k_read16(CPU.a[7] + 16));
        CPU.a[2] = 0;
        flags_logic32(m68k_read32(BASE));
        return resume(86, CPU.z ? 0xba4a : 0xb91a);
    case 0xb91a:
        move_word(0, m68k_read16(CPU.a[7] + 18));
        return resume(22, CPU.z ? 0xb92e : 0xb920);
    case 0xb920:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0xb94c : 0xb926);
    case 0xb926:
        cmp16(CPU.d[0], 14);
        return resume(22, CPU.z ? 0xb968 : 0xb92c);
    case 0xb92c:
        return resume(10, 0xb984);
    case 0xb92e: case 0xb94c: case 0xb968:
        CPU.d[3] = pc == 0xb92e ? 72 : pc == 0xb94c ? 71 : 70;
        CPU.d[2] = 34 * CPU.d[3];
        CPU.d[0] = add32(64 * CPU.d[3], CPU.d[2]);
        CPU.a[2] = m68k_read32(BASE) + CPU.d[0];
        return resume(106, 0xb9de);
    case 0xb984:
        cmp16(CPU.d[3], 0xffff);
        return resume(22, CPU.z ? 0xb98a : 0xb9c0);
    case 0xb98a:
        CPU.d[3] = 0;
        CPU.a[3] = BUILDING_TABLE;
        CPU.a[1] = 70;
        CPU.d[1] = 0;
        flags_logic32(0);
        return resume(44, 0xb998);
    case 0xb998:
        CPU.a[0] = m68k_read32(CPU.a[3] + lsl32(sx16(CPU.d[3]), 2));
        test_word_bit(CPU.a[0] + OBJECT_FLAGS, 1u << (CPU.d[1] & 31));
        return resume(78, CPU.z ? 0xb9ac : 0xb9b8);
    case 0xb9ac:
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[2] = m68k_read32(CPU.a[3] + CPU.d[0]);
        return resume(52, 0xb9de);
    case 0xb9b8:
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], CPU.a[1]);
        return resume(22, cond_ge() ? 0xb9de : 0xb9be);
    case 0xb9be:
        return resume(10, 0xb998);
    case 0xb9c0:
        CPU.a[2] = m68k_read32(BUILDING_TABLE + lsl32(sx16(CPU.d[3]), 2));
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 1);
        return resume(100, CPU.z ? 0xb9de : 0xb9dc);
    case 0xb9dc:
        CPU.a[2] = 0;
        return resume(8, 0xb9de);
    case 0xb9de:
        result(b);
        return resume(14, CPU.z ? 0xba4a : 0xb9e2);
    case 0xb9e2:
        push_long(SIZE);
        CPU.d[0] = 0;
        push_long(0);
        push_long(b);
        return call(86, 0x49cd4, 0xb9f2);
    case 0xb9f2:
        CPU.a[7] += 12;
        m68k_write16(b, CPU.d[3]);
        m68k_write8(b + OBJECT_TYPE, m68k_read8(CPU.a[7] + 19));
        m68k_write16(b + OBJECT_FLAGS, 3);
        m68k_write16(b + OBJECT_FLAGS2, 0);
        m68k_write16(b + 20, 0);
        m68k_write8(b + LINKED_UNIT, 255);
        m68k_write8(b + 15, 255);
        cmp8(m68k_read8(b + OBJECT_TYPE), 15);
        return resume(154, CPU.z ? 0xba2c : 0xba24);
    case 0xba24:
        cmp8(m68k_read8(b + OBJECT_TYPE), 16);
        return resume(30, CPU.z ? 0xba2c : 0xba32);
    case 0xba2c:
        m68k_write8(b + 15, 127);
        flags_logic8(127);
        return resume(16, 0xba32);
    case 0xba32: {
        uint16_t length = m68k_read16(COUNT);
        m68k_write16(COUNT, add16(length, 1));
        CPU.a[0] = LIST;
        word(0, lsl16(length, 2));
        m68k_write32(LIST + sx16(CPU.d[0]), b);
        flags_logic32(b);
        return resume(88, 0xba4a);
    }
    case 0xba4a:
        CPU.a[0] = b;
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(56);
    default: abort();
    }
}

/* $01086C reveals the area around the center only for the player. */
static uint32_t reveal(void) {
    uint32_t building = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x1086c:
        save(building);
        CPU.a[2] = m68k_read32(CPU.a[7] + 8);
        result(CPU.a[2]);
        return resume(44, CPU.z ? 0x108ca : 0x10876);
    case 0x10876:
        word(0, sx8(m68k_read8(building + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x10884 : 0x108ca);
    case 0x10884:
        CPU.a[1] = building_type(building);
        word(0, lsl16(m68k_read16(CPU.a[1] + FOOTPRINT), 2));
        CPU.d[1] = add32(m68k_read32(building + POSITION),
                         m68k_read32(0x6b930 + sx16(CPU.d[0])));
        CPU.a[0] = building_type(building);
        push_word(m68k_read16(CPU.a[0] + SIGHT_RADIUS));
        push_long(CPU.d[1]);
        return call(280, 0x19ffe, 0x108c8);
    case 0x108c8:
        CPU.a[7] += 6;
        return resume(16, 0x108ca);
    case 0x108ca:
        CPU.a[2] = restore();
        return return_to_caller(28);
    default: abort();
    }
}

/* $0103A6. Release the pending product and refund its cost. If
 * the upgrade flag is also set, the second refund sees a zeroed
 * amount. The cartridge updates the stacked address in place. */
static uint32_t cancel(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x103a6:
        save(b);
        CPU.a[7] -= 8;
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        result(CPU.a[2]);
        return resume(60, CPU.z ? 0x103b2 : 0x103b6);
    case 0x103b2:
        return resume(10, 0x10486);
    case 0x103b6:
        cmp8(m68k_read8(b + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x10430 : 0x103be);
    case 0x103be:
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(30, CPU.z ? 0x103c6 : 0x103de);
    case 0x103c6: case 0x103de:
        word(0, sx8(m68k_read8(b + LINKED_UNIT)));
        slot_word(CPU.d[0]);
        return call(52, pc == 0x103c6 ? 0xbafe : 0x43656, pc + 14);
    case 0x103d4: case 0x103ec:
        slot_long(CPU.a[0]);
        return call(40, pc == 0x103d4 ? 0xba52 : 0x434fc, pc + 8);
    case 0x103dc:
        return resume(10, 0x103f4);
    case 0x103f4: case 0x10456:
        if (pc == 0x103f4) {
            m68k_write8(b + OBJECT_FLAGS, m68k_read8(b + OBJECT_FLAGS) & ~64);
            m68k_write16(b + 0x56, 0);
            m68k_write8(b + LINKED_UNIT, 255);
        } else m68k_write8(b + 7, m68k_read8(b + 7) & ~2);
        push_long(b);
        word(0, sx8(m68k_read8(b + HOUSE)));
        push_word(CPU.d[0]);
        if (pc == 0x103f4) return call(122, 0x2291e, 0x10416);
        return call(90, 0x2291e, 0x1046c);
    case 0x10416: case 0x1046c: {
        CPU.a[7] += 2;
        CPU.a[1] = CPU.a[0];
        slot_long(add32(m68k_read32(CPU.a[7]), 0x5a));
        CPU.a[0] = restore();
        CPU.d[0] = m68k_read16(CPU.a[0]);
        uint32_t credits = CPU.a[1] + HOUSE_CREDITS;
        m68k_write32(credits, add32(m68k_read32(credits), CPU.d[0]));
        m68k_write16(b + 0x5a, 0);
        flags_logic16(0);
        return resume(116, pc == 0x10416 ? 0x10430 : 0x10486);
    }
    case 0x10430:
        test_word_bit(b + OBJECT_FLAGS2, 2);
        return resume(38, CPU.z ? 0x10486 : 0x1043c);
    case 0x1043c:
        m68k_write8(b + 0x55, 0);
        m68k_write8(b + 0x50, 0);
        cmp8(m68k_read8(b + OBJECT_TYPE), 8);
        return resume(62, CPU.z ? 0x10450 : 0x10456);
    case 0x10450:
        m68k_write16(b + 0x52, 1);
        flags_logic16(1);
        return resume(16, 0x10456);
    case 0x10486:
        CPU.a[7] += 8;
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

native_fn building_pool_lookup(uint32_t pc) {
    if (pc >= 0x103a6 && pc <= 0x10486) return cancel;
    if (pc >= 0xb906 && pc <= 0xba4a) return allocate;
    if (pc >= 0x1086c && pc <= 0x108ca) return reveal;
    return NULL;
}
