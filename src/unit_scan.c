/* UNIT[28] list searches. A2 is the attacker, A3 the candidate, A4 the
 * best object. The range checks use 8.8 coordinates. Mode 1 measures
 * from the attacker, mode 2 from the origin at twice the range. */
#include "unit_internal.h"

enum { NEXT_BUILDING = 0x10848, NEXT_UNIT = 0x4752a };

static void start_scan(unsigned mode_reg) {
    uint32_t sp = CPU.a[7];
    for (int r = 5; r >= 2; r--) save(CPU.a[r]);
    for (int r = 7; r >= 3; r--) save(CPU.d[r]);
    CPU.a[7] -= 16;
    CPU.a[2] = m68k_read32(sp + 4);
    word(mode_reg, m68k_read16(sp + 8));
}

static uint32_t end_scan(void) {
    CPU.a[7] += 16;
    for (int r = 3; r <= 7; r++) CPU.d[r] = restore();
    for (int r = 2; r <= 5; r++) CPU.a[r] = restore();
    return return_to_caller(116);
}

static void select_side(void) {
    slot_word(m68k_read16(PLAYER_HOUSE));
    word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
    push_word(CPU.d[0]);
}

/* $01072C. D4 is the current best score, D5 the origin, D6 the mode
 * and D7 the range. Equal scores replace the earlier building. */
static uint32_t scan_buildings(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    switch (pc) {
    case 0x1072c:
        start_scan(6);
        result(CPU.a[2]);
        return resume(142, CPU.z ? 0x10740 : 0x10746);
    case 0x10740:
        CPU.a[0] = 0;
        return resume(18, 0x10862);
    case 0x10746:
        CPU.d[4] = CPU.a[4] = 0;
        slot_word(m68k_read16(CPU.a[2] + ORIGIN));
        return call(60, 0x2e256, 0x10754);
    case 0x10754:
        CPU.d[5] = CPU.d[0];
        CPU.a[1] = type_record(CPU.a[2]);
        word(7, lsl16(m68k_read16(CPU.a[1] + RANGE), 8));
        select_side();
        return call(172, 0x23720, 0x10782);
    case 0x10782:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        return call(52, 0x206da, 0x1078c);
    case 0x1078c:
        CPU.a[3] = CPU.a[0];
        CPU.a[5] = BUILDING_TYPES;
        m68k_write32(sp + 12, 0x6b930);
        CPU.d[0] = add32(sx16(CPU.d[7]), sx16(CPU.d[7]));
        m68k_write32(sp + 8, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(90, 0x10854);
    case 0x107aa:
        slot_word(m68k_read16(CPU.a[3] + 0x60));
        return call(44, 0x20688, 0x107b4);
    case 0x107b4:
        m68k_write16(sp + 6, CPU.d[0]);
        move_word(0, CPU.d[6]);
        return resume(26, CPU.z ? 0x10834 : 0x107bc);
    case 0x107bc:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x107d0 : 0x107c2);
    case 0x107c2:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x10802 : 0x107c8);
    case 0x107c8:
        cmp16(CPU.d[0], 4);
        return resume(22, CPU.z ? 0x10834 : 0x107ce);
    case 0x107ce:
        return resume(10, NEXT_BUILDING);
    case 0x107d0: case 0x10802: {
        bool from_unit = pc == 0x107d0;
        uint32_t type = sx8(m68k_read8(CPU.a[3] + OBJECT_TYPE));
        uint32_t info = m68k_read32(CPU.a[5] + type * 4);
        word(0, m68k_read16(info + 0x3c) << 2);
        CPU.a[1] = m68k_read32(sp + 12);
        uint32_t offset = m68k_read32(CPU.a[1] + sx16(CPU.d[0]));
        CPU.d[3] = add32(m68k_read32(CPU.a[3] + POSITION), offset);
        slot_long(CPU.d[3]);
        push_long(from_unit ? m68k_read32(CPU.a[2] + POSITION) : CPU.d[5]);
        return call(from_unit ? 194 : 182, 0x115ce, from_unit ? 0x107fa : 0x1082a);
    }
    case 0x107fa:
        CPU.a[7] += 4;
        cmp16(CPU.d[0], CPU.d[7]);
        return resume(30, cond_gt() ? NEXT_BUILDING : 0x10800);
    case 0x10800:
        return resume(10, 0x10834);
    case 0x1082a:
        CPU.a[7] += 4;
        CPU.d[0] = sx16(CPU.d[0]);
        cmp32(CPU.d[0], m68k_read32(CPU.a[7] + 8));
        return resume(48, cond_gt() ? NEXT_BUILDING : 0x10834);
    case 0x10834:
        slot_long(CPU.a[3]);
        push_long(CPU.a[2]);
        return call(50, 0x10688, 0x1083c);
    case 0x1083c:
        CPU.a[7] += 4;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], CPU.d[4]);
        return resume(34, cond_lt() ? NEXT_BUILDING : 0x10844);
    case 0x10844:
        CPU.a[4] = CPU.a[3];
        move_word(4, CPU.d[3]);
        return resume(8, NEXT_BUILDING);
    case NEXT_BUILDING:
        slot_word(m68k_read16(sp + 6));
        return call(44, 0x206e8, 0x10852);
    case 0x10852:
        CPU.a[3] = CPU.a[0];
        return resume(4, 0x10854);
    case 0x10854:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x1085a : 0x107aa);
    case 0x1085a:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x1085e : 0x10860);
    case 0x1085e:
        CPU.a[4] = 0;
        return resume(8, 0x10860);
    case 0x10860:
        CPU.a[0] = CPU.a[4];
        return resume(4, 0x10862);
    case 0x10862:
        return end_scan();
    default: abort();
    }
}

/* $04730C uses D3 for mode, D5 for best score, D6 for origin and D7
 * for range. Capture the next link before filtering this candidate. */
static uint32_t scan_units(void) {
    uint32_t pc = m68k_cur_block, sp = CPU.a[7];
    switch (pc) {
    case 0x4730c:
        start_scan(3);
        CPU.d[5] = CPU.a[4] = 0;
        cmp32(CPU.a[2], 0);
        return resume(160, CPU.z ? 0x47324 : 0x4732a);
    case 0x47324:
        CPU.a[0] = 0;
        return resume(18, 0x47544);
    case 0x4732a:
        flags_logic16(m68k_read16(CPU.a[2] + ORIGIN));
        return resume(22, CPU.z ? 0x47330 : 0x47362);
    case 0x47330:
        CPU.d[6] = m68k_read32(CPU.a[2] + POSITION);
        slot_word(3);
        CPU.d[0] = position_tile(CPU.d[6]);
        push_word(CPU.d[0]);
        return call(166, 0x2e17c, 0x4735a);
    case 0x4735a:
        CPU.a[7] += 2;
        m68k_write16(CPU.a[2] + ORIGIN, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(38, 0x4736e);
    case 0x47362:
        slot_word(m68k_read16(CPU.a[2] + ORIGIN));
        return call(44, 0x2e256, 0x4736c);
    case 0x4736c:
        CPU.d[6] = CPU.d[0];
        flags_logic32(CPU.d[6]);
        return resume(4, 0x4736e);
    case 0x4736e:
        CPU.a[1] = type_record(CPU.a[2]);
        word(7, lsl16(m68k_read16(CPU.a[1] + RANGE), 8));
        CPU.a[0] = type_record(CPU.a[2]);
        word(0, m68k_read16(CPU.a[0] + TYPE_FLAGS) & 0x1000);
        m68k_write16(sp + 6, CPU.d[0]);
        cmp16(CPU.d[3], 2);
        return resume(220, CPU.z ? 0x473aa : 0x473ac);
    case 0x473aa:
        word(7, add16(CPU.d[7], CPU.d[7]));
        return resume(4, 0x473ac);
    case 0x473ac:
        word(2, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        CPU.d[0] = lsl16(1, CPU.d[2] & 63);
        m68k_write16(sp + 8, CPU.d[0]);
        select_side();
        return call(124, 0x23720, 0x473ce);
    case 0x473ce:
        CPU.a[7] += 2;
        slot_word(CPU.d[0]);
        return call(52, 0x20708, 0x473d8);
    case 0x473d8:
        CPU.a[3] = CPU.a[0];
        m68k_write32(sp + 12, UNIT_TYPES);
        flags_logic32(UNIT_TYPES);
        return resume(38, 0x47536);
    case 0x473e6:
        slot_word(m68k_read16(CPU.a[3] + 0x4c));
        return call(44, 0x20688, 0x473f0);
    case 0x473f0:
        m68k_write16(sp + 4, CPU.d[0]);
        move_word(0, m68k_read8(CPU.a[3] + VISIBILITY) & m68k_read16(sp + 8));
        return resume(50, CPU.z ? NEXT_UNIT : 0x47402);
    case 0x47402:
        test_word_bit(CPU.a[3] + OBJECT_FLAGS, 2);
        return resume(38, CPU.z ? NEXT_UNIT : 0x47410);
    case 0x47410:
        CPU.d[0] = position_tile(m68k_read32(CPU.a[3] + POSITION));
        slot_word(CPU.d[0]);
        return call(160, 0x5798, 0x47436);
    case 0x47436:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? NEXT_UNIT : 0x4743c);
    case 0x4743c:
        word(0, lsl16(sx8(m68k_read8(CPU.a[3] + OBJECT_TYPE)), 2));
        CPU.a[5] = m68k_read32(m68k_read32(sp + 12) + sx16(CPU.d[0]));
        word(4, m68k_read16(CPU.a[5] + MOVEMENT_CLASS));
        cmp16(CPU.d[4], 4);
        return resume(98, CPU.z ? 0x47456 : 0x47462);
    case 0x47456:
        return resume(10, CPU.z ? 0x4745a : NEXT_UNIT);
    case 0x4745a:
        flags_logic16(m68k_read16(sp + 6));
        return resume(22, CPU.z ? NEXT_UNIT : 0x47462);
    case 0x47462:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x474a2 : 0x47466);
    case 0x47466:
        cmp16(CPU.d[3], 4);
        return resume(22, CPU.z ? 0x474a2 : 0x4746c);
    case 0x4746c:
        cmp16(CPU.d[3], 1);
        return resume(22, CPU.z ? 0x47472 : 0x47486);
    case 0x47472: case 0x474a2:
        slot_long(m68k_read32(CPU.a[3] + POSITION));
        push_long(m68k_read32(CPU.a[2] + POSITION));
        return call(78, pc == 0x47472 ? 0x115ce : 0x115c2, pc + 14);
    case 0x47480:
        CPU.a[7] += 4;
        cmp16(CPU.d[0], CPU.d[7]);
        return resume(30, cond_le() ? 0x474a2 : 0x47486);
    case 0x47486:
        cmp16(CPU.d[3], 2);
        return resume(22, CPU.z ? 0x4748e : NEXT_UNIT);
    case 0x4748e:
        slot_long(m68k_read32(CPU.a[3] + POSITION));
        push_long(CPU.d[6]);
        return call(66, 0x115ce, 0x4749a);
    case 0x4749a:
        CPU.a[7] += 4;
        cmp16(CPU.d[0], CPU.d[7]);
        return resume(30, cond_gt() ? NEXT_UNIT : 0x474a2);
    case 0x474b0:
        CPU.a[7] += 4;
        m68k_write16(CPU.a[7] + 10, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(38, CPU.z ? NEXT_UNIT : 0x474b8);
    default: abort();
    }
}

/* $0474E8 passes the boolean from the range comparison as a tile
 * number to $005798. Both 0 and 1 are outside the observed map bounds.
 * Preserve the alternate score path and the strict first-wins tie. */
static uint32_t rank_candidate(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0x474b8:
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        return resume(134, CPU.z ? 0x474e6 : 0x474d8);
    case 0x474d8:
        word(0, m68k_read16(sp + 10));
        cmp16(CPU.d[0], m68k_read16(CPU.a[5] + RANGE));
        return resume(34, cond_gt() ? 0x474e6 : 0x474e2);
    case 0x474e2: case 0x474e6:
        result(m68k_cur_block == 0x474e2);
        return resume(CPU.z ? 8 : 18, 0x474e8);
    case 0x474e8:
        slot_word(CPU.d[0]);
        return call(36, 0x5798, 0x474f0);
    case 0x474f0:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x474f4 : 0x474f8);
    case 0x474f4:
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(18, 0x47522);
    case 0x474f8:
        word(4, target_value(CPU.a[5]));
        word(0, m68k_read16(sp + 10));
        move_word(1, CPU.d[4]);
        return call(68, 0x49be8, 0x4750c);
    case 0x4750c:
        word(4, add16(CPU.d[1], 1));
        cmp16(CPU.d[4], 32000);
        return resume(34, cond_le() ? 0x4751c : 0x47516);
    case 0x47516:
        move_word(0, 32000);
        return resume(18, 0x47520);
    case 0x4751c:
        result(sx16(CPU.d[4]));
        return resume(8, 0x47520);
    case 0x47520:
        move_word(4, CPU.d[0]);
        return resume(4, 0x47522);
    case 0x47522:
        cmp16(CPU.d[4], CPU.d[5]);
        return resume(14, cond_le() ? NEXT_UNIT : 0x47526);
    case 0x47526:
        CPU.a[4] = CPU.a[3];
        move_word(5, CPU.d[4]);
        return resume(8, NEXT_UNIT);
    case NEXT_UNIT:
        slot_word(m68k_read16(sp + 4));
        return call(44, 0x20716, 0x47534);
    case 0x47534:
        CPU.a[3] = CPU.a[0];
        return resume(4, 0x47536);
    case 0x47536:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x4753c : 0x473e6);
    case 0x4753c:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x47540 : 0x47542);
    case 0x47540:
        CPU.a[4] = 0;
        return resume(8, 0x47542);
    case 0x47542:
        CPU.a[0] = CPU.a[4];
        return resume(4, 0x47544);
    case 0x47544:
        return end_scan();
    default: abort();
    }
}

/* UNIT[54] uses a separate scan. Only exposed targets on terrain
 * with a nonzero word at +10 are scored. A moving or firing target
 * weighs four times as much. The closest two distance bands double
 * the result, and ties favor the last candidate in the active list. */
static uint32_t worm_score(void) {
    uint32_t source = CPU.a[2], target = CPU.a[3];
    switch (m68k_cur_block) {
    case 0x4754e:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        CPU.a[3] = m68k_read32(CPU.a[7] + 28);
        CPU.d[0] = CPU.d[3] = 0;
        cmp32(CPU.a[2], 0);
        return resume(112, CPU.z ? 0x47566 : 0x47562);
    case 0x47562:
        cmp32(target, CPU.d[0]);
        return resume(16, CPU.z ? 0x47566 : 0x4756c);
    case 0x47566:
        result(0);
        return resume(18, 0x4764a);
    case 0x4756c:
        CPU.d[0] = position_tile(m68k_read32(target + POSITION));
        push_word(CPU.d[0]);
        return call(162, 0x1afe6, 0x47592);
    case 0x47592:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x47648 : 0x4759a);
    case 0x4759a:
        CPU.a[4] = type_record(target);
        CPU.d[3] = 0;
        CPU.d[0] = position_tile(m68k_read32(target + POSITION));
        push_word(CPU.d[0]);
        return call(238, 0x57e6, 0x475d4);
    case 0x475d4:
        CPU.a[7] += 2;
        CPU.a[1] = TERRAIN_INFO + 10;
        word(2, lsl16(CPU.d[0], 2));
        word(0, sub16(lsl16(CPU.d[2], 3), CPU.d[2]));
        flags_logic16(m68k_read16(CPU.a[1] + sx16(CPU.d[0])));
        return resume(96, CPU.z ? 0x47648 : 0x475ea);
    case 0x475ea:
        move_word(0, m68k_read16(CPU.a[4] + MOVEMENT_CLASS));
        return resume(22, CPU.z ? 0x4760a : 0x475f0);
    case 0x475f0: case 0x475f6:
        cmp16(CPU.d[0], m68k_cur_block == 0x475f0 ? 1 : 2);
        return resume(22, CPU.z ? 0x47604 : m68k_cur_block + 6);
    case 0x475fc:
        cmp16(CPU.d[0], 3);
        return resume(22, CPU.z ? 0x4760e : 0x47602);
    case 0x47602:
        return resume(10, 0x47614);
    case 0x47604: case 0x4760e:
        move_word(3, m68k_cur_block == 0x47604 ? 1000 : 5000);
        return resume(18, 0x47616);
    case 0x4760a: case 0x47614:
        CPU.d[3] = m68k_cur_block == 0x4760a ? 100 : 0;
        flags_logic32(CPU.d[3]);
        return resume(m68k_cur_block == 0x4760a ? 18 : 8, 0x47616);
    case 0x47616:
        flags_logic8(m68k_read8(target + SPEED));
        return resume(22, CPU.z ? 0x4761c : 0x47622);
    case 0x4761c:
        flags_logic8(m68k_read8(target + FIRE_DELAY));
        return resume(22, CPU.z ? 0x47624 : 0x47622);
    case 0x47622:
        word(3, lsl16(CPU.d[3], 2));
        return resume(14, 0x47624);
    case 0x47624:
        push_long(m68k_read32(target + POSITION));
        push_long(m68k_read32(source + POSITION));
        return call(80, 0x115c2, 0x47632);
    case 0x47632:
        CPU.a[7] += 8;
        move_word(4, CPU.d[0]);
        return resume(30, CPU.z ? 0x47640 : 0x47638);
    case 0x47638:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x47640 : 0x4763c);
    case 0x4763c: {
        int n = (int16_t)CPU.d[3], distance = (int16_t)CPU.d[4];
        CPU.d[3] = sx16(n);
        flags_logic32(CPU.d[3]);
        if (!distance) m68k_div_by_zero();
        else if (n == -32768 && distance == -1) {
            CPU.v = CPU.n = 1;
            CPU.c = CPU.z = 0;
        } else {
            CPU.d[3] = ((uint32_t)(n % distance) << 16) | (uint16_t)(n / distance);
            flags_logic16(CPU.d[3]);
        }
        return resume(162, 0x47640);
    }
    case 0x47640:
        cmp16(CPU.d[4], 2);
        return resume(22, cond_ge() ? 0x47648 : 0x47646);
    case 0x47646:
        word(3, add16(CPU.d[3], CPU.d[3]));
        return resume(4, 0x47648);
    case 0x47648:
        move_word(0, CPU.d[3]);
        return resume(4, 0x4764a);
    case 0x4764a:
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

static uint32_t worm_scan(void) {
    uint32_t frame = CPU.a[6];
    switch (m68k_cur_block) {
    case 0x47650:
        save(frame);
        CPU.a[6] = frame = CPU.a[7];
        CPU.a[7] -= 32;
        m68k_write32(frame - 20, CPU.d[3]);
        m68k_write32(frame - 16, CPU.d[4]);
        for (int i = 2; i <= 4; ++i) m68k_write32(frame - 12 + (i-2)*4, CPU.a[i]);
        CPU.a[2] = m68k_read32(frame + 8);
        CPU.d[4] = CPU.a[4] = 0;
        CPU.d[0] = UINT32_MAX;
        slot_word(CPU.d[0]);
        push_word(CPU.d[0]);
        save(frame - 26);
        return call(182, 0x4321c, 0x47672);
    case 0x47672:
        CPU.a[7] += 6;
        return resume(26, 0x47696);
    case 0x47676:
        slot_long(CPU.a[3]);
        push_long(CPU.a[2]);
        return call(50, 0x4754e, 0x4767e);
    case 0x4767e:
        CPU.a[7] += 4;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], CPU.d[4]);
        return resume(34, cond_lt() ? 0x4768a : 0x47686);
    case 0x47686:
        CPU.a[4] = CPU.a[3];
        move_word(4, CPU.d[3]);
        return resume(8, 0x4768a);
    case 0x4768a:
        CPU.a[0] = frame - 26;
        slot_long(CPU.a[0]);
        return call(56, 0x43246, 0x47696);
    case 0x47696:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x4769c : 0x47676);
    case 0x4769c:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x476a0 : 0x476a2);
    case 0x476a0:
        CPU.a[4] = 0;
        return resume(8, 0x476a2);
    case 0x476a2:
        CPU.a[0] = CPU.a[4];
        CPU.d[3] = m68k_read32(frame - 20);
        CPU.d[4] = m68k_read32(frame - 16);
        for (int i = 2; i <= 4; ++i) CPU.a[i] = m68k_read32(frame - 12 + (i-2)*4);
        CPU.a[7] = frame;
        CPU.a[6] = restore();
        return return_to_caller(84);
    default: abort();
    }
}

native_fn scan_lookup(uint32_t pc) {
    if (pc >= 0x4754e && pc <= 0x4764a) return worm_score;
    if (pc >= 0x47650 && pc <= 0x476a2) return worm_scan;
    if (pc >= 0x1072c && pc <= 0x10862) return scan_buildings;
    if (pc >= 0x4730c && pc <= 0x474b0) return scan_units;
    if (pc >= 0x474b8 && pc <= 0x47544) return rank_candidate;
    return NULL;
}
