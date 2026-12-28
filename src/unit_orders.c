/* Change actions, queue a pending order and start its script. */
#include "unit_internal.h"

/* UNIT[1] honours an already queued order for player action 5.
 * UNIT[10] uses the type's default action. */
static uint32_t request_action(void) {
    switch (m68k_cur_block) {
    case 0x44f2e:
        push_long(CPU.a[2]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 8);
        word(1, unit_argument(CPU.a[2]));
        CPU.a[0] = m68k_read32(CURRENT_UNIT);
        word(0, sx8(m68k_read8(CPU.a[0] + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(126, CPU.z ? 0x44f54 : 0x44f64);
    case 0x44f54:
        cmp16(CPU.d[1], 5);
        return resume(22, CPU.z ? 0x44f5a : 0x44f64);
    case 0x44f5a:
        cmp8(m68k_read8(CPU.a[0] + PENDING_ACTION), 0xff);
        return resume(30, CPU.z ? 0x44f64 : 0x44f62);
    case 0x44f62:
        return resume(10, 0x44f72);
    case 0x44f64:
        push_word(CPU.d[1]);
        push_long(m68k_read32(CURRENT_UNIT));
        return call(64, 0x436a0, 0x44f70);
    case 0x44f70:
        CPU.a[7] += 6;
        return resume(16, 0x44f72);
    case 0x44f72:
        result(0);
        CPU.a[2] = restore();
        return return_to_caller(36);
    case 0x44f78:
        CPU.a[0] = m68k_read32(UNIT_TYPE_INFO);
        push_word(m68k_read16(CPU.a[0] + 0x28));
        push_long(m68k_read32(CURRENT_UNIT));
        return call(92, 0x436a0, 0x44f8c);
    case 0x44f8c:
        CPU.a[7] += 6;
        result(0);
        return return_to_caller(40);
    default: abort();
    }
}

/* $0436A0. Actions 10 and 13 lock the current unit. The 12-byte
 * action table decides whether to defer until the destination clears
 * (0), start immediately (1), or ignore the request. The script entry
 * comes from the unit type. Variable 0 holds the new action. */
static uint32_t set_action(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2];
    switch (pc) {
    case 0x436a0:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        word(3, m68k_read16(CPU.a[7] + 20));
        result(CPU.a[2]);
        return resume(78, CPU.z ? 0x436b0 : 0x436b4);
    case 0x436b0: case 0x436ce: case 0x43732:
        return resume(10, 0x4377e);
    case 0x436b4: case 0x436be:
        cmp8(m68k_read8(unit + ACTION), pc == 0x436b4 ? 13 : 10);
        return resume(30, CPU.z ? 0x4377e : pc + 10);
    case 0x436c8:
        cmp16(CPU.d[3], 0xffff);
        return resume(22, CPU.z ? 0x436ce : 0x436d2);
    case 0x436d2:
        cmp8(m68k_read8(unit + HOUSE), 3);
        return resume(30, CPU.z ? 0x436da : 0x436e2);
    case 0x436da:
        cmp16(CPU.d[3], 3);
        return resume(22, CPU.z ? 0x436e0 : 0x436e2);
    case 0x436e0:
        CPU.d[3] = 11;
        flags_logic32(11);
        return resume(8, 0x436e2);
    case 0x436e2:
        cmp8(m68k_read8(unit + OBJECT_TYPE), HARVESTER);
        return resume(30, CPU.z ? 0x436ea : 0x43716);
    case 0x436ea: case 0x4370c:
        push_long(unit);
        return call(42, pc == 0x436ea ? 0x23df2 : 0x23e04, pc + 8);
    case 0x436f2:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        return call(54, 0x2e1d0, 0x436fc);
    case 0x436fc:
        CPU.a[7] += 2;
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(34, CPU.z ? 0x43716 : 0x43704);
    case 0x43704:
        cmp8(m68k_read8(CPU.a[3] + OBJECT_TYPE), 12);
        return resume(30, CPU.z ? 0x4370c : 0x43716);
    case 0x43714:
        CPU.a[7] += 4;
        return resume(16, 0x43716);
    case 0x43716: {
        CPU.a[0] = 0x6cef8;
        word(2, CPU.d[3] * 4);
        uint16_t offset = add16(CPU.d[2] * 2, CPU.d[2]);
        move_word(0, m68k_read16(CPU.a[0] + sx16(offset)));
        return resume(74, CPU.z ? 0x43734 : 0x4372c);
    }
    case 0x4372c:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x43740 : 0x43732);
    case 0x43734:
        flags_logic32(m68k_read32(unit + DESTINATION));
        return resume(26, CPU.z ? 0x43740 : 0x4373a);
    case 0x4373a:
        m68k_write8(unit + PENDING_ACTION, CPU.d[3]);
        flags_logic8(CPU.d[3]);
        return resume(22, 0x4377e);
    case 0x43740:
        m68k_write8(unit + ACTION, CPU.d[3]);
        m68k_write8(unit + PENDING_ACTION, 0xff);
        result(0);
        m68k_write32(unit + DESTINATION, 0);
        m68k_write16(unit + 0x14, 0);
        save(0xffc1b0);
        save(unit + 0x16);
        return call(144, 0x16e78, 0x43764);
    case 0x43764:
        CPU.a[7] += 8;
        m68k_write16(unit + 0x22, CPU.d[3]);
        word(0, sx8(m68k_read8(unit + OBJECT_TYPE)));
        push_word(CPU.d[0]);
        save(unit + 0x16);
        return call(106, 0x16e9c, 0x4377c);
    case 0x4377c:
        CPU.a[7] += 6;
        return resume(16, 0x4377e);
    case 0x4377e:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* UNIT[25] sets the destination if empty or if type bit 15 permits
 * replacement, then requests the bearing to that position. */
static uint32_t steer_to_target(void) {
    switch (m68k_cur_block) {
    case 0x44f92:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        CPU.a[3] = m68k_read32(CURRENT_UNIT);
        word(3, unit_argument(CPU.a[2]));
        push_word(CPU.d[3]);
        return call(144, 0x2e2fa, 0x44fb4);
    case 0x44fb4:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x45004 : 0x44fba);
    case 0x44fba:
        flags_logic32(m68k_read32(CPU.a[3] + DESTINATION));
        return resume(26, CPU.z ? 0x44fd2 : 0x44fc0);
    case 0x44fc0:
        CPU.a[0] = m68k_read32(UNIT_TYPE_INFO);
        test_word_bit(CPU.a[0] + 0x38, 0x8000);
        return resume(58, CPU.z ? 0x44fe0 : 0x44fd2);
    case 0x44fd2:
        push_word(CPU.d[3]);
        return call(38, 0x2e256, 0x44fda);
    case 0x44fda:
        CPU.a[7] += 2;
        m68k_write32(CPU.a[3] + DESTINATION, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(32, 0x44fe0);
    case 0x44fe0:
        result(0);
        push_word(0);
        push_word(0);
        push_long(m68k_read32(CPU.a[3] + DESTINATION));
        push_long(m68k_read32(CPU.a[3] + POSITION));
        return call(108, 0x115f4, 0x44ff4);
    case 0x44ff4:
        CPU.a[7] += 8;
        push_word(CPU.d[0]);
        push_long(CPU.a[3]);
        return call(68, 0x47e1c, 0x45000);
    case 0x45000:
        CPU.a[7] += 10;
        return resume(16, 0x45004);
    case 0x45004:
        result(0);
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn orders_lookup(uint32_t pc) {
    if (pc >= 0x436a0 && pc <= 0x4377e) return set_action;
    if (pc >= 0x44f2e && pc <= 0x44f8c) return request_action;
    if (pc >= 0x44f92 && pc <= 0x45004) return steer_to_target;
    return NULL;
}
