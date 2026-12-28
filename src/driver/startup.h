/* Power-on program at $02C4. Fill bytes 38 through 8191 with zero,
 * clear both register sets, then idle on a self-written jump. */
static unsigned power_clear(void) {
    switch (Z80.pc) {
    case 0x0000:
        switch (ram[0x0000]) {
        case 0xaf: logic(0, 0); return step(0x0001, 4);
        case 0xe9: return step(hl(), 4);
        default: fail("unknown driver patch");
        }
    case 0x0001: set_bc(0x1fd9); return step(0x0004, 10);
    case 0x0004: set_de(0x0027); return step(0x0007, 10);
    case 0x0007: set_hl(0x0026); return step(0x000a, 10);
    case 0x000a: Z80.sp = hl(); return step(0x000b, 6);
    case 0x000b: write8(hl(), Z80.a); return step(0x000c, 7);
    case 0x000c: return block_copy(0x000e);
    case 0x000e: Z80.ix = pop(); return indexed(0x0010, 14);
    case 0x0010: Z80.iy = pop(); return indexed(0x0012, 14);
    case 0x0012: Z80.i = Z80.a; return step(0x0014, 13);
    case 0x0014: Z80.r = Z80.a; return finish(0x0016, 13);
    case 0x0016: set_de(pop()); return step(0x0017, 10);
    case 0x0017: set_hl(pop()); return step(0x0018, 10);
    case 0x0018: set_af(pop()); return step(0x0019, 10);
    case 0x0019: swap_af(); return step(0x001a, 4);
    case 0x001a: swap_pairs(); return step(0x001b, 4);
    case 0x001b: set_bc(pop()); return step(0x001c, 10);
    case 0x001c: set_de(pop()); return step(0x001d, 10);
    case 0x001d: set_hl(pop()); return step(0x001e, 10);
    case 0x001e: set_af(pop()); return step(0x001f, 10);
    case 0x001f: Z80.sp = hl(); return step(0x0020, 6);
    case 0x0020: Z80.iff1 = Z80.iff2 = false; return step(0x0021, 4);
    case 0x0021: Z80.im = 1; return step(0x0023, 12);
    case 0x0023: write8(hl(), 0xe9); return step(0x0025, 10);
    case 0x0025: return step(hl(), 4);
    default: fail("unexpected PC in power_clear");
    }
}

/* The VBlank handler records SP. The foreground loop consumes its
 * nonzero high byte as a pending tick, then adds the tempo increment. */
static unsigned reset_and_tick(void) {
    switch (Z80.pc) {
    case 0x0000: Z80.iff1 = Z80.iff2 = false; return step(0x0001, 4);
    case 0x0001: Z80.im = 1; return step(0x0003, 12);
    case 0x0003: Z80.sp = BUS_HOLD; return step(0x0006, 10);
    case 0x0006: return step(SOUND_LOOP, 10);

    /* IRQ in IM 1. The saved SP doubles as a notification. */
    case 0x0038: write16(IRQ_SP, Z80.sp); return step(0x003c, 24);
    case 0x003c: Z80.iff1 = Z80.iff2; return step(pop(), 18);

    /* Once per pending VBlank. Keep AF and HL intact across the update. */
    case 0x0041: Z80.iff1 = Z80.iff2 = false; return step(0x0042, 4);
    case 0x0042: push(af()); return step(0x0043, 11);
    case 0x0043: push(hl()); return step(0x0044, 11);
    case 0x0044: set_hl(IRQ_PENDING); return step(0x0047, 10);
    case 0x0047: Z80.a = read8(hl()); return step(0x0048, 7);
    case 0x0048: logic(Z80.a, 0); return step(0x0049, 4);
    case 0x0049: return branch(zero(), 0x0062, 0x004b);
    case 0x004b: write8(hl(), 0x00); return step(0x004d, 10);
    case 0x004d: set_hl(hl()+1); return step(0x004e, 6);
    case 0x004e: write8(hl(), inc(read8(hl()))); return step(0x004f, 11);
    case 0x004f: return call(SERVICE_DAC, 0x0052);
    case 0x0052: push(de()); return step(0x0053, 11);
    case 0x0053: set_hl(read16(CLOCK_PHASE)); return step(0x0056, 16);
    case 0x0056: set_de(read16(TEMPO_INCREMENT)); return step(0x005a, 24);
    case 0x005a: set_hl(add_pair(hl(), de())); return step(0x005b, 11);
    case 0x005b: write16(CLOCK_PHASE, hl()); return step(0x005e, 16);
    case 0x005e: set_de(pop()); return step(0x005f, 10);
    case 0x005f: return call(SERVICE_DAC, 0x0062);
    case 0x0062: set_hl(pop()); return step(0x0063, 10);
    case 0x0063: set_af(pop()); return step(0x0064, 10);
    case 0x0064: Z80.iff1 = Z80.iff2 = true; return step(0x0065, 4);
    case 0x0065: return ret();
    default: fail("unexpected PC in reset_and_tick");
    }
}
