/* Choose the mode from bits 4 and 5 of the sample descriptor. */
static unsigned sample_mode(void) {
    switch (Z80.pc) {
    case 0x1714: Z80.a = read8(SAMPLE_FLAGS); return step(0x1717, 13);
    case 0x1717: test_bit(Z80.a, 5, false); return step(0x1719, 8);
    case 0x1719: return branch(!zero(), 0x1722, 0x171b);
    case 0x171b: test_bit(Z80.a, 4, false); return step(0x171d, 8);
    case 0x171d: return ret_if(zero(), 0x171e);
    case 0x171e: Z80.a = 0x06; return step(0x1720, 7);
    case 0x1720: return step(0x1724, 12);
    case 0x1722: Z80.a = 0x07; return step(0x1724, 7);
    case 0x1724: write8(REFILL_SIZE, Z80.a); return step(0x1727, 13);
    case 0x1727: return ret();
    default: fail("unexpected PC in sample_mode");
    }
}

/* Find a patch in the banked directory and copy it to the track. */
static unsigned load_patch(void) {
    switch (Z80.pc) {
    case 0x172a: return call(SELECT_TRACK, 0x172d);
    case 0x172d: return call(MULTIPLY, 0x1730);
    case 0x1730: write16(PATCH_POINTER, hl()); return step(0x1733, 16);
    case 0x1733: return call(DEQUEUE, 0x1736);
    case 0x1736: write8(Z80.ix + 13, Z80.a); return indexed(0x1739, 11);
    case 0x1739: Z80.d = 0x00; return step(0x173b, 7);
    case 0x173b: Z80.e = read8(Z80.ix + 13); return indexed(0x173e, 11);
    case 0x173e: Z80.e = left(Z80.e, 0, false); return step(0x1740, 8);
    case 0x1740: Z80.d = left(Z80.d, carry(), false); return step(0x1742, 8);
    case 0x1742: set_hl(read16(0x0aa5)); return step(0x1745, 16);
    case 0x1745: Z80.a = read8(0x0aa7); return step(0x1748, 13);
    case 0x1748: set_hl(add_pair(hl(), de())); return step(0x1749, 11);
    case 0x1749: add(0x00, carry()); return step(0x174b, 7);
    case 0x174b: Z80.c = 0x02; return step(0x174d, 7);
    case 0x174d: set_de(0x1728); return step(0x1750, 10);
    case 0x1750: return call(BANKED_COPY, 0x1753);
    case 0x1753: set_de(read16(0x1728)); return step(0x1757, 24);
    case 0x1757: set_hl(read16(0x0aa5)); return step(0x175a, 16);
    case 0x175a: Z80.a = read8(0x0aa7); return step(0x175d, 13);
    case 0x175d: set_hl(add_pair(hl(), de())); return step(0x175e, 11);
    case 0x175e: add(0x00, carry()); return step(0x1760, 7);
    case 0x1760: Z80.c = 0x27; return step(0x1762, 7);
    case 0x1762: set_de(read16(PATCH_POINTER)); return step(0x1766, 24);
    case 0x1766: return call(BANKED_COPY, 0x1769);
    case 0x1769: return ret();
    default: fail("unexpected PC in load_patch");
    }
}

/* Visit tracks with a matching patch number. */
static unsigned refresh_patches(void) {
    switch (Z80.pc) {
    case 0x176a: Z80.b = Z80.a; return step(0x176b, 4);
    case 0x176b: Z80.c = 0x10; return step(0x176d, 7);
    case 0x176d: Z80.ix = TRACKS; return indexed(0x1771, 14);
    case 0x1771: set_hl(PATCHES); return step(0x1774, 10);
    case 0x1774: write16(PATCH_POINTER, hl()); return step(0x1777, 16);
    case 0x1777: Z80.a = Z80.b; return step(0x1778, 4);
    case 0x1778: cmp(read8(Z80.ix + 13)); return indexed(0x177b, 11);
    case 0x177b: return branch(!zero(), 0x1782, 0x177d);
    case 0x177d: push(bc()); return step(0x177e, 11);
    case 0x177e: return call(COPY_PATCH, 0x1781);
    case 0x1781: set_bc(pop()); return step(0x1782, 10);
    case 0x1782: set_de(0x0020); return step(0x1785, 10);
    case 0x1785: Z80.ix = add_pair(Z80.ix, de()); return indexed(0x1787, 15);
    case 0x1787: set_de(0x0027); return step(0x178a, 10);
    case 0x178a: set_hl(read16(PATCH_POINTER)); return step(0x178d, 16);
    case 0x178d: set_hl(add_pair(hl(), de())); return step(0x178e, 11);
    case 0x178e: write16(PATCH_POINTER, hl()); return step(0x1791, 16);
    case 0x1791: Z80.c = dec(Z80.c); return step(0x1792, 4);
    case 0x1792: return branch(!zero(), 0x1777, 0x1794);
    case 0x1794: return ret();
    default: fail("unexpected PC in refresh_patches");
    }
}
