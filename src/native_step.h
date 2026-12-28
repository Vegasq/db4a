/* Register and guest stack operations shared by native 68000 blocks.
 * Each step returns its continuation to the scheduler. */
#ifndef DB4A_NATIVE_STEP_H
#define DB4A_NATIVE_STEP_H
#include "m68k.h"

static inline uint32_t resume(unsigned cycles, uint32_t pc) {
    CPU.cycles += cycles;
    return pc;
}

static inline void byte(unsigned reg, uint8_t value) {
    CPU.d[reg] = (CPU.d[reg] & 0xffffff00u) | value;
}

static inline void word(unsigned reg, uint16_t value) {
    CPU.d[reg] = (CPU.d[reg] & 0xffff0000u) | value;
}

static inline void move_word(unsigned reg, uint16_t value) {
    word(reg, value);
    flags_logic16(value);
}

/* The 68000 DIVU instruction leaves the register unchanged on overflow.
 * A quotient that does fit shares the register with the remainder. */
static inline void divide_word(unsigned reg, uint16_t divisor) {
    if (!divisor) {
        m68k_div_by_zero();
        return;
    }
    uint32_t dividend = CPU.d[reg];
    uint32_t quotient = dividend / divisor;
    if (quotient > 0xffff) {
        CPU.v = CPU.n = 1;
        CPU.c = CPU.z = 0;
        return;
    }
    CPU.d[reg] = ((dividend % divisor) << 16) | quotient;
    flags_logic16(quotient);
}

/* DBRA decrements only the low word, leaving the flags intact. */
static inline bool dbra_word(unsigned reg) {
    word(reg, CPU.d[reg] - 1);
    return (uint16_t)CPU.d[reg] != UINT16_MAX;
}

static inline void result(uint32_t value) {
    CPU.d[0] = value;
    flags_logic32(value);
}

static inline void save(uint32_t value) {
    CPU.a[7] -= 4;
    m68k_write32(CPU.a[7], value);
}

static inline uint32_t restore(void) {
    uint32_t value = m68k_read32(CPU.a[7]);
    CPU.a[7] += 4;
    return value;
}

static inline uint32_t return_to_caller(unsigned cycles) {
    return resume(cycles, restore());
}

/* MOVEM.L for contiguous register ranges, inclusive. A first register
 * above the last one skips that bank. Neither direction changes CCR. */
static inline void save_regs(int d0, int dn, int a0, int an) {
    for (int i = an; i >= a0; --i) save(CPU.a[i]);
    for (int i = dn; i >= d0; --i) save(CPU.d[i]);
}

static inline void restore_regs(int d0, int dn, int a0, int an) {
    for (int i = d0; i <= dn; ++i) CPU.d[i] = restore();
    for (int i = a0; i <= an; ++i) CPU.a[i] = restore();
}

static inline uint32_t swap32(uint32_t value) {
    return (value << 16) | (value >> 16);
}

/* LINK A6,#-bytes and UNLK A6 do not disturb the condition codes. */
static inline uint32_t link_frame(unsigned bytes) {
    save(CPU.a[6]);
    CPU.a[6] = CPU.a[7];
    CPU.a[7] -= bytes;
    return CPU.a[6];
}

static inline uint32_t leave_frame(unsigned cycles) {
    CPU.a[7] = CPU.a[6];
    CPU.a[6] = restore();
    return return_to_caller(cycles);
}

static inline void push_long(uint32_t value) {
    save(value);
    flags_logic32(value);
}

static inline void push_word(uint16_t value) {
    CPU.a[7] -= 2;
    m68k_write16(CPU.a[7], value);
    flags_logic16(value);
}

static inline void mask_interrupts(void) {
    CPU.a[7] -= 2;
    m68k_write16(CPU.a[7], get_sr());
    set_sr(get_sr() | 0x700);
}

static inline void restore_sr(void) {
    uint16_t sr = m68k_read16(CPU.a[7]);
    CPU.a[7] += 2;
    set_sr(sr);
}

static inline uint32_t call(unsigned cycles, uint32_t target, uint32_t back) {
    save(back);
    return resume(cycles, target);
}

#endif
