/* Script queries and unit removal effects. World services outside this
 * module still run at their real guest addresses. */
#include "unit_internal.h"

/* UNIT[41]. Cache an unsuccessful range-32 search in flag 5 of the
 * second word. A nonzero result is a tile index, returned as a handle. */
static uint32_t find_resource(void) {
    switch (m68k_cur_block) {
    case 0x112f2:
        save(CPU.a[2]);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(SCRIPT_OBJECT);
        test_word_bit(CPU.a[2] + OBJECT_FLAGS2, 32);
        return resume(86, CPU.z ? 0x11308 : 0x11350);
    case 0x11308:
        push_word(m68k_read16(CPU.a[2] + OBJECT_ID));
        push_word(32);
        CPU.d[0] = position_tile(m68k_read32(CPU.a[2] + POSITION));
        push_word(CPU.d[0]);
        return call(190, 0x1a146, 0x11334);
    case 0x11334:
        CPU.a[7] += 6;
        move_word(3, CPU.d[0]);
        return resume(30, CPU.z ? 0x1134a : 0x1133a);
    case 0x1133a:
        push_word(3);
        push_word(CPU.d[3]);
        return call(52, 0x2e17c, 0x11346);
    case 0x11346:
        CPU.a[7] += 4;
        return resume(26, 0x11352);
    case 0x1134a: {
        uint32_t addr = CPU.a[2] + OBJECT_FLAGS2 + 1;
        uint8_t flags = m68k_read8(addr);
        CPU.z = !(flags & 32);
        m68k_write8(addr, flags | 32);
        return resume(20, 0x11350);
    }
    case 0x11350:
        result(0);
        return resume(8, 0x11352);
    case 0x11352:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

/* UNIT[4]. Choose a visual effect and sound by the script variable
 * at +24 and the type word at +4C. The first pair ignores the house. */
static uint32_t play_effect(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x45808:
        push_long(CPU.a[2]);
        CPU.a[2] = m68k_read32(CURRENT_UNIT);
        cmp16(m68k_read16(CPU.a[2] + 0x24), 1);
        return resume(64, CPU.z ? 0x45818 : 0x45842);
    case 0x45818: case 0x45842: {
        unsigned reg = pc == 0x45818 ? 0 : 1;
        CPU.d[1] = reg ? 21 : 23;
        CPU.a[reg] = m68k_read32(UNIT_TYPE_INFO);
        cmp16(m68k_read16(CPU.a[reg] + 0x4c), 3);
        return resume(58, pc + (CPU.z ? 16 : 18));
    }
    case 0x45828: case 0x45852:
        CPU.d[1] = pc == 0x45828 ? 22 : 20;
        flags_logic32(CPU.d[1]);
        return resume(8, pc + 2);
    case 0x4582a: case 0x45854: {
        bool neutral = pc == 0x4582a;
        if (!neutral) word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        push_word(neutral ? 0 : CPU.d[0]);
        push_long(m68k_read32(CPU.a[2] + POSITION));
        push_word(CPU.d[1]);
        return call(neutral ? 78 : 90, 0xaeda, neutral ? 0x4583a : 0x45868);
    }
    case 0x4583a: case 0x45868:
        CPU.a[7] += 8;
        push_word(pc == 0x4583a ? 35 : 30);
        return resume(pc == 0x4583a ? 40 : 30, 0x4586e);
    case 0x4586e:
        return call(28, 0xa7d8, 0x45874);
    case 0x45874:
        CPU.a[7] += 2;
        result(1);
        CPU.a[2] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

/* $004362 marks the record addressed by a signed short pointer.
 * $0043D6 clears the same bit after a successful placement. */
static uint32_t mark_record(void) {
    switch (m68k_cur_block) {
    case 0x4362: case 0x43d6:
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(22, m68k_cur_block + (CPU.z ? 14 : 6));
    case 0x4368: case 0x43dc: {
        bool set = m68k_cur_block == 0x4368;
        CPU.a[0] = sx16(CPU.d[0]);
        uint8_t flags = m68k_read8(CPU.a[0] + 7);
        CPU.z = !(flags & 128);
        m68k_write8(CPU.a[0] + 7, set ? flags | 128 : flags & 127);
        return resume(set ? 24 : 26, m68k_cur_block + 8);
    }
    case 0x4370: case 0x43e4:
        return return_to_caller(16);
    default: abort();
    }
}

/* UNIT[15]. Ignore movement class 4 for the destruction statistics.
 * Other units count at least one point. The player's loss is bounded
 * by the current score. Type 6 also emits two position-based effects. */
static uint32_t destroy_unit(void) {
    enum { SCORE = 0xffc05e, LOST = 0xffc096, DESTROYED = 0xffc098 };
    uint32_t unit = CPU.a[2];
    switch (m68k_cur_block) {
    case 0x445ee:
        save(unit);
        save(CPU.d[3]);
        CPU.a[2] = m68k_read32(CURRENT_UNIT);
        push_word(m68k_read16(CPU.a[2] + 0x10));
        return call(94, 0x4362, 0x44602);
    case 0x44602:
        CPU.a[7] += 2;
        CPU.a[1] = m68k_read32(UNIT_TYPE_INFO);
        cmp16(m68k_read16(CPU.a[1] + MOVEMENT_CLASS), 4);
        return resume(66, CPU.z ? 0x44674 : 0x44612);
    case 0x44612: {
        CPU.a[0] = type_record(unit);
        int value = (int16_t)m68k_read16(CPU.a[0] + 0x16);
        CPU.d[3] = ((uint32_t)(value % 100) << 16) | (uint16_t)(value / 100);
        cmp16(CPU.d[3], 1);
        return resume(268, cond_le() ? 0x4463a : 0x44634);
    }
    case 0x44634:
        result(sx16(CPU.d[3]));
        return resume(18, 0x4463c);
    case 0x4463a:
        result(1);
        return resume(8, 0x4463c);
    case 0x4463c:
        word(3, CPU.d[0]);
        word(0, sx8(m68k_read8(unit + HOUSE)));
        cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
        return resume(46, CPU.z ? 0x4464c : 0x44668);
    case 0x4464c:
        m68k_write16(LOST, add16(m68k_read16(LOST), 1));
        cmp16(CPU.d[3], m68k_read16(SCORE));
        return resume(46, cond_le() ? 0x44660 : 0x4465a);
    case 0x4465a:
        move_word(3, m68k_read16(SCORE));
        return resume(16, 0x44660);
    case 0x44660:
        m68k_write16(SCORE, sub16(m68k_read16(SCORE), CPU.d[3]));
        return resume(26, 0x44674);
    case 0x44668:
        m68k_write16(DESTROYED, m68k_read16(DESTROYED) + 1);
        m68k_write16(SCORE, add16(m68k_read16(SCORE), CPU.d[3]));
        return resume(36, 0x44674);
    case 0x44674:
        push_word(m68k_read16(PLAYER_HOUSE));
        push_long(unit);
        return call(64, 0x2344c, 0x44682);
    case 0x44682:
        CPU.a[7] += 6;
        cmp8(m68k_read8(unit + OBJECT_TYPE), 6);
        return resume(46, CPU.z ? 0x4468c : 0x446b2);
    case 0x4468c:
        push_word(0);
        push_word(500);
        push_long(m68k_read32(unit + POSITION));
        push_word(4);
        return call(96, 0xa934, 0x446a2);
    case 0x446a2:
        CPU.a[7] += 10;
        push_long(m68k_read32(unit + POSITION));
        return call(70, 0x273ea, 0x446b0);
    case 0x446b0:
        CPU.a[7] += 4;
        return resume(16, 0x446b2);
    case 0x446b2:
        push_long(unit);
        return call(42, 0x4706a, 0x446ba);
    case 0x446ba:
        CPU.a[7] += 4;
        result(0);
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        return return_to_caller(68);
    default: abort();
    }
}

native_fn effects_lookup(uint32_t pc) {
    if ((pc >= 0x4362 && pc <= 0x4370) || (pc >= 0x43d6 && pc <= 0x43e4)) return mark_record;
    if (pc >= 0x112f2 && pc <= 0x11352) return find_resource;
    if (pc >= 0x445ee && pc <= 0x446ba) return destroy_unit;
    if (pc >= 0x45808 && pc <= 0x45874) return play_effect;
    return NULL;
}
