/* The pre-result sequence keeps the world ticking for 180 frames.
 * The selected house determines the moving emblem. The track word
 * can be inherited from the caller on a loss outside stage seven. */
#include "unit_internal.h"
#include "battle.h"

enum { OPPONENT = 0xffc27c, STAGE = 0xffc050, HIGHLIGHT = 0xffbf7c };

static uint32_t emblem(void) {
    switch (m68k_cur_block) {
    case 0xb572:
        CPU.d[0] = 0;
        CPU.d[1] = 3;
        flags_logic32(3);
        return call(40, 0xc0c, 0xb57a);
    case 0xb57a: {
        uint32_t offset = sx16(CPU.d[0]*4);
        m68k_write32(0xffd30c, m68k_read32(0xb5c8 + offset));
        m68k_write32(0xffd306, m68k_read32(0xb5d8 + offset));
        m68k_write16(0xffd30a, 0x1000);
        CPU.a[0] = m68k_read32(0xb5b8 + offset);
        CPU.a[1] = sx16(0xf3a8);
        CPU.d[0] = 0xffd306;
        uint16_t id = m68k_read16(CPU.a[7] + 4);
        CPU.d[1] = m68k_read16(0xb5e8 + sx16(add16(id, id))) | 0x40;
        flags_logic16(CPU.d[1]);
        return call(214, 0x1000, 0xb5b6);
    }
    case 0xb5b6: return return_to_caller(16);
    default: abort();
    }
}

static uint32_t arrange(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x2694e: case 0x26b52:
        move_word(0, m68k_read16(PLAYER_HOUSE));
        return resume(26, pc + (CPU.z ? 22 : 8));
    case 0x26956: case 0x26b5a:
        cmp16(CPU.d[0], 1);
        return resume(22, pc + (CPU.z ? 18 : 6));
    case 0x2695c: case 0x26b60:
        cmp16(CPU.d[0], 2);
        return resume(22, pc + (CPU.z ? 16 : 6));
    case 0x26962: case 0x26b66: return resume(10, pc + 12);
    case 0x26964: case 0x26968: case 0x2696c:
        CPU.d[1] = pc == 0x26964 ? 6 : pc == 0x26968 ? 7 : 5;
        flags_logic32(CPU.d[1]);
        return resume(pc == 0x2696c ? 8 : 18, 0x2696e);
    case 0x2696e:
        push_word(CPU.d[1]);
        push_word(m68k_read16(PLAYER_HOUSE));
        return call(60, 0x26980, 0x2697c);
    case 0x2697c:
        CPU.a[7] += 4;
        return return_to_caller(32);
    case 0x26b68: case 0x26b6c: case 0x26b70:
        CPU.d[3] = pc == 0x26b68 ? 3 : pc == 0x26b6c ? 4 : 2;
        flags_logic32(CPU.d[3]);
        return resume(pc == 0x26b70 ? 8 : 18, 0x26b72);
    case 0x26b72:
        push_word(CPU.d[3]);
        push_word(m68k_read16(OPPONENT));
        return call(56, 0x26980, 0x26b7e);
    case 0x26b7e:
        CPU.a[7] += 4;
        restore_regs(3, 4, 2, 3);
        return return_to_caller(76);
    default: abort();
    }
}

static uint32_t last_opponent(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26a96:
        save_regs(3, 4, 2, 3);
        cmp16(m68k_read16(STAGE), 7);
        return resume(78, CPU.z ? 0x26aa6 : 0x26b72);
    case 0x26aa6:
        CPU.d[2] = CPU.d[4] = 0;
        CPU.a[3] = BUILDING_TABLE;
        CPU.d[1] = CPU.a[1] = 73;
        flags_logic32(73);
        CPU.a[0] = sx16(m68k_read16(OPPONENT));
        return resume(64, 0x26abc);
    case 0x26abc:
        CPU.d[0] = lsl32(sx16(CPU.d[2]), 2);
        CPU.a[2] = m68k_read32(CPU.a[3] + CPU.d[0]);
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        cmp16(CPU.d[0], CPU.a[0]);
        return resume(72, CPU.z ? 0x26ad0 : 0x26afa);
    case 0x26ad0:
        flags_logic8(m68k_read8(CPU.a[2] + OBJECT_TYPE));
        return resume(22, CPU.z ? 0x26afa : 0x26ad6);
    case 0x26ad6: case 0x26ade: case 0x26ae6: case 0x26aee:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), pc == 0x26ad6 ? 1 : 14 + (pc - 0x26ade)/8);
        return resume(30, CPU.z ? 0x26afa : pc + 8);
    case 0x26af6:
        CPU.d[4] = 1;
        word(2, add16(CPU.d[2], CPU.a[1]));
        return resume(12, 0x26afa);
    case 0x26afa:
        word(2, add16(CPU.d[2], 1));
        cmp16(CPU.d[2], CPU.d[1]);
        return resume(22, cond_lt() ? 0x26abc : 0x26b00);
    case 0x26b00:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x26b04 : 0x26b52);
    case 0x26b04:
        move_word(0, m68k_read16(OPPONENT));
        return resume(26, CPU.z ? 0x26b2c : 0x26b0c);
    case 0x26b0c:
        cmp16(CPU.d[0], 1);
        return resume(22, CPU.z ? 0x26b1a : 0x26b12);
    case 0x26b12:
        cmp16(CPU.d[0], 2);
        return resume(22, CPU.z ? 0x26b40 : 0x26b18);
    case 0x26b18: return resume(10, 0x26b52);
    case 0x26b1a:
        flags_logic16(m68k_read16(PLAYER_HOUSE));
        return resume(26, CPU.z ? 0x26b22 : 0x26b52);
    case 0x26b2c: case 0x26b40:
        cmp16(m68k_read16(PLAYER_HOUSE), pc == 0x26b2c ? 2 : 1);
        return resume(34, CPU.z ? pc + 10 : 0x26b52);
    case 0x26b22: case 0x26b36: case 0x26b4a: {
        uint16_t id = pc == 0x26b22 ? 2 : pc == 0x26b36 ? 1 : 0;
        m68k_write16(OPPONENT, id);
        flags_logic16(id);
        return resume(pc == 0x26b4a ? 20 : 30, 0x26b52);
    }
    default: abort();
    }
}

static uint32_t run_out(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x26980:
        battle_reset();
        save_regs(3, 6, 2, 3);
        CPU.a[7] -= 8;
        word(4, m68k_read16(CPU.a[7] + 38));
        result(0);
        m68k_write32(0xffc578, 0);
        m68k_write32(0xffc25c, 0);
        return call(164, 0x294be, 0x2699e);
    case 0x2699e:
        byte(6, m68k_read8(HIGHLIGHT));
        m68k_write8(HIGHLIGHT, 0);
        flags_logic8(0);
        return call(64, 0x54e4, 0x269b2);
    case 0x269b2: return call(28, 0x4c6e, 0x269b8);
    case 0x269b8: return call(28, 0x4c58, 0x269be);
    case 0x269be: return call(28, 0x4612, 0x269c4);
    case 0x269c4:
        CPU.d[3] = 0;
        flags_logic32(0);
        CPU.a[3] = UNIT_TABLE;
        return resume(28, 0x269cc);
    case 0x269cc:
        CPU.a[2] = m68k_read32(CPU.a[3]);
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 2);
        return resume(50, CPU.z ? 0x26a12 : 0x269da);
    case 0x269da:
        test_word_bit(CPU.a[2] + OBJECT_FLAGS, 4);
        return resume(38, CPU.z ? 0x269e6 : 0x26a12);
    case 0x269e6:
        slot_long(m68k_read32(CPU.a[2] + POSITION));
        return call(52, 0x5de6, 0x269f0);
    case 0x269f0:
        flags_logic16(CPU.d[0]);
        return resume(14, CPU.z ? 0x269f4 : 0x26a12);
    case 0x269f4:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 1);
        return resume(30, CPU.z ? 0x26a0a : 0x269fc);
    case 0x269fc:
        flags_logic8(m68k_read8(CPU.a[2] + OBJECT_TYPE));
        return resume(22, CPU.z ? 0x26a02 : 0x26a12);
    case 0x26a02:
        cmp8(m68k_read8(CPU.a[2] + LINKED_UNIT), 255);
        return resume(30, CPU.z ? 0x26a0a : 0x26a12);
    case 0x26a0a:
        slot_long(CPU.a[2]);
        return call(40, 0x434fc, 0x26a12);
    case 0x26a12:
        CPU.a[3] += 4;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 102);
        return resume(46, cond_lt() ? 0x269cc : 0x26a1c);
    case 0x26a1c:
        CPU.d[5] = 0;
        slot_word(m68k_read16(CPU.a[7] + 36));
        return call(52, 0xb572, 0x26a28);
    case 0x26a28:
        slot_long(0xb540);
        return call(48, 0x4792, 0x26a34);
    case 0x26a34:
        move_word(3, 180);
        return resume(8, 0x26a38);
    case 0x26a38: return call(28, 0x4664, 0x26a3e);
    case 0x26a3e: return call(28, 0x43784, 0x26a44);
    case 0x26a44: return call(28, 0xbcd8, 0x26a4a);
    case 0x26a4a: return call(28, 0xb224, 0x26a50);
    case 0x26a50: return call(28, 0xb1c2, 0x26a56);
    case 0x26a56:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x26a5a : 0x26a6a);
    case 0x26a5a:
        cmp16(CPU.d[3], 255);
        return resume(22, cond_ge() ? 0x26a6a : 0x26a60);
    case 0x26a60:
        slot_word(CPU.d[4]);
        return call(36, 0xa806, 0x26a68);
    case 0x26a68:
        CPU.d[5] = 1;
        flags_logic32(1);
        return resume(8, 0x26a6a);
    case 0x26a6a: return call(28, 0x47d2, 0x26a70);
    case 0x26a70:
        move_word(3, sub16(CPU.d[3], CPU.d[0]));
        return resume(18, cond_gt() ? 0x26a38 : 0x26a76);
    case 0x26a76: return call(28, 0x4330, 0x26a7c);
    case 0x26a7c: return call(28, 0x4342, 0x26a82);
    case 0x26a82:
        m68k_write8(HIGHLIGHT, CPU.d[6]);
        flags_logic8(CPU.d[6]);
        return call(44, 0x54e4, 0x26a8e);
    case 0x26a8e:
        CPU.a[7] += 8;
        restore_regs(3, 6, 2, 3);
        return return_to_caller(92);
    default: abort();
    }
}

native_fn mission_exit_lookup(uint32_t pc) {
    if (pc >= 0xb572 && pc <= 0xb5b6) return emblem;
    if (pc < 0x2694e || pc > 0x26b7e) return NULL;
    if (pc >= 0x26980 && pc < 0x26a96) return run_out;
    if (pc >= 0x26a96 && pc < 0x26b52) return last_opponent;
    return arrange;
}
