/* Unit storage, allocation and initialization. The active pointer array
 * is distinct from the per-side target lists and the fixed id table. */
#include "unit_internal.h"
#include "battle.h"

enum {
    POOL = 0xffde58, COUNT = 0xffdcbc, LIST = 0xffdcc0, TYPE_COUNTS = 0x4aa06,
    TRACKED = 0x2056e, SEARCH_STATE = 0xffc650, UNIT_SCRIPTS = 0xffc1b0,
    AIR_SLOTS = 0xffc728, GROUND_SLOTS = 0xffc72c, SLOT_SIZE = 140
};

/* $043326. Positive ids request an exact free slot. Otherwise search
 * the unit type's inclusive range. Only tracked non-aircraft count
 * against the house cap. The worm skips the cap test but is counted. */
static uint32_t allocate_unit(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7], unit = CPU.a[3];
    uint32_t info = CPU.a[4], house = CPU.a[5];
    switch (pc) {
    case 0x43326:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 8;
        word(3, m68k_read16(sp + 4));
        word(4, m68k_read16(sp + 6));
        word(5, m68k_read16(sp + 8));
        CPU.a[3] = 0;
        cmp16(CPU.d[4], 0xffff);
        return resume(158, CPU.z ? 0x43346 : 0x43340);
    case 0x43340:
        cmp16(CPU.d[5], 0xffff);
        return resume(22, CPU.z ? 0x43346 : 0x4334c);
    case 0x43346:
        CPU.a[0] = 0;
        return resume(18, 0x434f4);
    case 0x4334c:
        flags_logic32(m68k_read32(POOL));
        return resume(30, CPU.z ? 0x434f2 : 0x43356);
    case 0x43356:
        slot_word(CPU.d[5]);
        return call(36, 0x2291e, 0x4335e);
    case 0x4335e:
        CPU.a[5] = CPU.a[0];
        word(0, lsl16(CPU.d[4], 2));
        CPU.a[4] = m68k_read32(UNIT_TYPES + sx16(CPU.d[0]));
        word(0, m68k_read16(CPU.a[5] + 6));
        cmp16(CPU.d[0], m68k_read16(CPU.a[5] + 8));
        return resume(94, cond_cs() ? 0x4339e : 0x43378);
    case 0x43378: case 0x43436:
        CPU.a[1] = TRACKED;
        flags_logic8(m68k_read8(TRACKED + sx16(CPU.d[4])));
        if (pc == 0x43378) return resume(44, CPU.z ? 0x4339e : 0x43384);
        return resume(44, CPU.z ? 0x4344e : 0x43442);
    case 0x43384: case 0x4338c: case 0x43442:
        cmp16(m68k_read16(info + MOVEMENT_CLASS), pc == 0x4338c ? 5 : 4);
        if (pc == 0x43442) return resume(30, CPU.z ? 0x4344e : 0x4344a);
        return resume(30, CPU.z ? 0x4339e : pc + 8);
    case 0x43394:
        flags_logic16(m68k_read16(0xffc148));
        return resume(26, CPU.z ? 0x434f2 : 0x4339e);
    case 0x4339e:
        flags_logic16(CPU.d[3]);
        return resume(14, cond_gt() ? 0x43412 : 0x433a2);
    case 0x433a2:
        word(3, m68k_read16(info + 0x34));
        word(6, m68k_read16(info + 0x36));
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[1] = UNIT_TABLE + CPU.d[0];
        m68k_write32(sp + 4, CPU.a[1]);
        CPU.d[1] = 0;
        flags_logic32(0);
        return resume(110, 0x433da);
    case 0x433c0:
        CPU.a[2] = m68k_read32(m68k_read32(sp + 4));
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 1u << (CPU.d[1] & 31));
        return resume(64, CPU.z ? 0x433d0 : 0x433d4);
    case 0x433d0:
        CPU.a[3] = CPU.a[2];
        return resume(14, 0x433de);
    case 0x433d4:
        m68k_write32(sp + 4, add32(m68k_read32(sp + 4), 4));
        word(3, add16(CPU.d[3], 1));
        return resume(36, 0x433da);
    case 0x433da:
        cmp16(CPU.d[3], CPU.d[6]);
        return resume(14, cond_le() ? 0x433c0 : 0x433de);
    case 0x433de:
        cmp16(CPU.d[6], 10);
        return resume(22, CPU.z ? 0x433e4 : 0x433f8);
    case 0x433e4:
        cmp16(CPU.d[3], 10);
        return resume(22, cond_ge() ? 0x433ee : 0x433ea);
    case 0x433ea: case 0x43404:
        result(1);
        return resume(18, pc + 6);
    case 0x433ee: case 0x43408:
        result(0);
        return resume(8, pc + 2);
    case 0x433f0: case 0x4340a:
        m68k_write16(pc == 0x433f0 ? AIR_SLOTS : GROUND_SLOTS, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(26, 0x43430);
    case 0x433f8:
        cmp16(CPU.d[6], 101);
        return resume(22, CPU.z ? 0x433fe : 0x43430);
    case 0x433fe:
        cmp16(CPU.d[3], 101);
        return resume(22, cond_lt() ? 0x43408 : 0x43404);
    case 0x43412:
        CPU.d[0] = lsl32(sx16(CPU.d[3]), 2);
        CPU.a[3] = m68k_read32(UNIT_TABLE + CPU.d[0]);
        test_word_bit(CPU.a[3] + OBJECT_FLAGS, 1);
        return resume(100, CPU.z ? 0x43430 : 0x4342e);
    case 0x4342e:
        CPU.a[3] = 0;
        return resume(8, 0x43430);
    case 0x43430:
        result(unit);
        return resume(14, CPU.z ? 0x434f2 : 0x43436);
    case 0x4344a:
        m68k_write16(house + 6, add16(m68k_read16(house + 6), 1));
        return resume(16, 0x4344e);
    case 0x4344e:
        slot_long(SLOT_SIZE);
        CPU.d[0] = 0;
        push_long(0);
        push_long(unit);
        return call(84, 0x49cd4, 0x43460);
    case 0x43460:
        CPU.a[7] += 8;
        m68k_write16(unit + OBJECT_ID, CPU.d[3]);
        m68k_write8(unit + OBJECT_TYPE, CPU.d[4]);
        m68k_write8(unit + LINKED_UNIT, 255);
        m68k_write16(unit + OBJECT_FLAGS, 3);
        m68k_write16(unit + OBJECT_FLAGS2, 1);
        m68k_write8(unit + HOUSE, CPU.d[5]);
        m68k_write16(unit + 0x14, 0);
        m68k_write8(unit + 0x74, CPU.d[5]);
        m68k_write8(unit + ROUTE, 255);
        CPU.d[0] = sx16(CPU.d[3])*2;
        m68k_write8(SEARCH_STATE + CPU.d[0], 0);
        CPU.d[3] = add32(sx16(CPU.d[3]), sx16(CPU.d[3]));
        CPU.a[1] = SEARCH_STATE + 1;
        m68k_write8(CPU.a[1] + CPU.d[3], 0);
        cmp16(CPU.d[4], 25);
        return resume(266, CPU.z ? 0x434b6 : 0x434bc);
    case 0x434b6:
        m68k_write8(unit + AMOUNT, 3);
        flags_logic8(3);
        return resume(16, 0x434bc);
    case 0x434bc:
        slot_long(unit);
        return call(40, 0x2058a, 0x434c4);
    case 0x434c4: {
        m68k_write16(unit + 0x4c, CPU.d[0]);
        uint16_t n = m68k_read16(COUNT);
        m68k_write16(COUNT, add16(n, 1));
        CPU.a[1] = LIST;
        word(0, lsl16(n, 2));
        m68k_write32(LIST + sx16(CPU.d[0]), unit);
        CPU.d[5] = lsl32(sx16(CPU.d[5]), 2);
        CPU.a[2] = m68k_read32(TYPE_COUNTS + CPU.d[5]);
        uint32_t counter = CPU.a[2] + sx16(CPU.d[4]);
        m68k_write8(counter, add8(m68k_read8(counter), 1));
        return resume(176, 0x434f2);
    }
    case 0x434f2:
        CPU.a[0] = unit;
        return resume(4, 0x434f4);
    case 0x434f4:
        CPU.a[7] += 8;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

/* $0434FC. The caller can free a partially initialized unit. The
 * house counter is charged to the original owner, the type counter
 * to the current owner. Compact the active list only on a match. */
static uint32_t free_unit(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], frame = CPU.a[6];
    switch (pc) {
    case 0x434fc:
        save(frame);
        CPU.a[6] = CPU.a[7];
        m68k_write32(CPU.a[6] - 24, CPU.d[3]);
        m68k_write32(CPU.a[6] - 20, CPU.d[4]);
        for (int i = 2; i <= 5; ++i) m68k_write32(CPU.a[6] - 16 + 4*(i - 2), CPU.a[i]);
        CPU.a[7] -= 32;
        CPU.a[2] = m68k_read32(CPU.a[6] + 8);
        result(CPU.a[2]);
        return resume(110, CPU.z ? 0x4350e : 0x43512);
    case 0x4350e:
        return resume(10, 0x4364c);
    case 0x43512:
        CPU.a[4] = type_record(unit);
        slot_long(UNIT_SCRIPTS);
        save(unit + 0x16);
        return call(140, 0x16e78, 0x43534);
    case 0x43534:
        CPU.a[7] += 4;
        slot_long(unit);
        return call(56, 0x4900e, 0x4353e);
    case 0x4353e: {
        CPU.d[0] = lsl32(sx8(m68k_read8(unit + HOUSE)), 2);
        CPU.a[3] = m68k_read32(TYPE_COUNTS + CPU.d[0]);
        word(0, sx8(m68k_read8(unit + OBJECT_TYPE)));
        uint32_t counter = CPU.a[3] + sx16(CPU.d[0]);
        m68k_write8(counter, sub8(m68k_read8(counter), 1));
        slot_word(m68k_read16(unit + UNIT_SPRITE));
        return call(152, 0x9660, 0x43566);
    }
    case 0x43566:
        slot_word(m68k_read16(unit + 0x4c));
        return call(44, 0x207dc, 0x43570);
    case 0x43570:
        m68k_write16(unit + 0x4c, 0);
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(46, CPU.z ? 0x4357e : 0x43588);
    case 0x4357e:
        slot_word(m68k_read16(unit + ATTACK_TARGET));
        return call(44, 0x9660, 0x43588);
    case 0x43588:
        cmp32(unit, m68k_read32(0xffc260));
        return resume(32, CPU.z ? 0x43590 : 0x43598);
    case 0x43590:
        result(0);
        m68k_write32(0xffc260, 0);
        return resume(28, 0x43598);
    case 0x43598:
        battle_forget(m68k_read16(unit + OBJECT_ID));
        CPU.d[3] = 0;
        m68k_write16(unit + OBJECT_FLAGS, 0);
        CPU.a[3] = LIST;
        CPU.a[5] = TRACKED;
        CPU.d[0] = 4;
        CPU.a[1] = LIST + 4;
        m68k_write32(frame - 28, CPU.a[1]);
        flags_logic32(CPU.a[1]);
        return resume(106, 0x43642);
    case 0x435b8:
        cmp32(unit, m68k_read32(CPU.a[3]));
        return resume(24, CPU.z ? 0x435bc : 0x4363a);
    case 0x435bc:
        m68k_write16(COUNT, sub16(m68k_read16(COUNT), 1));
        word(0, sx8(m68k_read8(unit + OBJECT_TYPE)));
        flags_logic8(m68k_read8(CPU.a[5] + sx16(CPU.d[0])));
        return resume(60, CPU.z ? 0x435e8 : 0x435ce);
    case 0x435ce:
        cmp16(m68k_read16(CPU.a[4] + MOVEMENT_CLASS), 4);
        return resume(30, CPU.z ? 0x435e8 : 0x435d6);
    case 0x435d6:
        word(0, sx8(m68k_read8(unit + 0x74)));
        slot_word(CPU.d[0]);
        return call(52, 0x2291e, 0x435e4);
    case 0x435e4:
        m68k_write16(CPU.a[0] + 6, sub16(m68k_read16(CPU.a[0] + 6), 1));
        return resume(16, 0x435e8);
    case 0x435e8:
        word(4, m68k_read16(unit + OBJECT_ID));
        cmp16(CPU.d[4], 25);
        return resume(30, cond_lt() ? 0x43600 : 0x435f0);
    case 0x435f0:
        cmp16(CPU.d[4], 101);
        return resume(22, cond_gt() ? 0x43600 : 0x435f6);
    case 0x435f6:
        m68k_write16(GROUND_SLOTS, 0);
        flags_logic16(0);
        return resume(30, 0x43612);
    case 0x43600:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.n ? 0x43612 : 0x43604);
    case 0x43604:
        cmp16(CPU.d[4], 10);
        return resume(22, cond_gt() ? 0x43612 : 0x4360a);
    case 0x4360a:
        m68k_write16(AIR_SLOTS, 1);
        flags_logic16(1);
        return resume(20, 0x43612);
    case 0x43612:
        cmp16(CPU.d[3], m68k_read16(COUNT));
        return resume(26, cond_ge() ? 0x4364c : 0x4361a);
    case 0x4361a:
        CPU.d[3] = sx16(CPU.d[3]);
        CPU.d[0] = lsl32(sx16(m68k_read16(COUNT)) - CPU.d[3], 2);
        slot_long(CPU.d[0]);
        push_long(m68k_read32(frame - 28));
        push_long(CPU.a[3]);
        return call(128, 0x49db0, 0x43636);
    case 0x43636:
        CPU.a[7] += 8;
        return resume(26, 0x4364c);
    case 0x4363a:
        CPU.a[3] += 4;
        m68k_write32(frame - 28, add32(m68k_read32(frame - 28), 4));
        word(3, add16(CPU.d[3], 1));
        return resume(52, 0x43642);
    case 0x43642:
        cmp16(CPU.d[3], m68k_read16(COUNT));
        return resume(26, cond_lt() ? 0x435b8 : 0x4364c);
    case 0x4364c:
        CPU.a[7] = frame - 24;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        CPU.a[6] = restore();
        return return_to_caller(88);
    default: abort();
    }
}

/* $0468B2. A position of -1 requests off-map storage. On-map
 * placement failure unwinds through the ordinary release routine.
 * A2 holds the allocated unit, A3 the type record, D4 the position. */
static uint32_t create_unit(void) {
    uint32_t pc = m68k_cur_block, frame = CPU.a[6], unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x468b2:
        save(frame);
        frame = CPU.a[6] = CPU.a[7];
        for (int i = 3; i <= 7; ++i) m68k_write32(frame - 28 + 4*(i - 3), CPU.d[i]);
        m68k_write32(frame - 8, unit);
        m68k_write32(frame - 4, info);
        CPU.a[7] -= 32;
        word(3, m68k_read16(frame + 12));
        CPU.d[4] = m68k_read32(frame + 14);
        word(0, lsl16(m68k_read16(frame + 10), 2));
        CPU.a[3] = m68k_read32(UNIT_TYPES + sx16(CPU.d[0]));
        slot_word(CPU.d[3]);
        push_word(m68k_read16(frame + 10));
        push_word(m68k_read16(frame + 8));
        return call(252, 0x43326, 0x468e4);
    case 0x468e4:
        CPU.a[7] += 4;
        CPU.a[2] = CPU.a[0];
        result(CPU.a[2]);
        return resume(34, CPU.z ? 0x46b3e : 0x468ee);
    case 0x468ee: case 0x46902:
        if (pc == 0x46902) {
            CPU.a[7] += 8;
            CPU.d[0] = 1;
        }
        slot_word(pc == 0x46902);
        push_word(1);
        push_word(m68k_read16(frame + 18));
        push_long(unit);
        return call(pc == 0x468ee ? 86 : 102, 0x47e1c, pc + 20);
    case 0x46916:
        CPU.a[7] += 8;
        slot_word(0);
        push_long(unit);
        return call(70, 0x47f44, 0x46924);
    case 0x46924:
        CPU.a[7] += 4;
        m68k_write16(unit + HIT_POINTS, m68k_read16(info + MAX_HIT_POINTS));
        m68k_write32(unit + POSITION, CPU.d[4]);
        m68k_write16(unit + ORIGIN, 0);
        m68k_write8(unit + ROUTE, 255);
        m68k_write32(unit + DESTINATION, 0);
        CPU.d[0] = UINT32_MAX;
        cmp32(CPU.d[4], CPU.d[0]);
        return resume(132, CPU.z ? 0x4695c : 0x46948);
    case 0x46948:
        slot_long(unit);
        return call(40, 0x48dae, 0x46950);
    case 0x46950:
        m68k_write16(unit + ORIGIN, CPU.d[0]);
        m68k_write32(unit + 0x60, CPU.d[4]);
        m68k_write32(unit + 0x64, CPU.d[4]);
        flags_logic32(CPU.d[4]);
        return resume(44, 0x4695c);
    case 0x4695c:
        m68k_write8(unit + FIRE_DELAY, 0);
        m68k_write8(unit + 0x72, 0);
        m68k_write8(unit + 0x73, 0);
        m68k_write16(unit + 0x76, 0);
        m68k_write16(unit + MOVE_TARGET, 0);
        m68k_write8(unit + AMOUNT, 0);
        m68k_write8(unit + LINKED_UNIT, 255);
        m68k_write8(unit + PENDING_ACTION, 255);
        m68k_write8(unit + ACTION, 3);
        m68k_write16(unit + 0x58, 0x7fff);
        m68k_write16(unit + 0x14, 0);
        slot_long(UNIT_SCRIPTS);
        save(unit + 0x16);
        return call(248, 0x16e78, 0x469ae);
    case 0x469ae:
        CPU.a[7] += 4;
        m68k_write8(unit + OBJECT_FLAGS + 1, m68k_read8(unit + OBJECT_FLAGS + 1) | 2);
        cmp16(m68k_read16(info + MOVEMENT_CLASS), 1);
        return resume(66, CPU.z ? 0x469be : 0x469ea);
    case 0x469be:
        return call(28, 0x4396, 0x469c4);
    case 0x469c4:
        CPU.d[2] = sx16(CPU.d[0]);
        word(1, add16(CPU.d[3], CPU.d[3]));
        CPU.a[1] = 0x6c752 + sx16(sub16(CPU.d[1] << 4, CPU.d[1]));
        CPU.d[0] = m68k_read16(CPU.a[1] + 6);
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(102, cond_ge() ? 0x469ea : 0x469e4);
    case 0x469e4: case 0x46aa8: {
        uint32_t addr = unit + OBJECT_FLAGS + (pc == 0x46aa8);
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 4);
        m68k_write8(addr, flags | 4);
        return pc == 0x469e4 ? resume(20, 0x469ea) : resume(30, 0x46b9a);
    }
    case 0x469ea:
        CPU.d[5] = 1;
        cmp16(m68k_read16(info + MOVEMENT_CLASS), 4);
        return resume(38, CPU.z ? 0x46a10 : 0x469f4);
    case 0x469f4:
        CPU.d[0] = UINT32_MAX;
        cmp32(CPU.d[4], CPU.d[0]);
        return resume(24, CPU.z ? 0x46a1e : 0x469fa);
    case 0x469fa:
        slot_long(unit);
        return call(40, 0x46f68, 0x46a02);
    case 0x46a02:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x46a06 : 0x46a0a);
    case 0x46a06: case 0x46a0a:
        CPU.d[2] = pc == 0x46a06;
        flags_logic32(CPU.d[2]);
        return resume(pc == 0x46a06 ? 18 : 8, 0x46a0c);
    case 0x46a0c:
        move_word(5, CPU.d[2]);
        return resume(14, 0x46a1e);
    case 0x46a10:
        slot_word(255);
        push_long(unit);
        return call(54, 0x47f44, 0x46a1c);
    case 0x46a1c:
        CPU.a[7] += 4;
        return resume(16, 0x46a1e);
    case 0x46a1e: case 0x46b4e:
        word(2, lsl16(sx8(m68k_read8(unit + OBJECT_TYPE)), 2));
        CPU.a[0] = m68k_read32(UNIT_TYPES + sx16(CPU.d[2]));
        if (pc == 0x46b4e) {
            cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
            return resume(98, CPU.z ? 0x46b9a : 0x46b68);
        }
        word(6, m68k_read16(CPU.a[0] + 0x46));
        cmp16(CPU.d[6], 238);
        return resume(102, cond_lt() ? 0x46a42 : 0x46a3a);
    case 0x46a3a:
        move_word(2, sx8(m68k_read8(unit + HOUSE)));
        return resume(26, 0x46a44);
    case 0x46a42:
        CPU.d[2] = 0;
        flags_logic32(0);
        return resume(8, 0x46a44);
    case 0x46a44:
        word(7, CPU.d[2]);
        CPU.d[0] = UINT32_MAX;
        cmp32(CPU.d[4], CPU.d[0]);
        return resume(28, CPU.z ? 0x46a4c : 0x46ab2);
    case 0x46a4c: case 0x46ade:
        if (pc == 0x46ade) CPU.a[7] += 4;
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        if (pc == 0x46a4c) return resume(30, CPU.z ? 0x46a54 : 0x46a7e);
        return resume(46, CPU.z ? 0x46ae8 : 0x46b12);
    case 0x46a54: case 0x46ae8:
        slot_word(0);
        push_word(223);
        save(unit + POSITION);
        return call(78, 0x950c, pc + 18);
    case 0x46a66: case 0x46afa:
        CPU.a[7] += 6;
        m68k_write16(unit + HARVEST_EFFECT, m68k_read16(unit + UNIT_SPRITE));
        slot_word(m68k_read16(unit + HARVEST_EFFECT));
        return call(80, 0x4362, pc + 18);
    case 0x46a78: case 0x46b0c:
        m68k_write16(unit + 0x10, 0);
        flags_logic16(0);
        return resume(16, pc + 6);
    case 0x46a7e: case 0x46b12:
        slot_word(CPU.d[7]);
        push_word(CPU.d[6]);
        save(unit + POSITION);
        return call(70, 0x950c, pc + 14);
    case 0x46a8c: case 0x46b20:
        CPU.a[7] += 6;
        slot_long(unit);
        return call(56, 0x1220c, pc + 10);
    case 0x46a96: case 0x46b2a:
        slot_long(unit);
        return call(40, 0xb394, pc + 8);
    case 0x46a9e:
        slot_word(m68k_read16(unit + UNIT_SPRITE));
        return call(44, 0x4362, 0x46aa8);
    case 0x46ab2:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x46b34 : 0x46ab6);
    case 0x46ab6:
        slot_long(unit);
        push_word(1);
        return call(54, 0x19b48, 0x46ac2);
    case 0x46ac2:
        CPU.a[7] += 2;
        cmp16(CPU.d[3], m68k_read16(PLAYER_HOUSE));
        return resume(42, CPU.z ? 0x46ad2 : 0x46acc);
    case 0x46acc: case 0x46ad2:
        slot_word(m68k_read16(info + (pc == 0x46acc ? 0x4a : 0x28)));
        return resume(pc == 0x46acc ? 26 : 16, 0x46ad6);
    case 0x46ad6:
        push_long(unit);
        return call(42, 0x436a0, 0x46ade);
    case 0x46b32:
        return resume(10, 0x46b3e);
    case 0x46b34:
        slot_long(unit);
        return call(40, 0x434fc, 0x46b3c);
    case 0x46b3c:
        CPU.a[2] = 0;
        return resume(8, 0x46b3e);
    case 0x46b3e:
        result(unit);
        return resume(14, CPU.z ? 0x46b9a : 0x46b42);
    case 0x46b42:
        CPU.d[2] = m68k_read16(unit + OBJECT_FLAGS);
        flags_logic16(CPU.d[2]);
        CPU.z = !(CPU.d[2] & 4);
        return resume(38, CPU.z ? 0x46b4e : 0x46b9a);
    case 0x46b68: {
        uint32_t position = m68k_read32(unit + POSITION);
        CPU.d[0] = (position >> 8) & 255;
        CPU.d[2] = add16((position >> 24)*64, CPU.d[0]);
        slot_word(CPU.d[2]);
        return call(160, 0x5798, 0x46b8e);
    }
    case 0x46b8e:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x46b92 : 0x46b9a);
    case 0x46b92:
        slot_long(unit);
        return call(40, 0x47f2, 0x46b9a);
    case 0x46b9a:
        CPU.a[0] = unit;
        CPU.a[7] = frame - 28;
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        CPU.a[6] = restore();
        return return_to_caller(100);
    default: abort();
    }
}

/* $00B394. Some unit types need bit 2 in the sprite record. */
static uint32_t mark_sprite(void) {
    switch (m68k_cur_block) {
    case 0xb394:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        CPU.d[0] = m68k_read8(CPU.a[0] + OBJECT_TYPE);
        byte(1, m68k_read8(0xb3b0 + CPU.d[0]));
        flags_logic8(CPU.d[1]);
        return resume(60, CPU.z ? 0xb3ae : 0xb3a4);
    case 0xb3a4: {
        CPU.a[1] = sx16(m68k_read16(CPU.a[0] + 0x10));
        uint32_t addr = CPU.a[1] + 7;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 4);
        m68k_write8(addr, flags | 4);
        return resume(32, 0xb3ae);
    }
    case 0xb3ae:
        return return_to_caller(16);
    default: abort();
    }
}

/* $04706A. The unsigned BHI at $047114 runs the neighbor cleanup
 * only for a counter above eight. Normal entry initializes it to zero
 * and goes directly to selection, map, visibility and pool cleanup. */
static uint32_t remove_unit(void) {
    uint32_t unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x4706a:
        save(CPU.a[3]);
        save(unit);
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        result(CPU.a[2]);
        return resume(82, CPU.z ? 0x47076 : 0x4707a);
    case 0x47076:
        return resume(10, 0x47160);
    case 0x4707a:
        CPU.d[3] = position_tile(m68k_read32(unit + POSITION));
        CPU.d[5] = 0;
        CPU.a[3] = 0x6b834;
        CPU.a[1] = 8;
        CPU.d[1] = 4;
        flags_logic32(4);
        return resume(274, 0x47114);
    case 0x470c0:
        word(4, add16(CPU.d[3], m68k_read16(CPU.a[3])));
        CPU.d[0] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & (1u << (CPU.d[1] & 7)));
        return resume(86, CPU.z ? 0x47110 : 0x470d6);
    case 0x470d6:
        CPU.a[0] += lsl32(sx16(CPU.d[4]), 2);
        CPU.d[0] = add32(sx16(m68k_read16(unit + OBJECT_ID)), 1);
        CPU.d[2] = m68k_read8(CPU.a[0] + 3);
        cmp32(CPU.d[2], CPU.d[0]);
        return resume(96, CPU.z ? 0x470ee : 0x47110);
    case 0x470ee: {
        CPU.d[0] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        m68k_write8(CPU.a[0] + CPU.d[0] + 3, 0);
        CPU.d[4] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[0] = m68k_read32(TILE_MAP);
        uint32_t addr = CPU.a[0] + CPU.d[4] + 2;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 16);
        m68k_write8(addr, flags & ~16);
        return resume(126, 0x47110);
    }
    case 0x47110:
        CPU.a[3] += 2;
        word(5, add16(CPU.d[5], 1));
        return resume(24, 0x47114);
    case 0x47114:
        cmp16(CPU.d[5], CPU.a[1]);
        return resume(14, cond_hi() ? 0x470c0 : 0x47118);
    case 0x47118:
        m68k_write8(unit + OBJECT_FLAGS + 1, m68k_read8(unit + OBJECT_FLAGS + 1) | 2);
        cmp32(unit, m68k_read32(SELECTED_UNIT));
        return resume(52, CPU.z ? 0x47126 : 0x47134);
    case 0x47126:
        return call(28, 0x4c58, 0x4712c);
    case 0x4712c:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return resume(28, 0x47134);
    case 0x47134:
        m68k_write8(unit + OBJECT_FLAGS + 1, m68k_read8(unit + OBJECT_FLAGS + 1) | 64);
        push_long(unit);
        push_word(0);
        return call(76, 0x19b48, 0x47146);
    case 0x47146:
        CPU.a[7] += 6;
        push_word(0xffff);
        push_long(unit);
        return call(72, 0x2344c, 0x47154);
    case 0x47154:
        CPU.a[7] += 6;
        push_long(unit);
        return call(58, 0x434fc, 0x4715e);
    case 0x4715e:
        CPU.a[7] += 4;
        return resume(16, 0x47160);
    case 0x47160:
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

/* $0047F2 is a development diagnostic. The cartridge loads the
 * record and a UNIT tag into registers before ILLEGAL. The host
 * runtime logs that instruction, then resumes at the following RTS. */
static uint32_t diagnose_unit(void) {
    switch (m68k_cur_block) {
    case 0x47f2:
        result(m68k_read32(CPU.a[7] + 4));
        return resume(26, CPU.z ? 0x4806 : 0x47f8);
    case 0x47f8:
        CPU.cycles += 130;
        CPU.a[0] = CPU.d[0];
        for (int i = 0; i < 8; ++i) CPU.d[i] = m68k_read32(CPU.a[0] + i*4);
        CPU.a[1] = 0x554e4954;
        m68k_illegal(0x4804);
        return 0x4806;
    case 0x4806:
        return return_to_caller(16);
    default: abort();
    }
}

native_fn pool_lookup(uint32_t pc) {
    if (pc >= 0x47f2 && pc <= 0x4806) return diagnose_unit;
    if (pc >= 0xb394 && pc <= 0xb3ae) return mark_sprite;
    if (pc >= 0x4706a && pc <= 0x47160) return remove_unit;
    if (pc >= 0x43326 && pc <= 0x434f4) return allocate_unit;
    if (pc >= 0x434fc && pc <= 0x4364c) return free_unit;
    if (pc >= 0x468b2 && pc <= 0x46b9a) return create_unit;
    return NULL;
}
