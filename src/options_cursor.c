/* The options list scrolls in four-pixel increments. The campaign
 * keyboard moves a whole cell and changes shape over the wide OK key. */
#include "unit_internal.h"

enum { X = 0xffdbf0, Y = X + 2, SPRITE = X + 6, DY = X + 8, DX = X + 10,
       ROW = X + 12, OK = X + 14, OLD_OK = X + 15, LIST = 0xfffff5b0,
       HEIGHTS = 0x21cf8 };

static uint32_t create(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x21b90: case 0x21d40:
        if (pc == 0x21b90) push_long(CPU.d[2]);
        CPU.a[0] = sx16(0xf3b0);
        CPU.a[1] = LIST;
        return pc == 0x21b90 ? call(70, 0x131e, 0x21b9e) : call(56, 0x131e, 0x21d4c);
    case 0x21b9e: return call(28, 0x2215c, 0x21ba4);
    case 0x21d4c: return call(28, 0x221ec, 0x21d52);
    case 0x21ba4: case 0x21d52: case 0x22368: case 0x222a2: case 0x21f34:
        CPU.d[0] = X;
        CPU.d[1] = 0;
        flags_logic32(0);
        if (pc != 0x21f34)
            CPU.a[0] = pc == 0x21d52 ? 0x22758 : pc == 0x222a2 ? 0x22772 : 0x65676;
        CPU.a[1] = LIST;
        if (pc == 0x21f34) return call(52, 0x1000, 0x21f44);
        return call(72, 0x1000, pc + 22);
    case 0x21bba: case 0x21d68: case 0x2237e: case 0x222b8: case 0x21f44:
        m68k_write16(SPRITE, CPU.a[0]);
        m68k_write8(CPU.a[0] + 7, m68k_read8(CPU.a[0] + 7) | 64);
        if (pc == 0x21f44) {
            m68k_write8(OLD_OK, m68k_read8(OK));
            m68k_write16(X, CPU.d[2]);
            m68k_write16(Y, CPU.d[3]);
            flags_logic16(CPU.d[3]);
            return resume(96, 0x21f66);
        }
        if (pc == 0x222b8) {
            m68k_write16(X, 112);
            m68k_write16(Y, 131);
        }
        CPU.a[0] = pc == 0x21d68 || pc == 0x222b8 ? 0x64246 : 0x655f6;
        CPU.d[0] = 2;
        CPU.d[1] = 0xf7800040;
        flags_logic32(CPU.d[1]);
        if (pc == 0x222b8) return call(140, 0x38e, 0x222e6);
        return call(100, 0x38e, pc + 30);
    case 0x21bd8:
        m68k_write16(DY, 0);
        m68k_write16(X, 12);
        word(0, 36);
        m68k_write16(ROW, 0);
        m68k_write16(Y, CPU.d[0]);
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return return_to_caller(108);
    case 0x21bfc:
        push_long(m68k_read32(0xffbf62));
        m68k_write32(0xffbf62, 0xa0a0a0a0);
        flags_logic32(0xa0a0a0a0);
        return call(86, 0x4b34, 0x21c12);
    case 0x21c12:
        CPU.a[7] += 4;
        return return_to_caller(32);
    case 0x21d86:
        m68k_write16(X, 84);
        m68k_write16(Y, 52);
        m68k_write16(DY, 0);
        m68k_write16(DX, 0);
        m68k_write8(OK, 0);
        m68k_write8(OLD_OK, 0);
        flags_logic8(0);
        return return_to_caller(128);
    default: abort();
    }
}

static uint32_t list(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x21c16:
        word(0, m68k_read16(CPU.a[7] + 4));
        word(1, m68k_read16(CPU.a[7] + 6));
        flags_logic16(m68k_read16(DY));
        return resume(50, CPU.z ? 0x21c28 : 0x21cd8);
    case 0x21c28:
        cmp8(CPU.d[0], 'U');
        return resume(22, CPU.z ? 0x21c30 : 0x21c8e);
    case 0x21c30:
        cmp16(m68k_read16(Y), 36);
        return resume(34, cond_le() ? 0x21c60 : 0x21c3c);
    case 0x21c3c:
        CPU.a[0] = HEIGHTS;
        word(0, m68k_read16(ROW) - 1);
        m68k_write16(ROW, CPU.d[0]);
        word(0, sub16(0, m68k_read16(HEIGHTS + sx16(2*CPU.d[0]))));
        m68k_write16(DY, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(108, 0x21cd8);
    case 0x21c60: case 0x21c96:
        flags_logic16(CPU.d[1]);
        if (pc == 0x21c60) return resume(14, CPU.z ? 0x21c66 : 0x21c7a);
        return resume(14, CPU.z ? 0x21c9c : 0x21cac);
    case 0x21c66: case 0x21c7a: case 0x21cde: {
        unsigned row = pc == 0x21c66 ? 5 : pc == 0x21c7a ? 7 : 0;
        m68k_write16(Y, !row ? 36 : row == 5 ? 132 : 164);
        m68k_write16(ROW, row);
        flags_logic16(row);
        return resume(50, 0x21cd8);
    }
    case 0x21c8e:
        cmp8(CPU.d[0], 'D');
        return resume(22, CPU.z ? 0x21c96 : 0x21cf0);
    case 0x21c9c: case 0x21cac:
        cmp16(m68k_read16(Y), pc == 0x21c9c ? 132 : 164);
        return resume(34, cond_ge() ? 0x21cde : pc == 0x21c9c ? 0x21ca8 : 0x21cb6);
    case 0x21ca8: return resume(10, 0x21cb6);
    case 0x21cb6:
        CPU.a[0] = HEIGHTS;
        word(1, m68k_read16(ROW));
        word(0, m68k_read16(HEIGHTS + sx16(2*CPU.d[1])));
        m68k_write16(DY, CPU.d[0]);
        word(1, add16(CPU.d[1], 1));
        m68k_write16(ROW, CPU.d[1]);
        flags_logic16(CPU.d[1]);
        return resume(98, 0x21cd8);
    case 0x21cd8: case 0x21cf0:
        move_word(0, pc == 0x21cd8 ? 65535 : m68k_read16(ROW));
        return return_to_caller(pc == 0x21cd8 ? 24 : 32);
    default: abort();
    }
}

/* List and confirmation cursor use the same speed on opposite axes. */
static uint32_t slide(void) {
    uint32_t pc = m68k_cur_block;
    bool horizontal = pc >= 0x224de;
    uint32_t delta = horizontal ? DX : DY, pos = horizontal ? X : Y;
    switch (pc) {
    case 0x21d06: case 0x224de:
        save(CPU.d[2]);
        move_word(0, m68k_read16(delta));
        return resume(40, CPU.z ? (horizontal ? 0x22516 : 0x21d2a) : pc + 10);
    case 0x21d10: case 0x224e8: return resume(10, pc + (cond_gt() ? 12 : 2));
    case 0x21d12: case 0x224ea:
        word(0, CPU.d[0] + 4);
        m68k_write16(pos, sub16(m68k_read16(pos), 4));
        return resume(38, pc + 18);
    case 0x21d1c: case 0x224f4:
        word(0, CPU.d[0] - 4);
        m68k_write16(pos, add16(m68k_read16(pos), 4));
        return resume(28, pc + 8);
    case 0x21d24: case 0x224fc:
        m68k_write16(delta, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        if (horizontal) return resume(30, CPU.z ? 0x22508 : 0x22516);
        return resume(16, 0x21d2a);
    case 0x22508:
        push_long(25);
        return call(50, 0x2ddae, 0x22514);
    case 0x22514:
        CPU.a[7] += 4;
        return resume(16, 0x22516);
    case 0x21d2a: case 0x22516: case 0x21f66: case 0x22316: case 0x223d0:
        CPU.a[0] = sx16(m68k_read16(LIST));
        return call(36, 0x1088, pc + 8);
    case 0x21d32: case 0x2251e: case 0x21f6e: case 0x2231e: case 0x223d8:
        return call(24, 0xfd4, pc + 4);
    case 0x21d36: case 0x22522: case 0x21f72: case 0x22322: case 0x223dc:
        return call(28, 0x4500, pc + 6);
    case 0x21d3c: case 0x22528:
        CPU.d[2] = restore();
        flags_logic32(CPU.d[2]);
        return return_to_caller(28);
    case 0x21f78:
        restore_regs(2, 3, 1, 0);
        return return_to_caller(44);
    case 0x22328: case 0x223e2:
        restore_regs(2, 7, 2, 6);
        return return_to_caller(116);
    default: abort();
    }
}

static uint32_t keyboard(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x21db4:
        word(0, m68k_read16(CPU.a[7] + 4));
        cmp8(CPU.d[0], 'U');
        return resume(34, CPU.z ? 0x21dc0 : 0x21dd8);
    case 0x21dc0:
        cmp16(m68k_read16(Y), 52);
        return resume(34, cond_le() ? 0x21eb0 : 0x21dcc);
    case 0x21dcc: case 0x21dec: case 0x21e34: case 0x21ea4: {
        unsigned pos = pc < 0x21e34 ? Y : X;
        int step = pc == 0x21dcc || pc == 0x21e34 ? -16 : 16;
        m68k_write16(pos, add16(m68k_read16(pos), step));
        return resume(pc == 0x21ea4 ? 24 : 34, 0x21eac);
    }
    case 0x21dd8:
        cmp8(CPU.d[0], 'D');
        return resume(22, CPU.z ? 0x21de0 : 0x21df8);
    case 0x21de0:
        cmp16(m68k_read16(Y), 84);
        return resume(34, cond_ge() ? 0x21eb0 : 0x21dec);
    case 0x21df8:
        cmp8(CPU.d[0], 'L');
        return resume(22, CPU.z ? 0x21e00 : 0x21e40);
    case 0x21e00:
        cmp16(m68k_read16(X), 84);
        return resume(34, cond_gt() ? 0x21e34 : 0x21e0c);
    case 0x21e0c:
        m68k_write16(X, 228);
        word(0, add16(m68k_read16(Y), -16));
        cmp16(CPU.d[0], 52);
        return resume(70, cond_ge() ? 0x21e2a : 0x21e26);
    case 0x21e26:
        move_word(0, 84);
        return resume(8, 0x21e2a);
    case 0x21e2a: case 0x21e9a:
        m68k_write16(Y, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(26, 0x21eac);
    case 0x21e40:
        cmp8(CPU.d[0], 'R');
        return resume(22, CPU.z ? 0x21e48 : 0x21eb0);
    case 0x21e48:
        cmp16(m68k_read16(Y), 84);
        return resume(34, cond_lt() ? 0x21e74 : 0x21e54);
    case 0x21e54:
        cmp16(m68k_read16(X), 212);
        return resume(34, cond_lt() ? 0x21e74 : 0x21e60);
    case 0x21e60:
        m68k_write16(X, 84);
        m68k_write16(Y, 52);
        flags_logic16(52);
        return resume(50, 0x21eac);
    case 0x21e74:
        cmp16(m68k_read16(X), 228);
        return resume(34, cond_lt() ? 0x21ea4 : 0x21e80);
    case 0x21e80:
        m68k_write16(X, 84);
        word(0, add16(m68k_read16(Y), 16));
        cmp16(CPU.d[0], 84);
        return resume(70, cond_gt() ? 0x21eb0 : 0x21e9a);
    case 0x21eac: case 0x21eb0:
        result(pc == 0x21eac ? UINT32_MAX : 0);
        return return_to_caller(24);
    case 0x21eb4:
        save_regs(2, 3, 1, 0);
        cmp16(m68k_read16(X), 212);
        return resume(62, cond_lt() ? 0x21eec : 0x21ec4);
    case 0x21ec4:
        cmp16(m68k_read16(Y), 84);
        return resume(34, cond_lt() ? 0x21eec : 0x21ed0);
    case 0x21ed0: case 0x21eec:
        if (pc == 0x21ed0) {
            m68k_write16(X, 212);
            m68k_write16(Y, 84);
        }
        m68k_write8(OK, pc == 0x21ed0);
        flags_logic8(pc == 0x21ed0);
        return resume(pc == 0x21ed0 ? 70 : 20, 0x21ef4);
    case 0x21ef4:
        byte(0, m68k_read8(OK));
        cmp8(CPU.d[0], m68k_read8(OLD_OK));
        return resume(42, CPU.z ? 0x21f66 : 0x21f04);
    case 0x21f04:
        word(2, m68k_read16(X));
        move_word(3, m68k_read16(Y));
        CPU.a[0] = sx16(m68k_read16(SPRITE));
        CPU.a[1] = LIST;
        return call(80, 0x1360, 0x21f1e);
    case 0x21f1e:
        CPU.a[0] = 0x22758;
        flags_logic8(m68k_read8(OK));
        return resume(46, CPU.z ? 0x21f34 : 0x21f2e);
    case 0x21f2e:
        CPU.a[0] = 0x22772;
        return resume(20, 0x21f34);
    case 0x21f7e: case 0x21f88:
        flags_logic16(m68k_read16(pc == 0x21f7e ? DY : DX));
        return resume(26, CPU.z ? pc + 10 : 0x21fc2);
    case 0x21f92:
        CPU.d[0] = 10 * ((uint16_t)(m68k_read16(Y) - 52) >> 4);
        word(1, (uint16_t)(m68k_read16(X) - 84) >> 4);
        word(0, add16(CPU.d[0], CPU.d[1]));
        CPU.a[0] = 0x21fc6;
        move_word(0, sx8(m68k_read8(CPU.a[0] + sx16(CPU.d[0]))));
        return return_to_caller(244);
    case 0x21fc2:
        result(0);
        return return_to_caller(24);
    case 0x21fe4:
        m68k_write16(X, 212);
        m68k_write16(Y, 84);
        result(0);
        m68k_write16(DX, 0);
        m68k_write16(DY, 0);
        return return_to_caller(96);
    default: abort();
    }
}

native_fn options_cursor_lookup(uint32_t pc) {
    if (pc >= 0x21b90 && pc <= 0x21c12) return create;
    if (pc >= 0x21c16 && pc <= 0x21cf0) return list;
    if (pc >= 0x21d06 && pc <= 0x21d3c) return slide;
    if (pc >= 0x21d40 && pc <= 0x21d86) return create;
    if (pc >= 0x21db4 && pc <= 0x21fe4) {
        if (pc == 0x21f34 || pc == 0x21f44) return create;
        if (pc >= 0x21f66 && pc <= 0x21f78) return slide;
        return keyboard;
    }
    if (pc == 0x222a2 || pc == 0x222b8 || pc == 0x22368 || pc == 0x2237e) return create;
    if ((pc >= 0x22316 && pc <= 0x22328) || (pc >= 0x223d0 && pc <= 0x223e2) ||
        (pc >= 0x224de && pc <= 0x22528)) return slide;
    return NULL;
}
