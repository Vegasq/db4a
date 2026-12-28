/* Cartridge long division. D1 is the dividend, D0 the divisor.
 * The three public entry points share continuations in A0 and on
 * the guest stack. A block may be interrupted before either return. */
#include "unit_internal.h"

/* An overflowing quotient for a 16-bit divisor needs two DIVUs.
 * The first remainder becomes the high word of the second dividend.
 * The low word is saved on the guest stack even though A7 is restored
 * before the block ends. */
static void split_dividend(bool remainder) {
    push_word(CPU.d[1]);
    CPU.d[1] >>= 16;
    divide_word(1, CPU.d[0]);
    unsigned reg = remainder ? 1 : 2;
    CPU.d[reg] = CPU.d[1];
    move_word(reg, m68k_read16(CPU.a[7]));
    CPU.a[7] += 2;
    divide_word(reg, CPU.d[0]);
    if (!remainder) {
        CPU.d[1] <<= 16;
        move_word(1, CPU.d[2]);
    }
}

/* A wider divisor is shifted down in groups of four bits to make
 * a trial quotient. D2 holds trial * divisor - dividend. A1 records
 * overflow from the high product and the carry between the halves.
 * Preserve both, including the correction made after returning via A0. */
static uint32_t wide_division(void) {
    switch (m68k_cur_block) {
    case 0x49b76:
        push_long(CPU.d[1]);
        move_word(2, CPU.d[2] & 0xff00);
        return resume(36, CPU.z ? 0x49b7e : 0x49bb6);
    case 0x49b7e:
        move_word(2, CPU.a[1] & 0xf0);
        return resume(26, CPU.z ? 0x49b86 : 0x49bce);
    case 0x49bb6:
        move_word(2, CPU.d[2] & 0xf000);
        return resume(22, CPU.z ? 0x49bbc : 0x49bc6);
    case 0x49b86: case 0x49bce: {
        unsigned shift = m68k_cur_block == 0x49b86 ? 4 : 8;
        CPU.d[2] = CPU.d[0] >> shift;
        CPU.d[1] = lsr32(CPU.d[1], shift);
        return resume(shift == 4 ? 36 : 46, 0x49b8c);
    }
    case 0x49bbc:
        CPU.d[2] = rol32(CPU.a[1], 4);
        CPU.d[1] = lsr32(CPU.d[1], 12);
        return resume(62, 0x49b8c);
    case 0x49bc6:
        word(2, CPU.a[1]);
        CPU.d[1] >>= 16;
        flags_logic32(CPU.d[1]);
        return resume(22, 0x49b8c);
    case 0x49b8c: {
        divide_word(1, CPU.d[2]);
        uint32_t trial = (uint16_t)CPU.d[1];
        uint32_t hi = trial * (uint16_t)CPU.a[1];
        uint32_t lo = trial * (uint16_t)CPU.d[0];
        unsigned carry = ((lo >> 16) + (uint16_t)hi) >> 16;
        CPU.a[1] = sx16(2 * (hi >> 16) + carry);
        CPU.d[2] = sub32((hi << 16) + lo, restore());
        return resume(346, cond_ls() ? 0x49bae : 0x49ba8);
    }
    case 0x49ba8: case 0x49b24: {
        uint32_t pc = m68k_cur_block;
        word(1, CPU.d[1] - 1);
        CPU.d[2] = sub32(CPU.d[2], CPU.d[0]);
        return resume(26, cond_hi() ? pc : pc + 6);
    }
    default: abort();
    }
}

/* $049B42 selects a signed quotient, $049B18 an unsigned one.
 * Opposite signs leave the return address stacked for the negation.
 * Otherwise the signed path consumes it before dividing. */
static uint32_t quotient(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x49b42:
        flags_logic32(CPU.d[1]);
        return resume(14, CPU.n ? 0x49b30 : 0x49b46);
    case 0x49b46:
        flags_logic32(CPU.d[0]);
        return resume(14, CPU.n ? 0x49b3a : 0x49b4a);
    case 0x49b30:
        CPU.d[1] = sub32(0, CPU.d[1]);
        flags_logic32(CPU.d[0]);
        return resume(20, CPU.n ? 0x49b36 : 0x49b3c);
    case 0x49b36: case 0x49b3a:
        CPU.d[0] = sub32(0, CPU.d[0]);
        return pc == 0x49b36 ? resume(16, 0x49b4a) : resume(6, 0x49b3c);
    case 0x49b3c:
        CPU.a[0] = 0x49b2c;
        return resume(26, 0x49b4c);
    case 0x49b4a:
        CPU.a[0] = restore();
        return resume(12, 0x49b4c);
    case 0x49b18:
        CPU.a[0] = 0x49b1e;
        return resume(26, 0x49b4c);
    case 0x49b4c:
        CPU.a[1] = sx16(CPU.d[0] >> 16);
        move_word(2, CPU.a[1]);
        return resume(26, CPU.z ? 0x49b56 : 0x49b76);
    case 0x49b56:
        divide_word(1, CPU.d[0]);
        return resume(150, CPU.v ? 0x49b62 : 0x49b5a);
    case 0x49b62:
        split_dividend(false);
        return resume(330, CPU.a[0]);
    case 0x49b5a: case 0x49bae:
        CPU.d[1] &= 0xffff;
        flags_logic32(CPU.d[1]);
        return resume(24, CPU.a[0]);
    case 0x49b1e:
        cmp32(CPU.a[1], 0);
        return resume(20, CPU.z ? 0x49b2e : 0x49b24);
    case 0x49b2c:
        CPU.d[1] = sub32(0, CPU.d[1]);
        return resume(6, 0x49b2e);
    case 0x49b2a: case 0x49b2e:
        return return_to_caller(16);
    default: abort();
    }
}

/* $049BFC computes an unsigned remainder. $049C1C takes the absolute
 * values first and chooses the return address by the dividend's sign. */
static uint32_t remainder_step(void) {
    switch (m68k_cur_block) {
    case 0x49bfc:
        push_long(CPU.a[2]);
        save(0x49c14);
        CPU.a[0] = 0x49b1e;
        return resume(94, 0x49c2c);
    case 0x49c1c:
        push_long(CPU.a[2]);
        flags_logic32(CPU.d[0]);
        return resume(28, CPU.n ? 0x49c22 : 0x49c24);
    case 0x49c22:
        CPU.d[0] = sub32(0, CPU.d[0]);
        return resume(6, 0x49c24);
    case 0x49c24:
        flags_logic32(CPU.d[1]);
        return resume(14, CPU.n ? 0x49c60 : 0x49c28);
    case 0x49c28:
        CPU.a[0] = 0x49c14;
        return resume(16, 0x49c2c);
    case 0x49c60:
        CPU.d[1] = sub32(0, CPU.d[1]);
        CPU.a[0] = 0x49c68;
        return resume(32, 0x49c2c);
    case 0x49c68:
        CPU.d[1] = CPU.d[2];
        flags_logic32(CPU.d[1]);
        CPU.a[2] = restore();
        return return_to_caller(32);
    case 0x49c2c:
        CPU.a[1] = sx16(CPU.d[0] >> 16);
        move_word(2, CPU.a[1]);
        return resume(26, CPU.z ? 0x49c46 : 0x49c36);
    case 0x49c36:
        CPU.a[2] = 0x49b76u - 0x49c42u;
        return resume(46, 0x49b76);
    case 0x49c46:
        divide_word(1, CPU.d[0]);
        return resume(150, CPU.v ? 0x49c4a : 0x49c56);
    case 0x49c4a:
        split_dividend(true);
        return resume(306, 0x49c56);
    case 0x49c56:
        CPU.d[1] = CPU.d[2] = sub32(0, CPU.d[1] >> 16);
        flags_logic32(CPU.d[2]);
        return resume(30, CPU.a[0]);
    case 0x49c14:
        CPU.d[1] = sub32(0, CPU.d[2]);
        CPU.a[2] = restore();
        return return_to_caller(38);
    default: abort();
    }
}

native_fn division_lookup(uint32_t pc) {
    if (pc == 0x49b24 || (pc >= 0x49b76 && pc <= 0x49bce && pc != 0x49bae))
        return wide_division;
    if ((pc >= 0x49b18 && pc <= 0x49b62) || pc == 0x49bae) return quotient;
    if (pc >= 0x49bfc && pc <= 0x49c68) return remainder_step;
    return NULL;
}
