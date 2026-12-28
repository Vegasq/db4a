/* Speed, bearing and the direct final approach to a move target. */
#include "unit_internal.h"

/* UNIT[26] stops and refreshes. UNIT[27] clamps the signed argument
 * to 0..255, applies a 3/4 factor when flag 9 is set, and returns the
 * integer movement rate produced by the shared setter. */
static uint32_t script_speed(void) {
    switch (m68k_cur_block) {
    case 0x44358:
        push_word(0);
        push_long(m68k_read32(CURRENT_UNIT));
        return call(72, 0x47f44, 0x44368);
    case 0x44368:
        CPU.a[7] += 6;
        push_long(m68k_read32(CURRENT_UNIT));
        push_word(2);
        return call(88, 0x19b48, 0x4437a);
    case 0x4437a:
        CPU.a[7] += 6;
        result(0);
        return return_to_caller(40);
    case 0x44380:
        save(CPU.a[3]);
        save(CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        CPU.a[3] = m68k_read32(CURRENT_UNIT);
        move_word(1, unit_argument(CPU.a[2]));
        return resume(108, cond_le() ? 0x443a2 : 0x4439c);
    case 0x4439c: case 0x443ac:
        result(sx16(CPU.d[1]));
        return resume(18, m68k_cur_block == 0x4439c ? 0x443a4 : 0x443b6);
    case 0x443a2:
        result(0);
        return resume(8, 0x443a4);
    case 0x443a4:
        word(1, CPU.d[0]);
        cmp16(CPU.d[1], 255);
        return resume(26, cond_ge() ? 0x443b2 : 0x443ac);
    case 0x443b2:
        move_word(0, 255);
        return resume(8, 0x443b6);
    case 0x443b6:
        word(1, CPU.d[0]);
        test_word_bit(CPU.a[3] + OBJECT_FLAGS, 0x200);
        return resume(42, CPU.z ? 0x443d4 : 0x443c4);
    case 0x443c4:
        push_word(192);
        push_word(CPU.d[1]);
        return call(52, 0x199d8, 0x443d0);
    case 0x443d0:
        CPU.a[7] += 4;
        move_word(1, CPU.d[0]);
        return resume(20, 0x443d4);
    case 0x443d4:
        CPU.a[0] = m68k_read32(UNIT_TYPE_INFO);
        /* The ROM's unused class comparison precedes the pushes. */
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        push_word(CPU.d[1]);
        push_long(CPU.a[3]);
        return call(92, 0x47f44, 0x443ea);
    case 0x443ea:
        CPU.a[7] += 6;
        word(0, m68k_read8(CPU.a[3] + SPEED));
        flags_logic8(CPU.d[0]);
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* $047F44. Rates below one use a fractional byte and a step of one.
 * Faster rates saturate the fraction and use the integer step. */
static uint32_t set_speed(void) {
    uint32_t unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x47f44:
        save(unit);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        word(1, m68k_read16(CPU.a[7] + 16));
        m68k_write8(CPU.a[2] + SPEED, 0);
        m68k_write8(CPU.a[2] + SPEED_PROGRESS, 0);
        m68k_write8(CPU.a[2] + SPEED_FRACTION, 0);
        flags_logic16(CPU.d[1]);
        return resume(118, CPU.z ? 0x47fae : 0x47f66);
    case 0x47f66:
        cmp16(CPU.d[1], 256);
        return resume(22, CPU.c ? 0x47f6c : 0x47fae);
    case 0x47f6c:
        m68k_write8(unit + REQUESTED_SPEED, CPU.d[1]);
        push_word(CPU.d[1]);
        CPU.a[1] = type_record(unit);
        push_word(m68k_read16(CPU.a[1] + SPEED_FACTOR));
        return call(136, 0x199d8, 0x47f8e);
    case 0x47f8e:
        CPU.a[7] += 4;
        word(3, CPU.d[0] << 4);
        word(1, lsr16(CPU.d[0], 4));
        flags_logic16(CPU.d[1]);
        return resume(66, CPU.z ? 0x47fa2 : 0x47f9c);
    case 0x47f9c:
        move_word(3, 255);
        return resume(18, 0x47fa4);
    case 0x47fa2:
        CPU.d[1] = 1;
        flags_logic32(1);
        return resume(8, 0x47fa4);
    case 0x47fa4:
        m68k_write8(unit + SPEED, CPU.d[1]);
        m68k_write8(unit + SPEED_FRACTION, CPU.d[3]);
        flags_logic8(CPU.d[3]);
        return resume(34, 0x47fb4);
    case 0x47fae:
        m68k_write8(unit + REQUESTED_SPEED, 0);
        flags_logic8(0);
        return resume(16, 0x47fb4);
    case 0x47fb4:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

/* UNIT[6] returns the current heading for an invalid handle. */
static uint32_t target_bearing(void) {
    switch (m68k_cur_block) {
    case 0x44d2e:
        push_long(CPU.d[3]);
        CPU.a[1] = m68k_read32(CPU.a[7] + 8);
        word(3, unit_argument(CPU.a[1]));
        push_word(CPU.d[3]);
        return call(102, 0x2e2fa, 0x44d48);
    case 0x44d48:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x44d6e : 0x44d4e);
    case 0x44d4e:
        push_word(CPU.d[3]);
        return call(38, 0x2e256, 0x44d56);
    case 0x44d56:
        CPU.a[7] += 2;
        push_long(CPU.d[0]);
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        push_long(m68k_read32(CPU.a[0] + POSITION));
        return call(104, 0x115f4, 0x44d6a);
    case 0x44d6a:
        CPU.a[7] += 8;
        return resume(26, 0x44d7a);
    case 0x44d6e:
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        word(0, m68k_read8(CPU.a[0] + BODY_DIRECTION));
        flags_logic8(CPU.d[0]);
        return resume(36, 0x44d7a);
    case 0x44d7a:
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(28);
    default: abort();
    }
}
/* UNIT[22]. D4 holds the current position, D5 the adjusted target
 * and A4 the signed distance. At less than half a tile switch from
 * steering to bounded coordinate steps. Within a quarter tile snap
 * to the target, otherwise rewind the EMC instruction and wait. */
static uint32_t approach(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[3];
    switch (pc) {
    case 0x4442a:
        for (int i = 4; i >= 2; --i) save(CPU.a[i]);
        for (int i = 7; i >= 3; --i) save(CPU.d[i]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 36);
        CPU.a[3] = m68k_read32(CURRENT_UNIT);
        move_word(3, m68k_read16(CPU.a[3] + MOVE_TARGET));
        CPU.d[4] = 0;
        return resume(146, CPU.z ? 0x445dc : 0x44444);
    case 0x44444:
        CPU.d[4] = m68k_read32(unit + POSITION);
        push_word(CPU.d[3]);
        return call(54, 0x2e256, 0x44450);
    case 0x44450:
        CPU.a[7] += 2;
        CPU.d[5] = CPU.d[0];
        push_word(CPU.d[3]);
        return call(58, 0x2e1d0, 0x4445c);
    case 0x4445c:
        CPU.a[7] += 2;
        CPU.a[4] = CPU.a[0];
        result(CPU.a[4]);
        return resume(34, CPU.z ? 0x44482 : 0x44464);
    case 0x44464:
        cmp8(m68k_read8(CPU.a[4] + OBJECT_TYPE), 12);
        return resume(30, CPU.z ? 0x4446c : 0x44474);
    case 0x44474:
        cmp8(m68k_read8(CPU.a[4] + OBJECT_TYPE), 11);
        return resume(30, CPU.z ? 0x4447c : 0x44482);
    case 0x4446c: case 0x4447c:
        CPU.d[5] = add32(CPU.d[5], pc == 0x4446c ? 0x00800100 : 0x00e000e0);
        return resume(pc == 0x4446c ? 34 : 24, 0x44482);
    case 0x44482: case 0x4454c:
        push_long(CPU.d[5]);
        push_long(CPU.d[4]);
        return call(56, pc == 0x44482 ? 0x115ce : 0x115f4, pc + 10);
    case 0x4448c:
        CPU.a[7] += 8;
        CPU.a[4] = sx16(CPU.d[0]);
        cmp16(CPU.d[0], 128);
        return resume(46, cond_ge() ? 0x4454c : 0x4449a);
    case 0x4449a:
        push_word(0);
        push_long(unit);
        return call(56, 0x47f44, 0x444a6);

    /* Near target. Clamp each signed coordinate delta to [-16, 16]. */
    case 0x444a6:
        CPU.a[7] += 6;
        word(3, CPU.d[4]);
        CPU.d[4] >>= 16;
        word(0, CPU.d[5] - CPU.d[3]);
        word(6, CPU.d[0]);
        CPU.d[7] = sub16(CPU.d[5] >> 16, CPU.d[4]);
        cmp16(CPU.d[6], 16);
        return resume(102, cond_le() ? 0x444ce : 0x444ca);
    case 0x444ca: case 0x444ea:
        result(16);
        return resume(18, pc + 8);
    case 0x444da: case 0x444fa:
        result(sx8(-16));
        return resume(18, pc + 8);
    case 0x444ce: case 0x444de: case 0x444ee: case 0x444fe:
        result(sx16(CPU.d[pc < 0x444e2 ? 6 : 7]));
        return resume(8, pc + 4);
    case 0x444d2: case 0x444f2:
        word(pc == 0x444d2 ? 6 : 7, CPU.d[0]);
        cmp16(CPU.d[0], 0xfff0);
        return resume(26, pc + (cond_ge() ? 12 : 8));
    case 0x444e2:
        word(6, CPU.d[0]);
        cmp16(CPU.d[7], 16);
        return resume(26, cond_le() ? 0x444ee : 0x444ea);
    case 0x44502:
        CPU.d[0] = sx16(CPU.d[0]);
        CPU.d[4] = (CPU.d[4] + CPU.d[0]) << 16;
        CPU.d[6] = sx16(CPU.d[6]);
        CPU.d[3] = sx16(CPU.d[3]) + CPU.d[6];
        CPU.d[4] = add32(CPU.d[4], CPU.d[3]);
        m68k_write32(unit + POSITION, CPU.d[4]);
        push_long(unit);
        push_word(2);
        return call(120, 0x19b48, 0x44524);
    case 0x44524:
        CPU.a[7] += 6;
        word(0, CPU.a[4]);
        cmp16(CPU.d[0], 64);
        return resume(42, cond_gt() ? 0x44546 : 0x4452e);
    case 0x4452e:
        m68k_write32(unit + POSITION, CPU.d[5]);
        push_long(unit);
        push_word(2);
        return call(72, 0x19b48, 0x4453e);
    case 0x4453e:
        CPU.a[7] += 6;
        result(1);
        return resume(34, 0x445e8);
    case 0x44546:
        CPU.d[4] = 2;
        flags_logic32(2);
        return resume(18, 0x445dc);

    /* Far target. Request a turn, then scale the distance-based
     * speed by 255 minus the absolute difference in heading. */
    case 0x44556:
        CPU.a[7] += 8;
        word(3, CPU.d[0]);
        result(0);
        push_word(0);
        push_word(0);
        push_word(CPU.d[3]);
        push_long(unit);
        return call(100, 0x47e1c, 0x4456a);
    case 0x4456a:
        CPU.a[7] += 10;
        word(0, m68k_read8(unit + BODY_DIRECTION));
        word(3, sub16(CPU.d[3], CPU.d[0]));
        return resume(46, CPU.n ? 0x44578 : 0x4457a);
    case 0x44578:
        word(3, sub16(0, CPU.d[3]));
        return resume(4, 0x4457a);
    case 0x4457a:
        word(0, CPU.d[3]);
        word(4, asr16(CPU.a[4], 3));
        cmp16(CPU.d[4], 255);
        return resume(48, cond_ge() ? 0x4458e : 0x44588);
    case 0x44588:
        result(sx16(CPU.d[4]));
        return resume(18, 0x44592);
    case 0x4458e:
        move_word(0, 255);
        return resume(8, 0x44592);
    case 0x44592:
        word(4, CPU.d[0]);
        word(3, -CPU.d[3]);
        CPU.d[0] = add32(sx16(CPU.d[3]), 255);
        push_word(CPU.d[0]);
        push_word(CPU.d[4]);
        return call(88, 0x199d8, 0x445aa);
    case 0x445aa:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        push_long(unit);
        return call(68, 0x47f44, 0x445b6);
    case 0x445b6:
        CPU.a[7] += 6;
        CPU.d[0] = 10;
        word(3, asr16(CPU.a[4], 10));
        cmp16(CPU.d[3], 1);
        return resume(64, cond_le() ? 0x445ca : 0x445c4);
    case 0x445c4:
        result(sx16(CPU.d[3]));
        return resume(18, 0x445cc);
    case 0x445ca:
        result(1);
        return resume(8, 0x445cc);
    case 0x445cc:
        word(4, CPU.d[0]);
        push_long(unit);
        push_word(2);
        return call(60, 0x19b48, 0x445da);
    case 0x445da:
        CPU.a[7] += 6;
        return resume(16, 0x445dc);
    case 0x445dc:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x445e6 : 0x445e0);
    case 0x445e0:
        CPU.a[1] = CPU.a[2] - 2;
        m68k_write16(CPU.a[1], CPU.d[4]);
        m68k_write32(CPU.a[2], sub32(m68k_read32(CPU.a[2]), 2));
        return resume(38, 0x445e6);
    case 0x445e6:
        result(0);
        return resume(8, 0x445e8);
    case 0x445e8:
        for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 4; ++i) CPU.a[i] = restore();
        return return_to_caller(92);
    default: abort();
    }
}

native_fn approach_lookup(uint32_t pc) {
    if (pc >= 0x44358 && pc <= 0x443ea) return script_speed;
    if (pc >= 0x4442a && pc <= 0x445e8) return approach;
    if (pc >= 0x44d2e && pc <= 0x44d7a) return target_bearing;
    if (pc >= 0x47f44 && pc <= 0x47fb4) return set_speed;
    return NULL;
}
