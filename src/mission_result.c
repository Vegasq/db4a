/* $229B4 checks whether to end play. $22A28 separately determines
 * the result. End and win conditions use different scenario masks.
 * The quota check uses displayed credits, including its $FFFF sentinel. */
#include "skirmish.h"
#include "unit_internal.h"

enum {
    END_MASK = 0xffc060, WIN_MASK = 0xffc062, OWN = 0xffdbee, ENEMY = 0xffdbec,
    CREDITS = 0xffc058, STAGE = 0xffc050, SCORE = 0xffc05e, PLAYER = 0xffc278,
    TICKS = 0xffc598, LIMIT = 0xffc144, CHECK_AT = 0xffdc28
};

static uint32_t end_condition(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x229b4:
        save(CPU.d[3]);
        CPU.d[3] = 0;
        flags_logic16(m68k_read16(OWN));
        return resume(48, CPU.z ? 0x229d0 : 0x229c0);
    case 0x229c0:
        flags_logic16(m68k_read16(ENEMY));
        return resume(26, CPU.z ? 0x229c8 : 0x229d2);
    case 0x229c8:
        flags_logic16(m68k_read16(STAGE));
        return resume(26, CPU.z ? 0x229d2 : 0x229d0);
    case 0x229d0:
        CPU.d[3] = 1;
        flags_logic32(1);
        return resume(8, 0x229d2);
    case 0x229d2:
        move_word(0, m68k_read16(END_MASK));
        CPU.z = !(CPU.d[0] & 4);
        return resume(34, CPU.z ? 0x22a10 : 0x229de);
    case 0x229de:
        cmp32(m68k_read32(CREDITS), 65535);
        return resume(48, CPU.z ? 0x22a10 : 0x229ea);
    case 0x229ea:
        CPU.a[0] = m68k_read32(PLAYER);
        CPU.d[0] = m68k_read16(CPU.a[0] + 32);
        cmp32(CPU.d[0], m68k_read32(CREDITS));
        return resume(72, cond_hi() ? 0x229fe : 0x22a02);
    case 0x229fe: case 0x22a02:
        result(pc == 0x22a02);
        return resume(pc == 0x229fe ? 18 : 8, 0x22a04);
    case 0x22a04:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x22a0c : 0x22a08);
    case 0x22a08: case 0x22a0c:
        result(pc == 0x22a08);
        return resume(pc == 0x22a08 ? 18 : 8, 0x22a0e);
    case 0x22a0e:
        move_word(3, CPU.d[3] | CPU.d[0]);
        return resume(4, 0x22a10);
    case 0x22a10:
        flags_logic16(CPU.d[3]);
        return resume(14, CPU.z ? 0x22a22 : 0x22a14);
    case 0x22a14: return call(28, 0x4612, 0x22a1a);
    case 0x22a1a:
        m68k_write8(0xffbe9c, 1);
        flags_logic8(1);
        return resume(20, 0x22a22);
    case 0x22a22:
        word(0, CPU.d[3]);
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(32);
    default: abort();
    }
}

static uint32_t win_condition(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x22a28:
        word(0, m68k_read16(WIN_MASK));
        byte(0, CPU.d[0] & 3);
        flags_logic8(CPU.d[0]);
        return resume(38, CPU.z ? 0x22a4e : 0x22a34);
    case 0x22a34:
        CPU.d[1] = 1;
        flags_logic16(m68k_read16(OWN));
        return resume(34, CPU.z ? 0x22a4e : 0x22a3e);
    case 0x22a3e: case 0x22a46:
        flags_logic16(m68k_read16(pc == 0x22a3e ? STAGE : ENEMY));
        return resume(26, CPU.z ? 0x22a50 : pc + 8);
    case 0x22a4e:
        CPU.d[1] = 0;
        flags_logic32(0);
        return resume(8, 0x22a50);
    case 0x22a50:
        move_word(0, m68k_read16(WIN_MASK));
        CPU.z = !(CPU.d[0] & 4);
        return resume(34, CPU.z ? 0x22a88 : 0x22a5c);
    case 0x22a5c:
        flags_logic16(CPU.d[1]);
        return resume(14, CPU.z ? 0x22a60 : 0x22a88);
    case 0x22a60:
        cmp32(m68k_read32(CREDITS), 65535);
        return resume(48, CPU.z ? 0x22a88 : 0x22a6c);
    case 0x22a6c:
        CPU.a[0] = m68k_read32(PLAYER);
        CPU.d[0] = m68k_read16(CPU.a[0] + 32);
        cmp32(CPU.d[0], m68k_read32(CREDITS));
        return resume(72, cond_hi() ? 0x22a80 : 0x22a84);
    case 0x22a80: case 0x22a84:
        result(pc == 0x22a84);
        return resume(pc == 0x22a80 ? 18 : 8, 0x22a86);
    case 0x22a86:
        move_word(1, CPU.d[0]);
        return resume(4, 0x22a88);
    case 0x22a88:
        move_word(0, m68k_read16(WIN_MASK));
        CPU.z = !(CPU.d[0] & 8);
        return resume(34, CPU.z ? 0x22aaa : 0x22a94);
    case 0x22a94:
        CPU.d[0] = m68k_read32(TICKS);
        cmp32(CPU.d[0], m68k_read32(LIMIT));
        return resume(52, cond_lt() ? 0x22aa6 : 0x22aa2);
    case 0x22aa2: case 0x22aa6:
        result(pc == 0x22aa6);
        return resume(pc == 0x22aa2 ? 18 : 8, 0x22aa8);
    case 0x22aa8:
        move_word(1, CPU.d[1] & CPU.d[0]);
        return resume(4, 0x22aaa);
    case 0x22aaa:
        move_word(0, CPU.d[1]);
        return return_to_caller(20);
    default: abort();
    }
}

/* Both outcomes pass the same six counters, elapsed ticks, score and
 * one-based stage number to the statistics screen. */
static uint32_t statistics(bool won) {
    if (won && !skirmish.active) CPU.a[7] += 2;
    slot_word(won);
    static const uint32_t counters[] = {
        0xffc09a, 0xffc09c, 0xffc096, 0xffc098, 0xffc0a0, 0xffc09e
    };
    for (int i = 0; i < 6; ++i) push_word(m68k_read16(counters[i]));
    CPU.d[0] = sub32(m68k_read32(TICKS), m68k_read32(0xffc5a4));
    push_long(CPU.d[0]);
    push_word(m68k_read16(SCORE));
    CPU.d[0] = add32(sx16(m68k_read16(STAGE)), 1);
    push_word(CPU.d[0]);
    return call(won ? 314 : 298, 0x271de, won ? 0x22b8c : 0x22c84);
}

static uint32_t transition(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x22aae:
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.d[3] = 1;
        CPU.d[0] = m68k_read32(TICKS);
        cmp32(CPU.d[0], m68k_read32(CHECK_AT));
        return resume(90, cond_hi() ? 0x22ac4 : 0x22cbc);
    case 0x22ac4: return call(24, 0x229b4, 0x22ac8);
    case 0x22ac8:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x22caa : 0x22ace);
    case 0x22ace: case 0x22b0e:
        slot_word(pc == 0x22ace ? 0 : 38);
        return call(40, 0xa806, pc + 10);
    case 0x22ad8: case 0x22bda:
        slot_word(pc == 0x22ad8 ? -2 : 41);
        return call(40, 0xa8de, pc + 10);
    case 0x22ae2:
        slot_word(0);
        return call(40, 0x203dc, 0x22aec);
    case 0x22aec: return call(24, 0x22a28, 0x22af0);
    case 0x22af0:
        if (skirmish.active) {
            skirmish.result = (uint16_t)CPU.d[0] == 1 ? 1 : 2;
            return statistics(skirmish.result == 1);
        }
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x22af8 : 0x22bda);
    case 0x22af8: return call(28, 0x2694e, 0x22afe);
    case 0x22afe: return call(28, 0x128aa, 0x22b04);
    case 0x22b04:
        cmp16(m68k_read16(STAGE), 8);
        return resume(34, CPU.z ? 0x22b0e : 0x22b18);
    case 0x22b18: case 0x22bf0:
        word(0, m68k_read16(PLAYER_HOUSE));
        slot_word(CPU.d[0]);
        return call(52, 0x1f340, pc + 14);
    case 0x22b26: case 0x22bfe:
        word(0, m68k_read16(STAGE));
        slot_word(CPU.d[0]);
        word(0, m68k_read16(PLAYER_HOUSE));
        push_word(CPU.d[0]);
        return call(78, pc == 0x22b26 ? 0x1f512 : 0x1f5a0, pc + 22);
    case 0x22b3c: case 0x22c36: return statistics(pc == 0x22b3c);
    case 0x22b8c: {
        if (skirmish.active) return resume(10, 0x22c84);
        CPU.a[7] += 20;
        uint16_t stage = add16(m68k_read16(STAGE), 1);
        m68k_write16(STAGE, stage);
        cmp16(stage, 9);
        return resume(70, CPU.z ? 0x22ba0 : 0x22bc8);
    }
    case 0x22ba0:
        slot_word(15);
        push_long(m68k_read32(0xffc28c));
        return call(70, 0x4a20, 0x22bb0);
    case 0x22bb0:
        CPU.a[7] += 4;
        slot_word(m68k_read16(PLAYER_HOUSE));
        return call(64, 0x12730, 0x22bbe);
    case 0x22bbe:
        result(0);
        slot_long(0);
        return call(48, 0x4a00, 0x22bc8);
    case 0x22bc8:
        word(0, add16(m68k_read16(STAGE), 1));
        m68k_write16(0xffc04c, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(50, 0x22c88);
    case 0x22be4: return call(28, 0x26a96, 0x22bea);
    case 0x22bea: return call(28, 0x12992, 0x22bf0);
    case 0x22c14: {
        CPU.a[7] += 2;
        CPU.a[1] = SCORE;
        int n = (int16_t)m68k_read16(SCORE);
        CPU.d[1] = ((uint32_t)(n % 10) << 16) | (uint16_t)(n / 10);
        m68k_write16(SCORE, CPU.d[1]);
        flags_logic16(m68k_read16(SCORE));
        return resume(244, CPU.n ? 0x22c2e : 0x22c36);
    }
    case 0x22c2e:
        m68k_write16(SCORE, 0);
        flags_logic16(0);
        return resume(20, 0x22c36);
    case 0x22c84:
        CPU.a[7] += 20;
        if (skirmish.active) {
            CPU.d[3] = 0;
            return resume(16, 0x22cbc);
        }
        return resume(16, 0x22c88);
    case 0x22c88:
        CPU.a[1] = m68k_read32(PLAYER);
        m68k_write8(CPU.a[1]+5, m68k_read8(CPU.a[1]+5) & ~4);
        m68k_write16(0xffc14c, 1);
        result(0);
        m68k_write16(0xffc01c, 0);
        m68k_write16(0xffc020, 0);
        return resume(102, 0x22caa);
    case 0x22caa:
        CPU.d[0] = add32(m68k_read32(TICKS), 300);
        m68k_write32(CHECK_AT, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return resume(64, 0x22cbc);
    case 0x22cbc:
        word(0, CPU.d[3]);
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(48);
    default: abort();
    }
}

native_fn mission_result_lookup(uint32_t pc) {
    if (pc >= 0x229b4 && pc <= 0x22a22) return end_condition;
    if (pc >= 0x22a28 && pc <= 0x22aaa) return win_condition;
    if (pc >= 0x22aae && pc <= 0x22cbc) return transition;
    return NULL;
}
