/* State, clock and IM 1 interrupt delivery shared by the standalone
 * sound driver and the reference interpreter. */
#include "z80.h"

z80_t Z80;

/* Optional execution profile, for finding where the driver actually sits. */
unsigned long z80_pc_hits[0x2000];
int z80_profiling;

void z80_reset(void) {
    Z80.pc = 0; Z80.sp = 0xFFFF; Z80.i = Z80.r = 0;
    Z80.iff1 = Z80.iff2 = false; Z80.im = 0; Z80.halted = false;
    Z80.a = Z80.f = 0xFF;
}

unsigned long z80_instructions;   /* for the audio work: instructions retired */
unsigned long z80_pchist[65536];  /* full PC, to find the exact loop */

void z80_run(uint64_t until) {
    while (Z80.cycles < until) {
        /* Checked before every instruction, because the whole point of a level
           is that the driver can accept it at any moment while it is held. */
        if (Z80.irq_line) {
            if (Z80.cycles >= Z80.irq_until) Z80.irq_line = false;
            else if (Z80.iff1)               z80_irq();
        }
        z80_pchist[Z80.pc & 0xFFFF]++;
        z80_run_step();
        z80_instructions++;
    }
}

void z80_irq_assert(uint64_t until) {
    Z80.irq_line  = true;
    Z80.irq_until = until;
}

unsigned long z80_irq_taken, z80_irq_dropped;

void z80_irq(void) {
    if (!Z80.iff1) { z80_irq_dropped++; return; }
    z80_irq_taken++;
    Z80.irq_line = false;                 /* acknowledged */
    Z80.halted = false;
    Z80.iff1 = Z80.iff2 = false;
    z80_write(--Z80.sp, Z80.pc >> 8);
    z80_write(--Z80.sp, Z80.pc);
    Z80.pc = 0x0038;              /* IM 1 is what Mega Drive drivers use */
    Z80.cycles += 13;
}
