/* $4590 samples the cell's terrain group. $4B24 stores the paired
 * cursor offsets, $A74E arms a blast record and plays its sound. */
#include "unit_internal.h"

enum { LEVEL = 0x54, PRODUCT = 0x52, STAGE = 0xffc050, COUNTS = 0x4a9f2 };

static uint32_t terrain_frame(void) {
    switch (m68k_cur_block) {
    case 0x4590:
        word(0, lsl16(m68k_read16(CPU.a[7] + 4), 2));
        CPU.a[0] = m68k_read32(TILE_MAP);
        move_word(0, m68k_read8(CPU.a[0] + sx16(CPU.d[0])) >> 1);
        return resume(96, CPU.z ? 0x45c8 : 0x45aa);
    case 0x45aa:
        word(1, m68k_read16(0xffc224));
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(30, cond_gt() ? 0x45c8 : 0x45b6);
    case 0x45b6:
        word(1, sub16(CPU.d[1], 15));
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(26, cond_lt() ? 0x45c8 : 0x45c0);
    case 0x45c0:
        word(0, sub16(CPU.d[0], CPU.d[1]));
        byte(0, m68k_read8(0x45cc + sx16(CPU.d[0])));
        flags_logic8(CPU.d[0]);
        return return_to_caller(34);
    case 0x45c8:
        result(1);
        return return_to_caller(24);
    case 0x4b24: {
        uint32_t delta = m68k_read32(CPU.a[7] + 4);
        m68k_write32(0xffbf0e, delta);
        flags_logic32(delta);
        return return_to_caller(48);
    }
    default: abort();
    }
}

static uint32_t arm_effect(void) {
    uint32_t sp = CPU.a[7];
    switch (m68k_cur_block) {
    case 0xa74e:
        result(m68k_read32(sp + 4));
        return resume(26, CPU.z ? 0xa784 : 0xa754);
    case 0xa754:
        CPU.a[0] = CPU.d[0];
        word(0, m68k_read16(sp + 10));
        m68k_write8(CPU.a[0] + 5, CPU.d[0]);
        CPU.a[1] = sx16(m68k_read16(CPU.a[0] + 6));
        word(0, m68k_read16(sp + 8));
        m68k_write8(CPU.a[1] + 4, CPU.d[0]);
        m68k_write8(CPU.a[1] + 5, CPU.d[0]);
        m68k_write8(CPU.a[1] + 7, m68k_read8(CPU.a[1] + 7) | 32);
        word(0, m68k_read16(sp + 12));
        m68k_write8(CPU.a[1], CPU.d[0]);
        push_word(CPU.d[0]);
        return call(154, 0xa7d8, 0xa782);
    case 0xa782:
        CPU.a[7] += 2;
        return resume(16, 0xa784);
    case 0xa784: return return_to_caller(16);
    default: abort();
    }
}

/* $293C4. A newly placed factory may already have upgrades based on
 * the mission and house. The fall-through from stages 7/8 to 6 to 5
 * is significant. Stage 4 and up also change the inventory counts. */
static uint32_t factory_level(void) {
    uint32_t pc = m68k_cur_block, b = CPU.a[2];
    switch (pc) {
    case 0x293c4:
        save(CPU.a[3]);
        save(b);
        CPU.a[2] = m68k_read32(CPU.a[7] + 12);
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 3);
        return resume(74, CPU.z ? 0x293d6 : 0x29458);
    case 0x293d6:
        CPU.d[0] = sub32(sx16(m68k_read16(STAGE)), 3);
        return resume(46, CPU.n ? 0x2944a : 0x293e2);
    case 0x293e2:
        cmp32(CPU.d[0], 5);
        return resume(32, cond_gt() ? 0x2944a : 0x293ea);
    case 0x293ea:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x293f4 + CPU.d[0]));
        return resume(40, 0x293f4 + sx16(CPU.d[0]));
    case 0x29400:
        cmp16(m68k_read16(PLAYER_HOUSE), 1);
        return resume(34, CPU.z ? 0x2940a : 0x2940e);
    case 0x2940e:
        cmp16(m68k_read16(PLAYER_HOUSE), 2);
        return resume(34, CPU.z ? 0x2941c : 0x29418);
    case 0x2940a: case 0x29418: case 0x2941c: case 0x2947c:
        m68k_write8(b + LEVEL, add8(m68k_read8(b + LEVEL), 1));
        return resume(16, pc + 4);
    case 0x29420:
        CPU.d[0] = lsl32(sx8(m68k_read8(b + HOUSE)), 2);
        CPU.a[3] = m68k_read32(COUNTS + CPU.d[0]);
        m68k_write8(CPU.a[3] + 3, sub8(m68k_read8(CPU.a[3] + 3), 1));
        m68k_write8(b + OBJECT_TYPE, 4);
        m68k_write8(CPU.a[3] + 4, add8(m68k_read8(CPU.a[3] + 4), 1));
        return resume(132, 0x2944a);
    case 0x29444: case 0x294aa: case 0x294b2:
        m68k_write8(b + LEVEL, pc != 0x294b2);
        flags_logic8(pc != 0x294b2);
        if (pc == 0x29444) return resume(16, 0x2944a);
        return resume(pc == 0x294aa ? 26 : 16, 0x294b8);
    case 0x2944a: case 0x29480:
        push_long(b);
        return call(42, 0x10d9e, pc + 8);
    case 0x29452: case 0x29488:
        CPU.a[7] += 4;
        m68k_write16(b + PRODUCT, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(28, pc + 6);
    case 0x29458: case 0x2948e:
        cmp8(m68k_read8(b + OBJECT_TYPE), pc == 0x29458 ? 5 : 8);
        return resume(30, CPU.z ? pc + 8 : pc == 0x29458 ? 0x2948e : 0x294b8);
    case 0x29460: case 0x29496:
        word(0, m68k_read16(STAGE));
        cmp16(CPU.d[0], 7);
        return resume(38, CPU.z ? pc + 20 : pc + 12);
    case 0x2946c: case 0x294a2:
        cmp16(CPU.d[0], 8);
        return resume(22, CPU.z ? pc + 8 : pc + 6);
    case 0x29472: case 0x294a8: return resume(10, pc == 0x29472 ? 0x29480 : 0x294b2);
    case 0x29474:
        flags_logic16(m68k_read16(PLAYER_HOUSE));
        return resume(26, CPU.z ? 0x29480 : 0x2947c);
    case 0x294b8:
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(44);
    default: abort();
    }
}

native_fn order_feedback_lookup(uint32_t pc) {
    if (pc >= 0x293c4 && pc <= 0x294b8) return factory_level;
    if ((pc >= 0x4590 && pc <= 0x45c8) || pc == 0x4b24) return terrain_frame;
    if (pc >= 0xa74e && pc <= 0xa784) return arm_effect;
    return NULL;
}
