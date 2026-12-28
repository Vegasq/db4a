/* The driver patches the entry and decoder in place. When active,
 * the alternate registers carry the YM port, timer mode and sample pointer. */
static unsigned service_dac(void) {
    switch (Z80.pc) {
    case 0x02b7:
        switch (ram[0x02b7]) {
        case 0x18: return step(0x02df, 12);
        case 0xc9: return ret();
        case 0xd9: swap_pairs(); return step(0x02b8, 4);
        default: fail("unknown driver patch");
        }
    case 0x02b8: swap_af(); return step(0x02b9, 4);

    /* Wait for Timer A, restart it and fetch the next sample. */
    case 0x02b9: write8(hl(), 0x27); return step(0x02bb, 10);
    case 0x02bb: test_bit(read8(hl()), 0, true); return step(0x02bd, 12);
    case 0x02bd: return step(zero() ? 0x02bb : 0x02c0, 10);
    case 0x02c0: Z80.l = inc(Z80.l); return step(0x02c1, 4);
    case 0x02c1: write8(hl(), Z80.b); return step(0x02c2, 7);
    case 0x02c2: Z80.l = dec(Z80.l); return step(0x02c3, 4);
    case 0x02c3: Z80.a = read8(de()); return step(0x02c4, 7);
    case 0x02c4:
        switch (ram[0x02c4]) {
        case 0x18: return step(0x02ec, 12);
        case 0x00: return step(0x02c5, 4);
        default: fail("unknown driver patch");
        }
    case 0x02c5: return step(0x02c6, 4);
    case 0x02c6: return step(0x02c7, 4);
    case 0x02c7: Z80.e = inc(Z80.e); return step(0x02c8, 4);
    case 0x02c8: write8(hl(), 0x2a); return step(0x02ca, 10);
    case 0x02ca: set_hl(hl()+1); return step(0x02cb, 6);
    case 0x02cb: write8(hl(), Z80.a); return step(0x02cc, 7);
    case 0x02cc: Z80.l = dec(Z80.l); return step(0x02cd, 4);
    case 0x02cd: swap_af(); return step(0x02ce, 4);
    case 0x02ce: swap_pairs(); return step(0x02cf, 4);
    case 0x02cf:
        switch (ram[0x02cf]) {
        case 0xc9: return ret();
        case 0x00: return step(0x02d0, 4);
        default: fail("unknown driver patch");
        }

    /* Restore the saved branch after a temporary single sample. */
    case 0x02d0: swap_af(); return step(0x02d1, 4);
    case 0x02d1: Z80.a = read8(SAVED_ENTRY); return step(0x02d4, 13);
    case 0x02d4: write8(DAC_ENTRY, Z80.a); return step(0x02d7, 13);
    case 0x02d7: Z80.a = read8(SAVED_JUMP); return step(0x02da, 13);
    case 0x02da: write8(DAC_JUMP, Z80.a); return step(0x02dd, 13);
    case 0x02dd: swap_af(); return step(0x02de, 4);
    case 0x02de: return ret();

    /* Install the register swaps at the sample entry. */
    case 0x02df: swap_af(); return step(0x02e0, 4);
    case 0x02e0: Z80.a = 0xd9; return step(0x02e2, 7);
    case 0x02e2: write8(DAC_ENTRY, Z80.a); return step(0x02e5, 13);
    case 0x02e5: Z80.a = 0x08; return step(0x02e7, 7);
    case 0x02e7: write8(DAC_JUMP, Z80.a); return step(0x02ea, 13);
    case 0x02ea: swap_af(); return step(0x02eb, 4);
    case 0x02eb: return ret();

    /* Packed samples alternate between the two nibbles. */
    case 0x02ec: Z80.c = right(Z80.c, Z80.c & 1, false); return step(0x02ee, 8);
    case 0x02ee: return branch(carry(), 0x02f8, 0x02f0);
    case 0x02f0: Z80.a = left(Z80.a, carry(), true); return step(0x02f1, 4);
    case 0x02f1: Z80.a = left(Z80.a, carry(), true); return step(0x02f2, 4);
    case 0x02f2: Z80.a = left(Z80.a, carry(), true); return step(0x02f3, 4);
    case 0x02f3: Z80.a = left(Z80.a, carry(), true); return step(0x02f4, 4);
    case 0x02f4: logic(Z80.a & 0xf0, ZF_H); return step(0x02f6, 7);
    case 0x02f6: return step(0x02c8, 12);
    case 0x02f8: Z80.e = inc(Z80.e); return step(0x02f9, 4);
    case 0x02f9: return step(0x02f4, 12);
    default: fail("unexpected PC in service_dac");
    }
}

/* Compare the consumer and producer halves of the sample buffer,
 * update the source pointer and remaining length, or switch off the DAC. */
static unsigned refill_dac(void) {
    switch (Z80.pc) {
    case 0x0302:
        switch (ram[0x0302]) {
        case 0xc9: return ret();
        case 0x00: return step(0x0303, 4);
        default: fail("unknown driver patch");
        }
    case 0x0303: push(af()); return step(0x0304, 11);
    case 0x0304: Z80.a = read8(FILL_HALF); return step(0x0307, 13);
    case 0x0307: swap_pairs(); return step(0x0308, 4);
    case 0x0308: logic(Z80.a ^ Z80.e, 0); return step(0x0309, 4);
    case 0x0309: swap_pairs(); return step(0x030a, 4);
    case 0x030a: logic(Z80.a & 0x80, ZF_H); return step(0x030c, 7);
    case 0x030c: return branch(!zero(), 0x0314, 0x030e);
    case 0x030e: set_af(pop()); return step(0x030f, 10);
    case 0x030f: return ret();

    /* Prime the buffer, bypassing the half-buffer test. */
    case 0x0310: return call(CONSUME_TICK, 0x0313);
    case 0x0313: push(af()); return step(0x0314, 11);
    case 0x0314: return call(SERVICE_DAC, 0x0317);
    case 0x0317: push(bc()); return step(0x0318, 11);
    case 0x0318: push(de()); return step(0x0319, 11);
    case 0x0319: push(hl()); return step(0x031a, 11);
    case 0x031a: Z80.a = read8(REFILL_SIZE); return step(0x031d, 13);
    case 0x031d: cmp(0x07); return step(0x031f, 7);
    case 0x031f: return step(!carry() ? 0x03cc : 0x0322, 10);
    case 0x0322: set_hl(read16(SAMPLE_LEFT)); return step(0x0325, 16);
    case 0x0325: set_bc(0x0080); return step(0x0328, 10);
    case 0x0328: set_carry(); return step(0x0329, 4);
    case 0x0329: invert_carry(); return step(0x032a, 4);
    case 0x032a: subtract_pair(bc()); return step(0x032c, 19);
    case 0x032c: return branch(carry(), 0x035c, 0x032e);
    case 0x032e: return branch(zero(), 0x035c, 0x0330);
    case 0x0330: write16(SAMPLE_LEFT, hl()); return step(0x0333, 16);
    case 0x0333: Z80.d = 0x1f; return step(0x0335, 7);
    case 0x0335: Z80.a = read8(FILL_HALF); return step(0x0338, 13);
    case 0x0338: Z80.e = Z80.a; return step(0x0339, 4);
    case 0x0339: add(0x80, 0); return step(0x033b, 7);
    case 0x033b: write8(FILL_HALF, Z80.a); return step(0x033e, 13);
    case 0x033e: set_hl(read16(SAMPLE_LOW)); return step(0x0341, 16);
    case 0x0341: Z80.a = read8(SAMPLE_HIGH); return step(0x0344, 13);
    case 0x0344: return call(BANKED_COPY, 0x0347);
    case 0x0347: set_hl(read16(SAMPLE_LOW)); return step(0x034a, 16);
    case 0x034a: Z80.a = read8(SAMPLE_HIGH); return step(0x034d, 13);
    case 0x034d: set_bc(0x0080); return step(0x0350, 10);
    case 0x0350: set_hl(add_pair(hl(), bc())); return step(0x0351, 11);
    case 0x0351: add(0x00, carry()); return step(0x0353, 7);
    case 0x0353: write16(SAMPLE_LOW, hl()); return step(0x0356, 16);
    case 0x0356: write8(SAMPLE_HIGH, Z80.a); return step(0x0359, 13);
    case 0x0359: return step(0x03ea, 10);
    case 0x035c: Z80.a = Z80.l; return step(0x035d, 4);
    case 0x035d: add(0x80, 0); return step(0x035f, 7);
    case 0x035f: Z80.c = Z80.a; return step(0x0360, 4);
    case 0x0360: Z80.b = 0x00; return step(0x0362, 7);
    case 0x0362: push(bc()); return step(0x0363, 11);
    case 0x0363: Z80.d = 0x1f; return step(0x0365, 7);
    case 0x0365: Z80.a = read8(FILL_HALF); return step(0x0368, 13);
    case 0x0368: Z80.e = Z80.a; return step(0x0369, 4);
    case 0x0369: add(0x80, 0); return step(0x036b, 7);
    case 0x036b: write8(FILL_HALF, Z80.a); return step(0x036e, 13);
    case 0x036e: set_hl(read16(SAMPLE_LOW)); return step(0x0371, 16);
    case 0x0371: Z80.a = read8(SAMPLE_HIGH); return step(0x0374, 13);
    case 0x0374: return call(BANKED_COPY, 0x0377);
    case 0x0377: set_bc(pop()); return step(0x0378, 10);
    case 0x0378: Z80.a = read8(REFILL_SIZE); return step(0x037b, 13);
    case 0x037b: cmp(0x05); return step(0x037d, 7);
    case 0x037d: return step(!zero() ? 0x03cc : 0x0380, 10);
    case 0x0380: set_hl(read16(SAMPLE_LOW)); return step(0x0383, 16);
    case 0x0383: Z80.a = read8(SAMPLE_HIGH); return step(0x0386, 13);
    case 0x0386: push(bc()); return step(0x0387, 11);
    case 0x0387: set_hl(add_pair(hl(), bc())); return step(0x0388, 11);
    case 0x0388: add(0x00, carry()); return step(0x038a, 7);
    case 0x038a: set_bc(read16(0x142b)); return step(0x038e, 24);
    case 0x038e: set_carry(); return step(0x038f, 4);
    case 0x038f: invert_carry(); return step(0x0390, 4);
    case 0x0390: subtract_pair(bc()); return step(0x0392, 19);
    case 0x0392: subtract(0x00, carry(), false); return step(0x0394, 7);
    case 0x0394: write16(SAMPLE_LOW, hl()); return step(0x0397, 16);
    case 0x0397: write8(SAMPLE_HIGH, Z80.a); return step(0x039a, 13);
    case 0x039a: write16(SAMPLE_LEFT, bc()); return step(0x039e, 24);
    case 0x039e: set_bc(pop()); return step(0x039f, 10);
    case 0x039f: Z80.a = 0x80; return step(0x03a1, 7);
    case 0x03a1: subtract(Z80.c, 0, false); return step(0x03a2, 4);
    case 0x03a2: Z80.c = Z80.a; return step(0x03a3, 4);
    case 0x03a3: return step(zero() ? 0x03ea : 0x03a6, 10);
    case 0x03a6: set_hl(read16(SAMPLE_LEFT)); return step(0x03a9, 16);
    case 0x03a9: set_carry(); return step(0x03aa, 4);
    case 0x03aa: invert_carry(); return step(0x03ab, 4);
    case 0x03ab: subtract_pair(bc()); return step(0x03ad, 19);
    case 0x03ad: write16(SAMPLE_LEFT, hl()); return step(0x03b0, 16);
    case 0x03b0: set_hl(read16(SAMPLE_LOW)); return step(0x03b3, 16);
    case 0x03b3: Z80.a = read8(SAMPLE_HIGH); return step(0x03b6, 13);
    case 0x03b6: push(bc()); return step(0x03b7, 11);
    case 0x03b7: return call(BANKED_COPY, 0x03ba);
    case 0x03ba: set_bc(pop()); return step(0x03bb, 10);
    case 0x03bb: set_hl(read16(SAMPLE_LOW)); return step(0x03be, 16);
    case 0x03be: Z80.a = read8(SAMPLE_HIGH); return step(0x03c1, 13);
    case 0x03c1: set_hl(add_pair(hl(), bc())); return step(0x03c2, 11);
    case 0x03c2: add(0x00, carry()); return step(0x03c4, 7);
    case 0x03c4: write16(SAMPLE_LOW, hl()); return step(0x03c7, 16);
    case 0x03c7: write8(SAMPLE_HIGH, Z80.a); return step(0x03ca, 13);
    case 0x03ca: return step(0x03ea, 12);

    /* Disable both sample hooks and clear the DAC enable bit. */
    case 0x03cc: Z80.a = 0xc9; return step(0x03ce, 7);
    case 0x03ce: write8(DAC_ENTRY, Z80.a); return step(0x03d1, 13);
    case 0x03d1: write8(REFILL_ENTRY, Z80.a); return step(0x03d4, 13);
    case 0x03d4: set_hl(YM_ADDRESS); return step(0x03d7, 10);
    case 0x03d7: write8(hl(), 0x2b); return step(0x03d9, 10);
    case 0x03d9: set_hl(hl()+1); return step(0x03da, 6);
    case 0x03da: write8(hl(), 0x00); return step(0x03dc, 10);
    case 0x03dc: set_hl(0x17b1); return step(0x03df, 10);
    case 0x03df: write8(hl(), 0xc6); return step(0x03e1, 10);
    case 0x03e1: set_hl(hl()+1); return step(0x03e2, 6);
    case 0x03e2: set_hl(hl()+1); return step(0x03e3, 6);
    case 0x03e3: set_hl(hl()+1); return step(0x03e4, 6);
    case 0x03e4: set_hl(hl()+1); return step(0x03e5, 6);
    case 0x03e5: write8(hl(), 0x00); return step(0x03e7, 10);
    case 0x03e7: set_hl(hl()+1); return step(0x03e8, 6);
    case 0x03e8: write8(hl(), 0x00); return step(0x03ea, 10);
    case 0x03ea: set_hl(pop()); return step(0x03eb, 10);
    case 0x03eb: set_de(pop()); return step(0x03ec, 10);
    case 0x03ec: set_bc(pop()); return step(0x03ed, 10);
    case 0x03ed: set_af(pop()); return step(0x03ee, 10);
    case 0x03ee: return ret();
    default: fail("unexpected PC in refill_dac");
    }
}
