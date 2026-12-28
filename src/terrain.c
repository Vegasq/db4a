/* $005624. Price a step before the pathfinder applies its own
 * destination rule. A5 holds the mover's type data, A3 the occupant.
 * An impassable cell costs 256. Accepting buildings yield -1 or -2. */
#include "unit_internal.h"

static uint32_t step_cost(void) {
    uint32_t pc = m68k_cur_block;
    uint32_t unit = CPU.a[2], occupant = CPU.a[3];
    switch (pc) {
    case 0x5624:
        save(CPU.a[5]);
        save(CPU.a[3]);
        save(CPU.a[2]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        result(m68k_read32(CPU.a[7] + 36));
        return resume(110, CPU.z ? 0x5790 : 0x5632);
    case 0x5632:
        CPU.a[2] = CPU.d[0];
        word(3, m68k_read16(CPU.a[7] + 40));
        word(4, m68k_read16(CPU.a[7] + 42));
        CPU.a[5] = type_record(CPU.a[2]);
        slot_word(CPU.d[3]);
        return call(122, 0x5798, 0x5654);
    case 0x5654:
        return resume(10, CPU.z ? 0x5656 : 0x5660);
    case 0x5656:
        cmp16(m68k_read16(CPU.a[5] + MOVEMENT_CLASS), 4);
        return resume(30, CPU.z ? 0x5660 : 0x578a);
    case 0x5660: case 0x56f2:
        slot_word(CPU.d[3]);
        return call(36, pc == 0x5660 ? 0x1a934 : 0x1a96e, pc + 8);
    case 0x5668: case 0x56fa:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        if (pc == 0x5668) return resume(18, CPU.z ? 0x56f2 : 0x5670);
        return resume(18, CPU.z ? 0x5716 : 0x5700);
    case 0x5670:
        cmp32(occupant, unit);
        return resume(16, CPU.z ? 0x56f2 : 0x5674);
    case 0x5674:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 25);
        return resume(30, CPU.z ? 0x56f2 : 0x567c);
    case 0x567c:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(30, CPU.z ? 0x5684 : 0x569e);
    case 0x5684:
        slot_word(1);
        push_word(m68k_read16(occupant + OBJECT_ID));
        return call(54, 0x2e17c, 0x5690);
    case 0x5690:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], m68k_read16(unit + MOVE_TARGET));
        return resume(38, CPU.z ? 0x5698 : 0x569e);
    case 0x5698:
        result(0);
        return resume(18, 0x5790);

    /* Byte +5F overrides each house separately. Only classes 1 and
     * 2 can pass through a hostile unit in movement class 0. */
    case 0x569e:
        CPU.d[0] = 2;
        flags_logic8(m68k_read8(unit + 0x5f));
        return resume(30, CPU.z ? 0x56a6 : 0x56aa);
    case 0x56a6: case 0x56b4:
        byte(0, m68k_read8((pc == 0x56a6 ? unit : occupant) + HOUSE));
        flags_logic8(CPU.d[0]);
        return resume(12, pc + 4);
    case 0x56aa:
        CPU.d[0] = (CPU.d[0] << 16) | (CPU.d[0] >> 16);
        word(0, add16(CPU.d[0], 2));
        flags_logic8(m68k_read8(occupant + 0x5f));
        return resume(34, CPU.z ? 0x56b4 : 0x56b8);
    case 0x56b8:
        slot_long(CPU.d[0]);
        return call(40, 0x23720, 0x56c0);
    case 0x56c0:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x56c6 : 0x578a);
    case 0x56c6:
        CPU.a[1] = type_record(occupant);
        flags_logic16(m68k_read16(CPU.a[1] + MOVEMENT_CLASS));
        return resume(90, CPU.z ? 0x56e0 : 0x578a);
    case 0x56e0: case 0x56e8:
        cmp16(m68k_read16(CPU.a[5] + MOVEMENT_CLASS), pc == 0x56e0 ? 1 : 2);
        return resume(30, CPU.z ? 0x56f2 : pc == 0x56e0 ? 0x56e8 : 0x578a);
    case 0x5700:
        slot_long(occupant);
        push_long(unit);
        return call(50, 0x556a, 0x5708);
    case 0x5708:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x578a : 0x5710);
    case 0x5710:
        word(0, sub16(0, CPU.d[0]));
        return resume(14, 0x5790);

    /* The first six bytes in each 28-byte terrain row are speeds.
     * Type 6 treats hostile walls as full speed. */
    case 0x5716:
        slot_word(CPU.d[3]);
        return call(26, 0x57e6, 0x571c);
    case 0x571c:
        word(5, CPU.d[0]);
        word(1, m68k_read16(CPU.a[5] + MOVEMENT_CLASS));
        word(0, add16(CPU.d[5] * 28, CPU.d[1]));
        CPU.a[1] = TERRAIN_INFO;
        word(6, m68k_read8(CPU.a[1] + sx16(CPU.d[0])));
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(124, CPU.z ? 0x5740 : 0x576e);
    case 0x5740:
        cmp16(CPU.d[5], 11);
        return resume(22, CPU.z ? 0x5746 : 0x576e);
    case 0x5746:
        word(3, lsl16(CPU.d[3], 2));
        CPU.a[1] = m68k_read32(TILE_MAP);
        CPU.d[0] = (sx8(m68k_read8(unit + HOUSE)) << 16) |
                   (m68k_read8(CPU.a[1] + sx16(CPU.d[3]) + 2) & 7);
        slot_long(CPU.d[0]);
        return call(120, 0x23720, 0x5766);
    case 0x5766:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x576a : 0x576e);
    case 0x576a:
        move_word(6, 255);
        return resume(8, 0x576e);
    case 0x576e:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x578a : 0x5772);
    case 0x5772:
        move_word(6, CPU.d[6] ^ 255);
        CPU.z = !(CPU.d[4] & 1);
        return resume(30, CPU.z ? 0x578e : 0x577c);
    case 0x577c: {
        uint16_t cost = CPU.d[6];
        word(1, asr16(cost, 3));
        word(0, asr16(cost, 2) + CPU.d[1]);
        word(6, sub16(cost, CPU.d[0]));
        return resume(54, 0x578e);
    }
    case 0x578a:
        move_word(6, 256);
        return resume(8, 0x578e);
    case 0x578e:
        move_word(0, CPU.d[6]);
        return resume(4, 0x5790);
    case 0x5790:
        CPU.a[7] += 4;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[5] = restore();
        return return_to_caller(100);
    default: abort();
    }
}

native_fn terrain_lookup(uint32_t pc) {
    if (pc >= 0x5624 && pc <= 0x5790) return step_cost;
    return NULL;
}
