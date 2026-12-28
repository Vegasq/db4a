/* Wait for a command byte, servicing the DAC while the queue is empty.
 * Return the byte in A, advancing the read index modulo 64. */
static unsigned dequeue(void) {
    switch (Z80.pc) {
    case 0x01d1: push(bc()); return step(0x01d2, 11);
    case 0x01d2: push(hl()); return step(0x01d3, 11);
    case 0x01d3: return call(SERVICE_DAC, 0x01d6);
    case 0x01d6: return call(REFILL_DAC, 0x01d9);
    case 0x01d9: Z80.a = read8(QUEUE_IN); return step(0x01dc, 13);
    case 0x01dc: Z80.b = Z80.a; return step(0x01dd, 4);
    case 0x01dd: Z80.a = read8(QUEUE_OUT); return step(0x01e0, 13);
    case 0x01e0: cmp(Z80.b); return step(0x01e1, 4);
    case 0x01e1: return branch(zero(), 0x01d3, 0x01e3);
    case 0x01e3: Z80.b = 0x00; return step(0x01e5, 7);
    case 0x01e5: Z80.c = Z80.a; return step(0x01e6, 4);
    case 0x01e6: set_hl(QUEUE_BASE); return step(0x01e9, 10);
    case 0x01e9: return call(SERVICE_DAC, 0x01ec);
    case 0x01ec: set_hl(add_pair(hl(), bc())); return step(0x01ed, 11);
    case 0x01ed: Z80.a = inc(Z80.a); return step(0x01ee, 4);
    case 0x01ee: logic(Z80.a & 0x3f, ZF_H); return step(0x01f0, 7);
    case 0x01f0: write8(QUEUE_OUT, Z80.a); return step(0x01f3, 13);
    case 0x01f3: Z80.a = read8(hl()); return step(0x01f4, 7);
    case 0x01f4: set_hl(pop()); return step(0x01f5, 10);
    case 0x01f5: set_bc(pop()); return step(0x01f6, 10);
    case 0x01f6: return ret();
    default: fail("unexpected PC in dequeue");
    }
}

/* Copy a span through the 32 KiB window. Split on a bank crossing. */
static unsigned banked_copy(void) {
    switch (Z80.pc) {
    case 0x01f9: return call(SERVICE_DAC, 0x01fc);
    case 0x01fc: push(Z80.ix); return indexed(0x01fe, 15);
    case 0x01fe: Z80.ix = BUS_HOLD; return indexed(0x0202, 14);
    case 0x0202: write16(SOURCE_LOW, hl()); return step(0x0205, 16);
    case 0x0205: Z80.h &= 0x7f; return step(0x0207, 8);
    case 0x0207: Z80.b = 0x00; return step(0x0209, 7);
    case 0x0209: Z80.c = dec(Z80.c); return step(0x020a, 4);
    case 0x020a: set_hl(add_pair(hl(), bc())); return step(0x020b, 11);
    case 0x020b: test_bit(Z80.h, 7, false); return step(0x020d, 8);
    case 0x020d: return branch(!zero(), 0x021a, 0x020f);
    case 0x020f: set_hl(read16(SOURCE_LOW)); return step(0x0212, 16);
    case 0x0212: Z80.c = inc(Z80.c); return step(0x0213, 4);
    case 0x0213: Z80.b = Z80.a; return step(0x0214, 4);
    case 0x0214: return call(BANK_AND_TRANSFER, 0x0217);
    case 0x0217: Z80.ix = pop(); return indexed(0x0219, 14);
    case 0x0219: return ret();
    case 0x021a: Z80.b = Z80.a; return step(0x021b, 4);
    case 0x021b: push(bc()); return step(0x021c, 11);
    case 0x021c: push(hl()); return step(0x021d, 11);
    case 0x021d: Z80.a = Z80.c; return step(0x021e, 4);
    case 0x021e: subtract(Z80.l, 0, false); return step(0x021f, 4);
    case 0x021f: Z80.c = Z80.a; return step(0x0220, 4);
    case 0x0220: set_hl(read16(SOURCE_LOW)); return step(0x0223, 16);
    case 0x0223: return call(BANK_AND_TRANSFER, 0x0226);
    case 0x0226: set_hl(pop()); return step(0x0227, 10);
    case 0x0227: set_bc(pop()); return step(0x0228, 10);
    case 0x0228: Z80.c = Z80.l; return step(0x0229, 4);
    case 0x0229: Z80.c = inc(Z80.c); return step(0x022a, 4);
    case 0x022a: Z80.a = read8(SOURCE_HIGH); return step(0x022d, 13);
    case 0x022d: logic(Z80.a & 0x80, ZF_H); return step(0x022f, 7);
    case 0x022f: add(0x80, 0); return step(0x0231, 7);
    case 0x0231: Z80.h = Z80.a; return step(0x0232, 4);
    case 0x0232: Z80.l = 0x00; return step(0x0234, 7);
    case 0x0234: return branch(!carry(), 0x0237, 0x0236);
    case 0x0236: Z80.b = inc(Z80.b); return step(0x0237, 4);
    case 0x0237: return call(BANK_AND_TRANSFER, 0x023a);
    case 0x023a: Z80.ix = pop(); return indexed(0x023c, 14);
    case 0x023c: return ret();
    default: fail("unexpected PC in banked_copy");
    }
}

/* Select the bank serially at $6000 and transfer in bursts of six
 * bytes. The first two bytes under IX are the hold and busy flags. */
static unsigned bank_and_transfer(void) {
    switch (Z80.pc) {
    case 0x023d: return call(SERVICE_DAC, 0x0240);
    case 0x0240: push(de()); return step(0x0241, 11);
    case 0x0241: set_de(BANK_PORT); return step(0x0244, 10);
    case 0x0244: Z80.a = Z80.h; return step(0x0245, 4);
    case 0x0245: Z80.a = left(Z80.a, Z80.a >> 7, false); return step(0x0247, 8);
    case 0x0247: write8(de(), Z80.a); return step(0x0248, 7);
    case 0x0248: Z80.a = Z80.b; return step(0x0249, 4);
    /* The low bit came from H. Shift out the eight high address bits. */
    case 0x0249: case 0x024b: case 0x024d: case 0x024f:
    case 0x0251: case 0x0253: case 0x0255: case 0x0257:
        write8(de(), Z80.a);
        return step(Z80.pc+1, 7);
    case 0x024a: case 0x024c: case 0x024e: case 0x0250:
    case 0x0252: case 0x0254: case 0x0256:
        Z80.a = right(Z80.a, carry(), true);
        return step(Z80.pc+1, 4);
    case 0x0258: set_de(pop()); return step(0x0259, 10);
    case 0x0259: Z80.h |= 0x80; return step(0x025b, 8);
    case 0x025b: Z80.a = Z80.c; return step(0x025c, 4);
    case 0x025c: Z80.b = 0x00; return step(0x025e, 7);
    case 0x025e: return call(SERVICE_DAC, 0x0261);
    case 0x0261: write8(Z80.ix + 1, indexed_bit_byte(Z80.ix + 1) | 0x01); return indexed(0x0265, 23);
    case 0x0265: subtract(0x07, 0, false); return step(0x0267, 7);
    case 0x0267: return branch(carry(), 0x027a, 0x0269);
    case 0x0269: Z80.c = 0x06; return step(0x026b, 7);
    case 0x026b: test_bit(indexed_bit_byte(Z80.ix), 0, true); return indexed(0x026f, 20);
    case 0x026f: return branch(!zero(), 0x028d, 0x0271);
    case 0x0271: return block_copy(0x0273);
    case 0x0273: return call(SERVICE_DAC, 0x0276);
    case 0x0276: subtract(0x06, 0, false); return step(0x0278, 7);
    case 0x0278: return branch(!carry(), 0x0269, 0x027a);
    case 0x027a: add(0x07, 0); return step(0x027c, 7);
    case 0x027c: Z80.c = Z80.a; return step(0x027d, 4);
    case 0x027d: test_bit(indexed_bit_byte(Z80.ix), 0, true); return indexed(0x0281, 20);
    case 0x0281: return branch(!zero(), 0x02a0, 0x0283);
    case 0x0283: return block_copy(0x0285);
    case 0x0285: return call(SERVICE_DAC, 0x0288);
    case 0x0288: write8(Z80.ix + 1, indexed_bit_byte(Z80.ix + 1) & 0xfe); return indexed(0x028c, 23);
    case 0x028c: return ret();
    case 0x028d: write8(Z80.ix + 1, indexed_bit_byte(Z80.ix + 1) & 0xfe); return indexed(0x0291, 23);
    case 0x0291: return call(SERVICE_DAC, 0x0294);
    case 0x0294: test_bit(indexed_bit_byte(Z80.ix), 0, true); return indexed(0x0298, 20);
    case 0x0298: return branch(!zero(), 0x0291, 0x029a);
    case 0x029a: write8(Z80.ix + 1, indexed_bit_byte(Z80.ix + 1) | 0x01); return indexed(0x029e, 23);
    case 0x029e: return step(0x0271, 12);
    case 0x02a0: write8(Z80.ix + 1, indexed_bit_byte(Z80.ix + 1) & 0xfe); return indexed(0x02a4, 23);
    case 0x02a4: return call(SERVICE_DAC, 0x02a7);
    case 0x02a7: test_bit(indexed_bit_byte(Z80.ix), 0, true); return indexed(0x02ab, 20);
    case 0x02ab: return branch(!zero(), 0x02a4, 0x02ad);
    case 0x02ad: write8(Z80.ix + 1, indexed_bit_byte(Z80.ix + 1) | 0x01); return indexed(0x02b1, 23);
    case 0x02b1: return step(0x0283, 12);
    default: fail("unexpected PC in bank_and_transfer");
    }
}
