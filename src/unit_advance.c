/* $04607C. A2 is the moving object, A3 its type, D5 the proposed
 * position, D4 the tile and D3 the distance remaining. The same entry
 * moves ordinary units, aircraft and projectiles. All paths yield at
 * the original boundaries, including calls that can remove the mover. */
#include "unit_internal.h"

enum {
    MOTION_FLAGS = 0x38, DISTANCE = 0x58, WOBBLE = 0x72,
    PREVIOUS = 0x60, OLDER = 0x64, SABOTEUR = 6, WARHEAD = 18,
    SHELL = 23, SONIC = 24, WORM = 25, EXPLOSION = 0x56,
    BLAST_OFFSETS = 0xfee28, BLOOM = 0xffc228, ORIGINAL_TILES = 0xff6c98,
    TRACKING_LOCK = 0xffbf7e, TRACKED_POSITION = 0xffbf5a
};

/* Flying objects take the requested step along their heading.
 * Other units use the two components set at the start of a step. */
static uint32_t propose(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x4607c:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 12;
        CPU.a[2] = m68k_read32(CPU.a[7] + 52);
        word(3, m68k_read16(CPU.a[7] + 56));
        CPU.a[5] = 0;
        CPU.d[0] = 0;
        m68k_write16(CPU.a[7] + 10, 0);
        cmp32(CPU.a[2], 0);
        return resume(172, CPU.z ? 0x46098 : 0x4609c);
    case 0x46098:
        return resume(10, 0x468a8);
    case 0x4609c:
        test_word_bit(unit + OBJECT_FLAGS, 1);
        return resume(38, CPU.z ? 0x460a8 : 0x460ae);
    case 0x460a8: case 0x46130: case 0x46184: case 0x461b2:
        result(pc == 0x46184 || pc == 0x461b2);
        return resume(18, 0x468a8);
    case 0x460ae:
        CPU.a[3] = type_record(unit);
        cmp16(m68k_read16(CPU.a[3] + MOVEMENT_CLASS), 4);
        return resume(98, CPU.z ? 0x460c8 : 0x46114);
    case 0x460c8:
        flags_logic8(m68k_read8(unit + OBJECT_TYPE));
        return resume(22, CPU.z ? 0x460ce : 0x460fe);
    case 0x460ce:
        slot_word(m68k_read16(unit + OBJECT_LINK));
        return call(44, 0x2e38c, 0x460d8);
    case 0x460d8:
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(18, CPU.z ? 0x460fe : 0x460de);
    case 0x460de:
        flags_logic8(m68k_read8(CPU.a[4] + ACTION));
        return resume(22, CPU.z ? 0x460ec : 0x460e4);
    case 0x460e4:
        cmp8(m68k_read8(CPU.a[4] + ACTION), 11);
        return resume(30, CPU.z ? 0x460ec : 0x460fe);
    case 0x460ec:
        slot_long(unit);
        return call(40, 0x23e04, 0x460f4);
    case 0x460f4:
        result(0);
        m68k_write16(unit + OBJECT_LINK, 0);
        return resume(30, 0x468a8);
    case 0x460fe:
        slot_word(CPU.d[3]);
        word(0, m68k_read8(unit + BODY_DIRECTION));
        push_word(CPU.d[0]);
        push_long(m68k_read32(unit + POSITION));
        return call(88, 0x1162e, 0x46112);
    case 0x46112:
        return resume(10, 0x46126);
    case 0x46114:
        slot_word(m68k_read16(unit + STEP_Y));
        push_word(m68k_read16(unit + STEP_X));
        push_long(m68k_read32(unit + POSITION));
        return call(88, 0x1179a, 0x46126);
    case 0x46126:
        CPU.a[7] += 6;
        CPU.d[5] = CPU.d[0];
        cmp32(CPU.d[5], m68k_read32(unit + POSITION));
        return resume(48, CPU.z ? 0x46130 : 0x46136);
    case 0x46136:
        result(CPU.d[5] & 0xc000c000);
        return resume(38, CPU.z ? 0x461b8 : 0x46140);
    case 0x46140:
        test_word_bit(info + MOTION_FLAGS, 128);
        return resume(38, CPU.z ? 0x4617c : 0x4614c);
    case 0x4614c:
        CPU.d[5] = m68k_read32(unit + POSITION);
        CPU.d[0] = 0;
        slot_word(0);
        push_word(0);
        return call(70, 0x4396, 0x4615c);
    case 0x4615c:
        word(2, m68k_read8(unit + BODY_DIRECTION));
        word(0, add16(CPU.d[0] & 15, CPU.d[2]) & 255);
        push_word(CPU.d[0]);
        push_long(unit);
        return call(100, 0x47e1c, 0x46178);
    case 0x46178:
        CPU.a[7] += 8;
        return resume(26, 0x4618a);
    case 0x4617c: case 0x461aa:
        slot_long(unit);
        return call(40, 0x4706a, pc + 8);
    case 0x4618a:
        test_word_bit(unit + OBJECT_FLAGS, 0x200);
        return resume(38, CPU.z ? 0x461b8 : 0x46196);
    case 0x46196:
        cmp8(m68k_read8(unit + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x4619e : 0x461b8);
    case 0x4619e:
        slot_long(unit);
        return call(40, 0x23dd0, 0x461a6);
    case 0x461a6:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x461aa : 0x461b8);
    case 0x461b8:
        m68k_write8(unit + WOBBLE, 0);
        test_word_bit(info + MOTION_FLAGS, 16);
        return resume(54, CPU.z ? 0x461e4 : 0x461ca);
    case 0x461ca:
        test_word_bit(unit + OBJECT_FLAGS, 128);
        return resume(38, CPU.z ? 0x461e4 : 0x461d6);
    case 0x461d6:
        return call(28, 0x4396, 0x461dc);
    case 0x461dc:
        byte(0, CPU.d[0] & 7);
        m68k_write8(unit + WOBBLE, CPU.d[0]);
        flags_logic8(CPU.d[0]);
        return resume(24, 0x461e4);
    default: abort();
    }
}

/* Tracked vehicles can run over hostile infantry near their goal.
 * The map update can change the destination, so distance is measured
 * again after removing the old occupancy. */
static uint32_t collision(void) {
    uint32_t unit = CPU.a[2], info = CPU.a[3], occupant = CPU.a[4];
    switch (m68k_cur_block) {
    case 0x461e4:
        slot_long(m68k_read32(unit + DESTINATION));
        push_long(CPU.d[5]);
        return call(66, 0x115ce, 0x461f0);
    case 0x461f0:
        CPU.a[7] += 4;
        word(3, CPU.d[0]);
        CPU.d[4] = position_tile(CPU.d[5]);
        test_word_bit(info + MOTION_FLAGS, 32);
        return resume(158, CPU.z ? 0x462ba : 0x4621c);
    case 0x4621c:
        cmp16(CPU.d[3], 48);
        return resume(22, cond_ge() ? 0x462ba : 0x46224);
    case 0x46224:
        slot_word(CPU.d[4]);
        return call(36, 0x1a934, 0x4622c);
    case 0x4622c:
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(18, CPU.z ? 0x462ba : 0x46234);
    case 0x46234:
        CPU.a[0] = type_record(occupant);
        flags_logic16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS));
        return resume(90, CPU.z ? 0x4624c : 0x462ba);
    case 0x4624c:
        test_word_bit(occupant + OBJECT_FLAGS, 2);
        return resume(38, CPU.z ? 0x462ba : 0x46258);
    case 0x46258:
        word(0, sx8(m68k_read8(occupant + HOUSE)));
        slot_word(CPU.d[0]);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        push_word(CPU.d[0]);
        return call(78, 0x23720, 0x4626e);
    case 0x4626e:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x46274 : 0x462ba);
    case 0x46274:
        slot_long(m68k_read32(occupant + POSITION));
        push_long(m68k_read32(unit + POSITION));
        return call(78, 0x43fa, 0x46282);
    case 0x46282:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x462ba : 0x46288);
    case 0x46288:
        cmp32(occupant, m68k_read32(SELECTED_UNIT));
        return resume(32, CPU.z ? 0x46290 : 0x4629e);
    case 0x46290:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(56, 0x4c58, 0x4629e);
    case 0x4629e:
        slot_long(occupant);
        return call(40, 0x4900e, 0x462a6);
    case 0x462a6:
        m68k_write16(occupant + 0x24, 1);
        slot_word(10);
        push_long(occupant);
        return call(70, 0x436a0, 0x462b8);
    case 0x462b8:
        CPU.a[7] += 4;
        return resume(16, 0x462ba);
    case 0x462ba:
        slot_long(unit);
        push_word(0);
        return call(54, 0x19b48, 0x462c6);
    case 0x462c6:
        CPU.a[7] += 2;
        cmp16(m68k_read16(info + MOVEMENT_CLASS), 4);
        return resume(46, CPU.z ? 0x462d0 : 0x462d6);
    case 0x462d0: {
        uint8_t flags = m68k_read8(unit + 5);
        CPU.z = !(flags & 32);
        m68k_write8(unit + 5, flags ^ 32);
        return resume(20, 0x462d6);
    }
    case 0x462d6:
        CPU.d[7] = m68k_read32(unit + DESTINATION);
        slot_long(CPU.d[7]);
        push_long(CPU.d[5]);
        return call(70, 0x115ce, 0x462e4);
    case 0x462e4:
        CPU.a[7] += 4;
        word(3, CPU.d[0]);
        cmp8(m68k_read8(unit + OBJECT_TYPE), SONIC);
        return resume(50, CPU.z ? 0x462f2 : 0x46388);
    default: abort();
    }
}
/* The sonic wave loses one hit point per step and can affect multiple
 * targets. The ordinary shell can terminate early on terrain. */
static uint32_t projectile_step(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], info = CPU.a[3], target = CPU.a[4];
    switch (pc) {
    case 0x462f2:
        word(0, add16(asr16(m68k_read16(unit + HIT_POINTS), 2), 1));
        word(7, CPU.d[0]);
        CPU.d[6] = 0;
        slot_word(CPU.d[4]);
        return call(82, 0x1a934, 0x46306);
    case 0x46306: case 0x46342:
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        if (pc == 0x46306) return resume(18, CPU.z ? 0x4633a : 0x4630c);
        return resume(18, CPU.z ? 0x46358 : 0x46348);
    case 0x4630c:
        CPU.a[0] = type_record(target);
        test_word_bit(CPU.a[0] + MOTION_FLAGS, 8);
        return resume(106, CPU.z ? 0x4632a : 0x46358);
    case 0x4632a: case 0x46348:
        slot_word(0);
        push_word(CPU.d[7]);
        push_long(target);
        return call(64, pc == 0x4632a ? 0x46ba6 : 0xf8d6, pc + 14);
    case 0x46338:
        return resume(10, 0x46356);
    case 0x4633a:
        slot_word(CPU.d[4]);
        return call(36, 0x1a96e, 0x46342);
    case 0x46356:
        CPU.a[7] += 6;
        return resume(16, 0x46358);
    case 0x46358:
        word(0, asr16(m68k_read16(info + DAMAGE), 1));
        cmp16(CPU.d[0], m68k_read16(unit + HIT_POINTS));
        return resume(48, cond_le() ? 0x4636a : 0x46364);
    case 0x46364: {
        uint8_t flags = m68k_read8(unit + 5);
        CPU.z = !(flags & 64);
        m68k_write8(unit + 5, flags | 64);
        return resume(20, 0x4636a);
    }
    case 0x4636a: {
        uint16_t hp = sub16(m68k_read16(unit + HIT_POINTS), 1);
        m68k_write16(unit + HIT_POINTS, hp);
        flags_logic16(hp);
        return resume(38, CPU.z ? 0x4637c : 0x46374);
    }
    case 0x46374:
        flags_logic8(m68k_read8(unit + FIRE_DELAY));
        return resume(22, CPU.z ? 0x4637c : 0x46860);
    case 0x4637c:
        slot_long(unit);
        return call(40, 0x4706a, 0x46384);
    case 0x46384:
        return resume(10, 0x46860);
    case 0x46388:
        CPU.d[0] = position_tile(CPU.d[5]);
        slot_word(CPU.d[0]);
        return call(136, 0x57e6, 0x463aa);
    case 0x463aa:
        CPU.a[4] = sx16(CPU.d[0]);
        cmp8(m68k_read8(unit + OBJECT_TYPE), SHELL);
        return resume(34, CPU.z ? 0x463b6 : 0x46496);
    case 0x463b6: case 0x463be:
        word(0, target);
        cmp16(CPU.d[0], pc == 0x463b6 ? 11 : 12);
        return resume(26, CPU.z ? 0x463c6 : pc == 0x463b6 ? 0x463be : 0x46414);
    case 0x463c6:
        compare_kind(m68k_read16(unit + ORIGIN), 2);
        return resume(92, CPU.z ? 0x463e0 : 0x46414);
    case 0x463e0:
        CPU.d[0] = lsl32(position_tile(CPU.d[5]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        byte(0, m68k_read8(CPU.a[1] + CPU.d[0] + 2) & 7);
        cmp8(CPU.d[0], m68k_read8(unit + HOUSE));
        return resume(188, CPU.z ? 0x46412 : 0x46414);
    case 0x46412:
        CPU.a[4] = 0;
        return resume(8, 0x46414);
    case 0x46414: case 0x4641c: case 0x46424:
        word(0, target);
        cmp16(CPU.d[0], pc == 0x46414 ? 11 : pc == 0x4641c ? 12 : 6);
        return resume(26, CPU.z ? 0x4642c : pc == 0x46424 ? 0x46460 : pc + 8);
    case 0x4642c:
        m68k_write32(unit + POSITION, CPU.d[5]);
        CPU.d[3] = 0;
        cmp8(m68k_read8(unit + LINKED_UNIT), 9);
        return resume(54, CPU.z ? 0x4643a : 0x4643c);
    case 0x4643a:
        CPU.d[3] = 1;
        flags_logic32(1);
        return resume(8, 0x4643c);
    case 0x4643c:
        slot_word(m68k_read16(unit + ORIGIN));
        push_word(m68k_read16(unit + HIT_POINTS));
        push_long(m68k_read32(unit + POSITION));
        push_word(CPU.d[3]);
        return call(98, 0xa934, 0x46450);
    case 0x46450:
        CPU.a[7] += 8;
        slot_long(unit);
        return call(56, 0x4706a, 0x4645a);
    case 0x4645a:
        result(1);
        return resume(18, 0x468a8);
    case 0x46460:
        word(0, target);
        cmp16(CPU.d[0], 14);
        return resume(26, CPU.z ? 0x46468 : 0x46496);
    case 0x46468:
        slot_word(0xffff);
        CPU.d[0] = (CPU.d[5] >> 24) * 64;
        CPU.d[5] = (CPU.d[5] >> 8) & 255;
        word(0, add16(CPU.d[0], CPU.d[5]));
        push_word(CPU.d[0]);
        return call(146, 0x1ac18, 0x4648c);
    case 0x4648c:
        CPU.a[7] += 14;
        result(1);
        return resume(34, 0x468ac);
    default: abort();
    }
}

/* The warhead uses two pointers into the same list of 17 signed
 * coordinate pairs. Addition of the low component is a long ADD
 * and can carry into the high component. */
static void blast_point(void) {
    uint32_t y = sx16(CPU.d[5]) + sx16(m68k_read16(CPU.a[4]));
    CPU.d[1] = sx16(m68k_read16(CPU.a[5]));
    CPU.d[2] = sx16(CPU.d[4]) + CPU.d[1];
    CPU.d[0] = add32(y << 16, CPU.d[2]);
}

static uint32_t detonate(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x46496:
        cmp16(CPU.d[3], m68k_read16(unit + DISTANCE));
        return resume(22, cond_gt() ? 0x464a6 : 0x4649c);
    case 0x4649c:
        cmp16(CPU.d[3], 12);
        return resume(22, cond_le() ? 0x464a6 : 0x464a2);
    case 0x464a2: case 0x464a6:
        result(pc == 0x464a6);
        return resume(pc == 0x464a6 ? 8 : 18, 0x464a8);
    case 0x464a8:
        move_word(6, CPU.d[0]);
        return resume(14, CPU.z ? 0x46860 : 0x464ae);
    case 0x464ae:
        test_word_bit(info + MOTION_FLAGS, 2);
        return resume(38, CPU.z ? 0x466e4 : 0x464bc);
    case 0x464bc:
        flags_logic8(m68k_read8(unit + FIRE_DELAY));
        return resume(22, CPU.z ? 0x464cc : 0x464c2);
    case 0x464c2:
        cmp8(m68k_read8(unit + OBJECT_TYPE), 20);
        return resume(30, CPU.z ? 0x464cc : 0x46860);
    case 0x464cc:
        cmp8(m68k_read8(unit + OBJECT_TYPE), WARHEAD);
        return resume(30, CPU.z ? 0x464d6 : 0x4655e);
    case 0x464d6:
        word(4, CPU.d[5]);
        CPU.d[5] >>= 16;
        CPU.d[3] = 0;
        result(2);
        CPU.a[4] = BLAST_OFFSETS + 2;
        CPU.a[5] = BLAST_OFFSETS;
        return resume(88, 0x464f2);
    case 0x464f2:
        slot_word(0);
        push_word(200);
        blast_point();
        push_long(CPU.d[0]);
        push_word(m68k_read16(info + EXPLOSION));
        return call(158, 0xa934, 0x46520);
    case 0x46520:
        CPU.a[7] += 8;
        blast_point();
        slot_long(CPU.d[0]);
        return call(128, 0x273ea, 0x46544);
    case 0x46544:
        CPU.a[4] += 4;
        CPU.a[5] += 4;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 17);
        return resume(62, cond_lt() ? 0x464f2 : 0x46550);
    case 0x46550:
        slot_word(14);
        return call(40, 0xa7d8, 0x4655a);
    case 0x4655a:
        return resume(10, 0x466d2);
    case 0x4655e:
        cmp16(m68k_read16(info + EXPLOSION), 0xffff);
        return resume(30, CPU.z ? 0x466d2 : 0x46568);
    case 0x46568:
        word(0, CPU.a[4]);
        cmp16(CPU.d[0], 14);
        return resume(26, CPU.z ? 0x46570 : 0x46598);
    case 0x46570:
        slot_word(0xffff);
        CPU.d[0] = position_tile(CPU.d[5]);
        push_word(CPU.d[0]);
        return call(150, 0x1ac18, 0x46596);
    case 0x46596:
        CPU.a[7] += 2;
        return resume(16, 0x46598);
    case 0x46598:
        test_word_bit(info + MOTION_FLAGS, 1 << 11);
        return resume(38, CPU.z ? 0x46636 : 0x465a6);
    case 0x465a6:
        CPU.d[0] = lsl32(position_tile(m68k_read32(unit + POSITION)), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        CPU.z = !(m68k_read8(CPU.a[1] + CPU.d[0] + 2) & 16);
        return resume(192, CPU.z ? 0x465d6 : 0x46636);
    case 0x465d6:
        CPU.d[0] = position_tile(m68k_read32(unit + POSITION));
        slot_word(CPU.d[0]);
        return call(160, 0x57e6, 0x465fc);
    case 0x465fc:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x46600 : 0x46636);
    case 0x46600: case 0x4664e: case 0x46668:
        slot_word(m68k_read16(unit + ORIGIN));
        push_word(m68k_read16(unit + HIT_POINTS));
        push_long(CPU.d[5]);
        push_word(pc == 0x46600 ? 8 : pc == 0x4664e ? 2 : 3);
        return call(90, 0xa934, pc == 0x46600 ? 0x46614 : pc + 20);
    case 0x46614:
        CPU.a[7] += 8;
        cmp8(m68k_read8(unit + OBJECT_TYPE), SHELL);
        return resume(46, CPU.z ? 0x4661e : 0x46630);
    case 0x4661e:
        cmp8(m68k_read8(unit + OBJECT_TYPE), SHELL);
        return resume(30, CPU.z ? 0x46628 : 0x466d2);
    case 0x46628:
        flags_logic8(m68k_read8(unit + LINKED_UNIT));
        return resume(22, CPU.n ? 0x466d2 : 0x46630);
    case 0x46630: case 0x46662: case 0x4667c:
        if (pc != 0x46630) CPU.a[7] += 8;
        slot_long(CPU.d[5]);
        return resume(pc == 0x46630 ? 22 : 38, 0x466cc);
    case 0x46636:
        byte(0, m68k_read8(unit + OBJECT_TYPE));
        cmp8(CPU.d[0], 19);
        return resume(34, CPU.z ? 0x46668 : 0x46640);
    case 0x46640:
        cmp8(CPU.d[0], 21);
        return resume(22, CPU.z ? 0x46682 : 0x46646);
    case 0x46646:
        cmp8(CPU.d[0], 22);
        return resume(22, CPU.z ? 0x4664e : 0x4664c);
    case 0x4664c:
        return resume(10, 0x4669a);
    case 0x46682:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        slot_word(CPU.d[0]);
        push_long(CPU.d[5]);
        push_word(7);
        return call(80, 0xadbe, 0x46696);
    case 0x46696:
        CPU.a[7] += 6;
        return resume(26, 0x466d2);
    case 0x4669a:
        CPU.d[4] = 0;
        cmp8(m68k_read8(unit + LINKED_UNIT), 9);
        return resume(38, CPU.z ? 0x466a4 : 0x466a6);
    case 0x466a4:
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(8, 0x466a6);
    case 0x466a6:
        slot_long(CPU.d[5]);
        return call(40, 0x47a6, 0x466ae);
    case 0x466ae:
        CPU.d[3] = CPU.d[0];
        slot_word(m68k_read16(unit + ORIGIN));
        push_word(m68k_read16(unit + HIT_POINTS));
        push_long(CPU.d[3]);
        push_word(CPU.d[4]);
        return call(90, 0xa934, 0x466c2);
    case 0x466c2:
        CPU.a[7] += 8;
        cmp16(CPU.d[4], 1);
        return resume(38, CPU.z ? 0x466ca : 0x466d2);
    case 0x466ca:
        slot_long(CPU.d[3]);
        return resume(12, 0x466cc);
    case 0x466cc:
        return call(28, 0x273ea, 0x466d2);
    case 0x466d2:
        slot_long(unit);
        return call(40, 0x4706a, 0x466da);
    case 0x466da:
        move_word(0, CPU.d[6]);
        CPU.a[7] += 12;
        return resume(30, 0x468ac);
    default: abort();
    }
}
/* A ground unit reaching its goal moves the history back by one
 * position. A saboteur checks for another unit and then proximity
 * to its move target before ordinary building entry or bloom handling. */
static uint32_t arrive(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], info = CPU.a[3];
    switch (pc) {
    case 0x466e4:
        test_word_bit(info + MOTION_FLAGS, 64);
        return resume(38, CPU.z ? 0x46860 : 0x466f2);
    case 0x466f2:
        flags_logic32(CPU.d[7]);
        return resume(14, CPU.z ? 0x466f8 : 0x466f6);
    case 0x466f6:
        CPU.d[5] = CPU.d[7];
        flags_logic32(CPU.d[5]);
        return resume(4, 0x466f8);
    case 0x466f8:
        m68k_write32(unit + OLDER, m68k_read32(unit + PREVIOUS));
        m68k_write32(unit + PREVIOUS, m68k_read32(unit + POSITION));
        m68k_write32(unit + DESTINATION, 0);
        test_word_bit(unit + OBJECT_FLAGS, 1 << 10);
        return resume(110, CPU.z ? 0x46732 : 0x46714);
    case 0x46714:
        return call(28, 0x4396, 0x4671a);
    case 0x4671a:
        byte(0, CPU.d[0] & 3);
        flags_logic8(CPU.d[0]);
        return resume(22, CPU.z ? 0x46720 : 0x46732);
    case 0x46720:
        slot_word(0);
        push_word(1);
        push_long(unit);
        return call(68, 0x46ba6, 0x46730);
    case 0x46730:
        CPU.a[7] += 6;
        return resume(16, 0x46732);
    case 0x46732:
        cmp8(m68k_read8(unit + OBJECT_TYPE), SABOTEUR);
        return resume(30, CPU.z ? 0x4673c : 0x467c2);
    case 0x4673c:
        slot_word(CPU.d[4]);
        return call(36, 0x1a934, 0x46744);
    case 0x46744:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x46776 : 0x4674a);
    case 0x4674a:
        cmp32(info, unit);
        return resume(16, CPU.z ? 0x46776 : 0x4674e);
    case 0x4674e: case 0x4679a:
        slot_word(0);
        push_word(500);
        push_long(CPU.d[5]);
        push_word(4);
        return call(82, 0xa934, pc + 20);
    case 0x46762: case 0x467ae:
        CPU.a[7] += 8;
        slot_long(unit);
        return call(56, 0x4706a, pc + 10);
    case 0x4676c: case 0x467b8: case 0x4680c:
        result(1);
        CPU.a[7] += pc == 0x4680c ? 16 : 12;
        return resume(34, 0x468ac);
    case 0x46776:
        flags_logic16(m68k_read16(unit + MOVE_TARGET));
        return resume(22, CPU.z ? 0x467c2 : 0x4677c);
    case 0x4677c:
        slot_word(m68k_read16(unit + MOVE_TARGET));
        return call(44, 0x2e256, 0x46786);
    case 0x46786:
        slot_long(CPU.d[0]);
        push_long(m68k_read32(unit + POSITION));
        return call(66, 0x115ce, 0x46792);
    case 0x46792:
        CPU.a[7] += 4;
        cmp16(CPU.d[0], 32);
        return resume(38, cond_ge() ? 0x467c2 : 0x4679a);
    case 0x467c2:
        slot_word(0);
        push_long(unit);
        return call(54, 0x47f44, 0x467ce);
    case 0x467ce:
        CPU.a[7] += 4;
        slot_word(3);
        push_word(CPU.d[4]);
        return call(66, 0x2e17c, 0x467dc);
    case 0x467dc:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], m68k_read16(unit + MOVE_TARGET));
        return resume(38, CPU.z ? 0x467e4 : 0x467ea);
    case 0x467e4:
        m68k_write16(unit + MOVE_TARGET, 0);
        flags_logic16(0);
        return resume(16, 0x467ea);
    case 0x467ea:
        slot_word(CPU.d[4]);
        return call(36, 0x1a96e, 0x467f2);
    case 0x467f2:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x46816 : 0x467f8);
    case 0x467f8:
        CPU.d[0] = 0;
        m68k_write32(unit + OLDER, 0);
        m68k_write32(unit + PREVIOUS, 0);
        slot_long(info);
        push_long(unit);
        return call(94, 0x48802, 0x4680c);
    case 0x46816:
        cmp8(m68k_read8(unit + OBJECT_TYPE), WORM);
        return resume(30, CPU.z ? 0x46860 : 0x4681e);
    case 0x4681e:
        CPU.d[0] = lsl32(sx16(CPU.d[4]), 2);
        CPU.a[1] = m68k_read32(TILE_MAP);
        word(0, m68k_read16(CPU.a[1] + CPU.d[0]) & 511);
        cmp16(CPU.d[0], m68k_read16(BLOOM));
        return resume(96, CPU.z ? 0x4683a : 0x46860);
    case 0x4683a:
        CPU.a[0] = ORIGINAL_TILES + sx16(CPU.d[4]);
        CPU.d[0] = sx16(CPU.d[4]) << 2;
        CPU.a[1] += CPU.d[0];
        word(2, m68k_read8(CPU.a[0]));
        word(0, add16(m68k_read16(CPU.a[1]) & 0xfe00, CPU.d[2]));
        m68k_write16(CPU.a[1], CPU.d[0]);
        CPU.a[5] = 1;
        return resume(124, 0x46860);
    case 0x46860:
        m68k_write16(unit + DISTANCE, CPU.d[3]);
        m68k_write32(unit + POSITION, CPU.d[5]);
        cmp32(unit, m68k_read32(SELECTED_UNIT));
        return resume(60, CPU.z ? 0x46870 : 0x4687e);
    case 0x46870:
        flags_logic8(m68k_read8(TRACKING_LOCK));
        return resume(26, CPU.z ? 0x46878 : 0x4687e);
    case 0x46878:
        m68k_write32(TRACKED_POSITION, CPU.d[5]);
        flags_logic32(CPU.d[5]);
        return resume(20, 0x4687e);
    case 0x4687e:
        slot_long(unit);
        push_word(1);
        return call(54, 0x19b48, 0x4688a);
    case 0x4688a:
        CPU.a[7] += 2;
        move_word(0, CPU.a[5]);
        return resume(42, CPU.z ? 0x468a6 : 0x46894);
    case 0x46894:
        word(0, sx8(m68k_read8(unit + HOUSE)));
        slot_word(CPU.d[0]);
        push_word(CPU.d[4]);
        return call(62, 0x1ac18, 0x468a4);
    case 0x468a4:
        CPU.a[7] += 2;
        return resume(16, 0x468a6);
    case 0x468a6:
        move_word(0, CPU.d[6]);
        return resume(4, 0x468a8);
    case 0x468a8:
        CPU.a[7] += 12;
        return resume(16, 0x468ac);
    case 0x468ac:
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(100);
    default: abort();
    }
}

native_fn advance_lookup(uint32_t pc) {
    if (pc >= 0x4607c && pc <= 0x461dc) return propose;
    if (pc >= 0x461e4 && pc <= 0x462e4) return collision;
    if (pc >= 0x462f2 && pc <= 0x4648c) return projectile_step;
    if (pc >= 0x46496 && pc <= 0x466da) return detonate;
    if (pc >= 0x466e4 && pc <= 0x468ac) return arrive;
    return NULL;
}
