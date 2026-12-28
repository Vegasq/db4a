/* The 14 action descriptors have a name pointer at +2. The cartridge
 * uses a signed byte ordering after folding A..Z to lower case. */
#include "unit_internal.h"

static uint32_t find_action(void) {
    switch (m68k_cur_block) {
    case 0x130b0:
        save_regs(3, 3, 2, 3);
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        result(CPU.a[2]);
        return resume(66, CPU.z ? 0x130e8 : 0x130bc);
    case 0x130bc:
        CPU.d[3] = 0;
        result(2);
        CPU.a[3] = 0x6cef2 + 2;
        return resume(44, 0x130c8);
    case 0x130c8:
        push_long(CPU.a[2]);
        push_long(m68k_read32(CPU.a[3]));
        return call(64, 0x29a34, 0x130d2);
    case 0x130d2:
        CPU.a[7] += 8;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x130d8 : 0x130dc);
    case 0x130d8:
        move_word(0, CPU.d[3]);
        return resume(14, 0x130ea);
    case 0x130dc:
        CPU.a[3] += 12;
        word(3, add16(CPU.d[3], 1));
        cmp16(CPU.d[3], 14);
        return resume(46, cond_lt() ? 0x130c8 : 0x130e8);
    case 0x130e8:
        result(UINT32_MAX);
        return resume(8, 0x130ea);
    case 0x130ea:
        restore_regs(3, 3, 2, 3);
        return return_to_caller(52);
    default: abort();
    }
}

/* The counted form ($299E4) consumes embedded zeroes. The other
 * ($29A34) terminates on the first matching pair of zeroes. */
static uint32_t compare(void) {
    uint32_t pc = m68k_cur_block;
    bool counted = pc < 0x29a34;
    unsigned lhs = counted ? 2 : 3, rhs = lhs + 1;
    uint32_t done = counted ? 0x29a30 : 0x29a7a;
    switch (pc) {
    case 0x299e4: case 0x29a34: {
        uint32_t sp = CPU.a[7];
        save_regs(3, rhs, 1, 0);
        CPU.a[0] = m68k_read32(sp + 4);
        CPU.a[1] = m68k_read32(sp + 8);
        if (counted) {
            CPU.d[1] = m68k_read32(sp + 12);
            flags_logic32(CPU.d[1]);
            return resume(72, 0x29a2a);
        }
        CPU.d[2] = 'Z';
        CPU.d[1] = 'A';
        flags_logic32(CPU.d[1]);
        return resume(76, 0x29a44);
    }
    case 0x299f4: case 0x29a44:
        if (counted) CPU.d[1] = sub32(CPU.d[1], 1);
        byte(lhs, m68k_read8(CPU.a[0]++));
        cmp8(CPU.d[lhs], counted ? 'A' : CPU.d[1]);
        if (counted) return resume(46, cond_lt() ? 0x29a08 : 0x299fe);
        return resume(22, cond_lt() ? 0x29a52 : 0x29a4a);
    case 0x299fe: case 0x29a4a:
        cmp8(CPU.d[lhs], counted ? 'Z' : CPU.d[2]);
        if (counted) return resume(22, cond_gt() ? 0x29a08 : 0x29a04);
        return resume(14, cond_gt() ? 0x29a52 : 0x29a4e);
    case 0x29a08: case 0x29a52:
        byte(rhs, m68k_read8(CPU.a[1]++));
        cmp8(CPU.d[rhs], 'A');
        return resume(30, pc + (cond_lt() ? 18 : 8));
    case 0x29a10: case 0x29a5a:
        cmp8(CPU.d[rhs], 'Z');
        return resume(22, pc + (cond_gt() ? 10 : 6));
    case 0x29a04: case 0x29a4e: case 0x29a16: case 0x29a60: {
        unsigned i = (pc == 0x29a04 || pc == 0x29a4e) ? lhs : rhs;
        CPU.z = !(CPU.d[i] & 32);
        CPU.d[i] |= 32;
        return resume(12, pc + 4);
    }
    case 0x29a1a: case 0x29a64:
        cmp8(CPU.d[lhs], CPU.d[rhs]);
        return resume(14, pc + (cond_le() ? 8 : 4));
    case 0x29a22: case 0x29a6c:
        cmp8(CPU.d[lhs], CPU.d[rhs]);
        return resume(14, pc + (cond_ge() ? 8 : 4));
    case 0x29a1e: case 0x29a68: case 0x29a26: case 0x29a70:
        result(pc == 0x29a1e || pc == 0x29a68 ? 1 : UINT32_MAX);
        return resume(18, done);
    case 0x29a2a:
        flags_logic32(CPU.d[1]);
        return resume(14, CPU.z ? 0x29a2e : 0x299f4);
    case 0x29a74:
        flags_logic8(CPU.d[3]);
        return resume(14, CPU.z ? 0x29a78 : 0x29a44);
    case 0x29a2e: case 0x29a78:
        result(counted ? CPU.d[1] : 0);
        return resume(counted ? 4 : 8, done);
    case 0x29a30: case 0x29a7a:
        restore_regs(3, rhs, 1, 0);
        if (counted) flags_logic32(CPU.d[3]);   /* MOVE.L, vs MOVEM.L */
        return return_to_caller(counted ? 28 : 44);
    default: abort();
    }
}

static uint32_t uppercase(void) {
    switch (m68k_cur_block) {
    case 0x29a80:
        save_regs(3, 3, 2, 2);
        CPU.a[2] = CPU.a[1] = m68k_read32(CPU.a[7] + 12);
        byte(3, m68k_read8(CPU.a[2]));
        CPU.d[2] = 5;
        CPU.d[1] = 'z';
        result('a');
        return resume(90, 0x29aa4);
    case 0x29a94:
        cmp8(CPU.d[3], CPU.d[0]);
        return resume(14, cond_lt() ? 0x29aa0 : 0x29a98);
    case 0x29a98:
        cmp8(CPU.d[3], CPU.d[1]);
        return resume(14, cond_gt() ? 0x29aa0 : 0x29a9c);
    case 0x29a9c:
        CPU.d[3] &= ~(1u << (CPU.d[2] & 31));
        m68k_write8(CPU.a[2], CPU.d[3]);
        flags_logic8(CPU.d[3]);
        return resume(18, 0x29aa0);
    case 0x29aa0:
        byte(3, m68k_read8(++CPU.a[2]));
        flags_logic8(CPU.d[3]);
        return resume(24, 0x29aa4);
    case 0x29aa4:
        flags_logic8(CPU.d[3]);
        return resume(14, CPU.z ? 0x29aa8 : 0x29a94);
    case 0x29aa8:
        CPU.a[0] = CPU.a[1];
        restore_regs(3, 3, 2, 2);
        return return_to_caller(48);
    default: abort();
    }
}

native_fn action_names_lookup(uint32_t pc) {
    if (pc <= 0x130ea) return find_action;
    if (pc <= 0x29a7a) return compare;
    return uppercase;
}
