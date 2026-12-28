/* $1FBB6 wraps text into an output stream. Spaces broken at
 * the line limit become CR. Sentence endings produce a NUL delimiter.
 * D3 counts the resulting messages, not the number of displayed rows. */
#include "unit_internal.h"

enum { LIMIT = 0x24, OUT = 0xff0000, CLOCK = 0x433c };

static uint32_t split(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1fbb6:
        push_long(CPU.d[3]);
        CPU.a[0] = m68k_read32(CPU.a[7] + 8);
        CPU.a[1] = m68k_read32(CPU.a[7] + 12);
        word(1, m68k_read16(CPU.a[7] + 16));
        CPU.d[3] = 0;
        flags_logic32(0);
        return resume(76, 0x1fc3c);
    case 0x1fbc8:
        CPU.d[2] = 0;
        word(3, add16(CPU.d[3], 1));
        return resume(26, 0x1fbe0);
    case 0x1fbce:
        m68k_write8(CPU.a[1]++, m68k_read8(CPU.a[0]++));
        word(2, add16(CPU.d[2], 1));
        cmp8(m68k_read8(CPU.a[0]), 10);
        return resume(46, CPU.z ? 0x1fbde : 0x1fbd8);
    case 0x1fbd8:
        cmp8(m68k_read8(CPU.a[0]), 13);
        return resume(26, CPU.z ? 0x1fbde : 0x1fbe0);
    case 0x1fbde:
        CPU.d[2] = 0;
        flags_logic32(0);
        return resume(8, 0x1fbe0);
    case 0x1fbe0: case 0x1fbe6: case 0x1fbec: case 0x1fbf6:
    case 0x1fc1a: case 0x1fc20: case 0x1fc26: case 0x1fc30: {
        bool after = pc >= 0x1fc1a;
        uint32_t offset = pc - (after ? 0x1fc1a : 0x1fbe0);
        unsigned mark = offset == 0 ? '.' : offset == 6 ? '!' : offset == 12 ? '?' : 13;
        cmp8(m68k_read8(CPU.a[0]), mark);
        return resume(26, CPU.z ? (after ? 0x1fc36 : 0x1fc00) : pc + (pc == 0x1fc30 ? 12 : 6));
    }
    case 0x1fbf2: case 0x1fc2c:
        flags_logic8(m68k_read8(CPU.a[0]));
        return resume(18, CPU.z ? (pc == 0x1fbf2 ? 0x1fc00 : 0x1fc36) : pc + 4);
    case 0x1fbfc: case 0x1fc00:
        cmp16(CPU.d[2], CPU.d[1]);
        return resume(14, CPU.c ? (pc == 0x1fbfc ? 0x1fbce : 0x1fc1a) : pc + 4);
    case 0x1fc04: return resume(10, 0x1fc0c);
    case 0x1fc06:
        word(2, sub16(CPU.d[2], 1));
        CPU.a[0]--;
        CPU.a[1]--;
        return resume(40, 0x1fc0c);
    case 0x1fc0c:
        cmp8(m68k_read8(CPU.a[0]), ' ');
        return resume(26, CPU.z ? 0x1fc12 : 0x1fc06);
    case 0x1fc12:
        CPU.a[0]++;
        m68k_write8(CPU.a[1]++, 13);
        word(3, sub16(CPU.d[3], 1));
        return resume(36, 0x1fc1a);
    case 0x1fc36:
        m68k_write8(CPU.a[1]++, m68k_read8(CPU.a[0]++));
        m68k_write8(CPU.a[1]++, 0);
        flags_logic8(0);
        return resume(24, 0x1fc3c);
    case 0x1fc3c:
        flags_logic8(m68k_read8(CPU.a[0]));
        return resume(18, CPU.z ? 0x1fc40 : 0x1fbc8);
    case 0x1fc40:
        word(0, CPU.d[3]);
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(32);
    default: abort();
    }
}

/* A4 is the dialogue state, A5 the pose sent to the portrait timer.
 * Use the ROM's signed table entries even for states with no live
 * predecessor in the fixed recordings. */
static uint32_t dialogue(void) {
    uint32_t fp = CPU.a[6], pc = m68k_cur_block;
    switch (pc) {
    case 0x1f9d6:
        fp = link_frame(56);
        for (int i = 3; i <= 7; ++i) m68k_write32(fp - 36 + 4*(i-3), CPU.d[i]);
        for (int i = 2; i <= 5; ++i) m68k_write32(fp - 16 + 4*(i-2), CPU.a[i]);
        word(3, m68k_read16(fp + 8));
        CPU.a[3] = m68k_read32(fp + 10);
        CPU.d[0] = 0;
        m68k_write32(fp - 40, 0);
        m68k_write32(fp - 44, 0);
        slot_word(LIMIT);
        save(OUT);
        push_long(m68k_read32(fp + 14));
        return call(266, 0x1fbb6, 0x1fa06);
    case 0x1fa06:
        CPU.a[7] += 8;
        m68k_write16(fp - 46, CPU.d[0]);
        m68k_write16(fp - 50, CPU.d[0]);
        CPU.a[2] = OUT;
        CPU.a[4] = 1;
        CPU.a[5] = 2;
        m68k_write16(fp - 48, 0);
        flags_logic16(0);
        return call(120, CLOCK, 0x1fa2a);
    case 0x1fa2a:
        CPU.d[0] = add32(CPU.d[0], 30);
        CPU.d[7] = CPU.d[0];
        CPU.d[4] = CPU.d[5] = 0;
        flags_logic32(0);
        return resume(50, 0x1fba6);
    case 0x1fa3a: return call(28, 0x4d46, 0x1fa40);
    case 0x1fa40:
        word(6, CPU.d[0]);
        cmp16(CPU.d[6], 'A');
        return resume(26, CPU.z ? 0x1fa56 : 0x1fa48);
    case 0x1fa48: case 0x1fa4e:
        cmp16(CPU.d[6], pc == 0x1fa48 ? 'B' : 'C');
        return resume(22, CPU.z ? 0x1fa56 : pc + 6);
    case 0x1fa54:
        CPU.d[6] = 0;
        flags_logic32(0);
        return resume(8, 0x1fa56);
    case 0x1fa56:
        result(sx8(CPU.a[4]));
        return resume(22, CPU.n ? 0x1fb9a : 0x1fa60);
    case 0x1fa60:
        cmp32(CPU.d[0], 5);
        return resume(32, cond_gt() ? 0x1fb9a : 0x1fa6a);
    case 0x1fa6a:
        CPU.d[0] = add32(CPU.d[0], CPU.d[0]);
        move_word(0, m68k_read16(0x1fa74 + CPU.d[0]));
        return resume(40, 0x1fa74 + sx16(CPU.d[0]));
    case 0x1fa80:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x1fb9a : 0x1fa86);
    case 0x1fa86: case 0x1fa9a:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? pc + 12 : pc + 4);
    case 0x1fa8a: case 0x1fa9e:
        CPU.a[4] = 5;
        return resume(18, 0x1fb9a);
    case 0x1fa92:
        CPU.a[4] = 1;
        return resume(8, 0x1fa96);
    case 0x1fa96:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x1faae : 0x1fa9a);
    case 0x1faa6: case 0x1fad6: {
        uint16_t total = m68k_read16(fp - 46);
        if (pc == 0x1fad6) CPU.a[4] = 2;
        m68k_write16(fp - 48, total);
        flags_logic16(total);
        return pc == 0x1faa6 ? resume(30, 0x1faca) : resume(38, 0x1fb9a);
    }
    case 0x1faae: case 0x1fab8:
        return call(28, CLOCK, pc + 6);
    case 0x1fab4:
        cmp32(CPU.d[0], CPU.d[7]);
        return resume(16, cond_ls() ? 0x1faca : 0x1fab8);
    case 0x1fabe:
        CPU.d[0] = add32(CPU.d[0], 15);
        CPU.d[7] = CPU.d[0];
        m68k_write16(fp - 48, add16(m68k_read16(fp - 48), 1));
        return resume(44, 0x1faca);
    case 0x1faca:
        word(0, m68k_read16(fp - 48));
        cmp16(CPU.d[0], m68k_read16(fp - 46));
        return resume(34, cond_lt() ? 0x1fb9a : 0x1fad6);
    default: abort();
    }
}

static uint32_t message(void) {
    uint32_t pc = m68k_cur_block, fp = CPU.a[6];
    switch (pc) {
    case 0x1fae4:
        CPU.a[4] = 3;
        CPU.d[6] = 1;
        flags_logic32(1);
        return resume(16, 0x1faea);
    case 0x1faea:
        word(0, CPU.a[5]);
        cmp16(CPU.d[0], 2);
        return resume(26, CPU.z ? 0x1faf2 : 0x1fb00);
    case 0x1faf2: case 0x1fb6a: return call(28, CLOCK, pc + 6);
    case 0x1faf8:
        cmp32(CPU.d[0], m68k_read32(fp - 40));
        return resume(28, cond_ls() ? 0x1fb00 : 0x1fafe);
    case 0x1fafe:
        CPU.d[6] = 1;
        flags_logic32(1);
        return resume(8, 0x1fb00);
    case 0x1fb00: case 0x1fb04:
        flags_logic16(CPU.d[pc == 0x1fb00 ? 6 : 5]);
        return resume(14, CPU.z ? 0x1fb12 : pc + 4);
    case 0x1fb08:
        CPU.a[4] = 4;
        CPU.a[5] = 0;
        return resume(26, 0x1fb9a);
    case 0x1fb12:
        flags_logic16(CPU.d[6]);
        return resume(14, CPU.z ? 0x1fb62 : 0x1fb16);
    case 0x1fb16:
        word(0, m68k_read16(fp - 50));
        m68k_write16(fp - 50, sub16(m68k_read16(fp - 50), 1));
        flags_logic16(CPU.d[0]);
        return resume(42, CPU.z ? 0x1fb9a : 0x1fb22);
    case 0x1fb22:
        CPU.d[0] = 2;
        slot_word(2);
        push_word(2);
        push_long(CPU.a[2]);
        return call(68, 0x25afe, 0x1fb30);
    case 0x1fb30:
        CPU.a[7] += 6;
        CPU.a[5] = 1;
        slot_long(CPU.a[2]);
        return call(64, 0x49a40, 0x1fb3e);
    case 0x1fb3e:
        CPU.d[0] = lsl32(CPU.d[0], 2);
        m68k_write32(fp - 44, CPU.d[0]);
        flags_logic32(CPU.d[0]);
        return call(60, CLOCK, 0x1fb4a);
    case 0x1fb4a:
        CPU.d[0] = add32(CPU.d[0], m68k_read32(fp - 44));
        m68k_write32(fp - 40, CPU.d[0]);
        flags_logic16(m68k_read16(fp - 50));
        return resume(58, CPU.z ? 0x1fb5e : 0x1fb58);
    case 0x1fb58:
        flags_logic8(m68k_read8(CPU.a[2]++));
        return resume(18, CPU.z ? 0x1fb9a : 0x1fb5c);
    case 0x1fb5c: return resume(10, 0x1fb58);
    case 0x1fb5e:
        CPU.d[5] = 1;
        flags_logic32(1);
        return resume(18, 0x1fb9a);
    case 0x1fb62:
        word(0, CPU.a[5]);
        cmp16(CPU.d[0], 1);
        return resume(26, CPU.z ? 0x1fb6a : 0x1fb9a);
    case 0x1fb70:
        cmp32(CPU.d[0], m68k_read32(fp - 40));
        return resume(28, cond_ls() ? 0x1fb9a : 0x1fb76);
    case 0x1fb76:
        CPU.a[5] = 2;
        flags_logic16(CPU.d[5]);
        return resume(22, CPU.z ? 0x1fb7e : 0x1fb9a);
    case 0x1fb7e:
        CPU.d[0] = m68k_read32(fp - 44);
        CPU.d[0] = add32(asr32(CPU.d[0], 1), m68k_read32(fp - 44));
        m68k_write32(fp - 40, add32(m68k_read32(fp - 40), CPU.d[0]));
        return resume(82, 0x1fb9a);
    case 0x1fb8e:
        flags_logic16(CPU.d[5]);
        return resume(14, CPU.z ? 0x1fb9a : 0x1fb92);
    case 0x1fb92:
        CPU.a[4] = 5;
        return resume(18, 0x1fb9a);
    case 0x1fb98:
        CPU.d[4] = 1;
        flags_logic32(1);
        return resume(8, 0x1fb9a);
    case 0x1fb9a:
        slot_word(CPU.a[5]);
        push_long(CPU.a[3]);
        push_word(CPU.d[3]);
        return call(56, 0x1f622, 0x1fba4);
    case 0x1fba4:
        CPU.a[7] += 6;
        return resume(16, 0x1fba6);
    case 0x1fba6:
        flags_logic16(CPU.d[4]);
        return resume(14, CPU.z ? 0x1fa3a : 0x1fbac);
    case 0x1fbac:
        for (int i = 3; i <= 7; ++i) CPU.d[i] = m68k_read32(fp - 36 + 4*(i-3));
        for (int i = 2; i <= 5; ++i) CPU.a[i] = m68k_read32(fp - 16 + 4*(i-2));
        return leave_frame(112);
    default: abort();
    }
}

native_fn dialogue_lookup(uint32_t pc) {
    if (pc < 0x1f9d6 || pc > 0x1fc40) return NULL;
    if (pc < 0x1fae4) return dialogue;
    return pc < 0x1fbb6 ? message : split;
}
