/* Index one of the sixteen 32-byte tracks using the next queue byte. */
static unsigned select_track(void) {
    switch (Z80.pc) {
    case 0x08a5: return call(DEQUEUE, 0x08a8);
    case 0x08a8: Z80.d = 0x00; return step(0x08aa, 7);
    case 0x08aa: Z80.e = Z80.a; return step(0x08ab, 4);
    case 0x08ab: Z80.e = left(Z80.e, 0, false); return step(0x08ad, 8);
    case 0x08ad: Z80.e = left(Z80.e, 0, false); return step(0x08af, 8);
    case 0x08af: Z80.e = left(Z80.e, 0, false); return step(0x08b1, 8);
    case 0x08b1: Z80.e = left(Z80.e, 0, false); return step(0x08b3, 8);
    case 0x08b3: Z80.e = left(Z80.e, 0, false); return step(0x08b5, 8);
    case 0x08b5: Z80.d = left(Z80.d, carry(), false); return step(0x08b7, 8);
    case 0x08b7: Z80.ix = TRACKS; return indexed(0x08bb, 14);
    case 0x08bb: Z80.ix = add_pair(Z80.ix, de()); return indexed(0x08bd, 15);
    case 0x08bd: return ret();
    default: fail("unexpected PC in select_track");
    }
}

/* Set up the alternate registers, silence the PSG, mark patches
 * unused and preserve the original two DAC branches. */
static unsigned sound_loop(void) {
    switch (Z80.pc) {
    case 0x08c3: swap_pairs(); return step(0x08c4, 4);
    case 0x08c4: Z80.b = 0x15; return step(0x08c6, 7);
    case 0x08c6: Z80.d = 0x1f; return step(0x08c8, 7);
    case 0x08c8: set_hl(YM_ADDRESS); return step(0x08cb, 10);
    case 0x08cb: swap_pairs(); return step(0x08cc, 4);
    case 0x08cc: Z80.iff1 = Z80.iff2 = true; return step(0x08cd, 4);
    case 0x08cd: set_hl(PSG_PORT); return step(0x08d0, 10);
    case 0x08d0: write8(hl(), 0x9f); return step(0x08d2, 10);
    case 0x08d2: write8(hl(), 0xbf); return step(0x08d4, 10);
    case 0x08d4: write8(hl(), 0xdf); return step(0x08d6, 10);
    case 0x08d6: write8(hl(), 0xff); return step(0x08d8, 10);
    case 0x08d8: set_hl(PATCHES); return step(0x08db, 10);
    case 0x08db: set_de(0x0027); return step(0x08de, 10);
    case 0x08de: Z80.b = 0x10; return step(0x08e0, 7);
    case 0x08e0: write8(hl(), 0xff); return step(0x08e2, 10);
    case 0x08e2: set_hl(add_pair(hl(), de())); return step(0x08e3, 11);
    case 0x08e3: Z80.b = dec(Z80.b); return step(0x08e4, 4);
    case 0x08e4: return branch(!zero(), 0x08e0, 0x08e6);
    case 0x08e6: set_hl(read16(DAC_ENTRY)); return step(0x08e9, 16);
    case 0x08e9: write16(SAVED_ENTRY, hl()); return step(0x08ec, 16);
    case 0x08ec: set_hl(read16(DECODER)); return step(0x08ef, 16);
    case 0x08ef: write16(SAVED_DECODER, hl()); return step(0x08f2, 16);
    case 0x08f2: Z80.a = 0xc9; return step(0x08f4, 7);
    case 0x08f4: write8(DAC_ENTRY, Z80.a); return step(POLL, 13);

    /* Interleave samples, refills, tick handling and command polling. */
    case 0x08f7: return call(CONSUME_TICK, 0x08fa);
    case 0x08fa: return call(SERVICE_DAC, 0x08fd);
    case 0x08fd: return call(REFILL_DAC, 0x0900);
    case 0x0900: return call(SERVICE_DAC, 0x0903);
    case 0x0903: return call(CONSUME_TICK, 0x0906);
    case 0x0906: Z80.b = 0x00; return step(0x0908, 7);
    case 0x0908: Z80.a = read8(VBLANK_TICKS); return step(0x090b, 13);
    case 0x090b: subtract(0x01, 0, false); return step(0x090d, 7);
    case 0x090d: return branch(carry(), 0x091a, 0x090f);
    case 0x090f: write8(VBLANK_TICKS, Z80.a); return step(0x0912, 13);
    case 0x0912: return call(PSG_ENVELOPES, 0x0915);
    case 0x0915: return call(CONSUME_TICK, 0x0918);
    case 0x0918: Z80.b = 0x01; return step(0x091a, 7);

    /* Bit 0 is the VBlank clock, bit 1 the tempo clock. */
    case 0x091a: return call(SERVICE_DAC, 0x091d);
    case 0x091d: Z80.a = read8(TEMPO_TICKS); return step(0x0920, 13);
    case 0x0920: subtract(0x01, 0, false); return step(0x0922, 7);
    case 0x0922: return branch(carry(), 0x0929, 0x0924);
    case 0x0924: write8(TEMPO_TICKS, Z80.a); return step(0x0927, 13);
    case 0x0927: Z80.b |= 0x02; return step(0x0929, 8);
    case 0x0929: Z80.a = Z80.b; return step(0x092a, 4);
    case 0x092a: logic(Z80.a, 0); return step(0x092b, 4);
    case 0x092b: return branch(zero(), 0x0942, 0x092d);
    case 0x092d: write8(ACTIVE_CLOCKS, Z80.a); return step(0x0930, 13);
    case 0x0930: return call(ADVANCE_MODULATION, 0x0933);
    case 0x0933: return call(CONSUME_TICK, 0x0936);
    case 0x0936: return call(AGE_VOICES, 0x0939);
    case 0x0939: return call(CONSUME_TICK, 0x093c);
    case 0x093c: return call(ADVANCE_TRACKS, 0x093f);
    case 0x093f: return call(CONSUME_TICK, 0x0942);
    case 0x0942: return call(APPLY_MODULATION, 0x0945);
    case 0x0945: Z80.a = read8(QUEUE_IN); return step(0x0948, 13);
    case 0x0948: Z80.b = Z80.a; return step(0x0949, 4);
    case 0x0949: Z80.a = read8(QUEUE_OUT); return step(0x094c, 13);
    case 0x094c: cmp(Z80.b); return step(0x094d, 4);
    case 0x094d: return step(zero() ? POLL : HANDLE_COMMAND, 10);
    default: fail("unexpected PC in sound_loop");
    }
}

/* Each selector was a CP followed by a conditional jump. Preserve both
 * yield points, including the flags and timing for an unmatched command.
 * The selector order is significant to the 68000/Z80 rendezvous. */
static unsigned select_command(void) {
    static const struct { uint8_t id; uint16_t handler; } commands[] = {
        {0x00, 0x09d6},       /* start voice */
        {0x01, 0x09ea},       /* release voice */
        {0x02, 0x09f8},       /* load a patch */
        {0x03, 0x09fe},       /* refresh matching patches */
        {0x04, 0x0a07},       /* modulation pair */
        {0x05, 0x0a4b},       /* scale period */
        {0x06, 0x0a54},       /* assign track modulation */
        {0x07, 0x0a6d},       /* track flag 6 */
        {0x0b, 0x0a96},       /* four 24-bit directory pointers */
        {0x0c, TRACK_FLAGS},  /* clear flag 4, silence voices */
        {0x0d, 0x0ac9},       /* set flag 4 on eligible tracks */
        {0x0e, 0x0acf},       /* track flag 7 */
        {0x10, 0x0a84},       /* load tracks */
        {0x12, 0x0a8d},       /* scan tracks */
        {0x14, 0x0ae6},       /* track priority */
        {0x16, 0x0af2},       /* reset tracks */
        {0x17, 0x0b12},       /* update matching tracks */
        {0x1a, 0x0b4f},       /* update a type 1 patch */
        {0x1b, 0x0b64},       /* shared status byte */
        {0x1c, 0x0b75},       /* set track flag 5 */
        {0x1d, 0x0b7f},       /* clear track flag 5 */
        {0x1e, 0x0a10},       /* modulation by track ID */
        {0x1f, 0x0ba8},       /* track attenuation */
        {0x20, 0x0bb4},       /* global attenuation */
    };
    unsigned offset = Z80.pc - 0x095b;
    unsigned index = offset / 5;
    if (index >= sizeof commands / sizeof *commands) fail("bad command index");
    switch (offset % 5) {
    case 0:
        cmp(commands[index].id);
        return step(Z80.pc+2, 7);
    case 2:
        return step(zero() ? commands[index].handler : Z80.pc+3, 10);
    default: fail("inside command operand");
    }
}

/* A command starts with FF. Consume its selector and arguments
 * from the same queue, then resume the scheduler. */
static unsigned handle_command(void) {
    if (Z80.pc >= 0x095b && Z80.pc < 0x09d3) return select_command();
    switch (Z80.pc) {
    case 0x0950: return call(DEQUEUE, 0x0953);
    case 0x0953: cmp(0xff); return step(0x0955, 7);
    case 0x0955: return step(!zero() ? POLL : 0x0958, 10);
    case 0x0958: return call(DEQUEUE, 0x095b);
    case 0x09d3: return step(POLL, 10);
    case 0x09d6: return call(SELECT_TRACK, 0x09d9);
    case 0x09d9: Z80.b = Z80.a; return step(0x09da, 4);
    case 0x09da: return call(MULTIPLY, 0x09dd);
    case 0x09dd: write16(PATCH_POINTER, hl()); return step(0x09e0, 16);
    case 0x09e0: return call(DEQUEUE, 0x09e3);
    case 0x09e3: Z80.c = Z80.a; return step(0x09e4, 4);
    case 0x09e4: return call(START_VOICE, 0x09e7);
    case 0x09e7: return step(POLL, 10);
    case 0x09ea: return call(DEQUEUE, 0x09ed);
    case 0x09ed: Z80.b = Z80.a; return step(0x09ee, 4);
    case 0x09ee: return call(DEQUEUE, 0x09f1);
    case 0x09f1: Z80.c = Z80.a; return step(0x09f2, 4);
    case 0x09f2: return call(STOP_VOICE, 0x09f5);
    case 0x09f5: return step(POLL, 10);
    case 0x09f8: return call(LOAD_PATCH, 0x09fb);
    case 0x09fb: return step(POLL, 10);
    case 0x09fe: return call(DEQUEUE, 0x0a01);
    case 0x0a01: return call(REFRESH_PATCHES, 0x0a04);
    case 0x0a04: return step(POLL, 10);
    case 0x0a07: return call(DEQUEUE, 0x0a0a);
    case 0x0a0a: return call(0x0f58, 0x0a0d);
    case 0x0a0d: return step(POLL, 10);
    case 0x0a10: return call(DEQUEUE, 0x0a13);
    case 0x0a13: Z80.c = Z80.a; return step(0x0a14, 4);
    case 0x0a14: return call(DEQUEUE, 0x0a17);
    case 0x0a17: Z80.h = Z80.a; return step(0x0a18, 4);
    case 0x0a18: Z80.l = 0x00; return step(0x0a1a, 7);
    case 0x0a1a: Z80.ix = TRACKS; return indexed(0x0a1e, 14);
    case 0x0a1e: set_de(0x0020); return step(0x0a21, 10);
    case 0x0a21: Z80.b = 0x10; return step(0x0a23, 7);
    case 0x0a23: test_bit(indexed_bit_byte(Z80.ix + 6), 0, true); return indexed(0x0a27, 20);
    case 0x0a27: return branch(zero(), 0x0a3c, 0x0a29);
    case 0x0a29: Z80.a = read8(Z80.ix + 14); return indexed(0x0a2c, 11);
    case 0x0a2c: cmp(Z80.c); return step(0x0a2d, 4);
    case 0x0a2d: return branch(!zero(), 0x0a3c, 0x0a2f);
    case 0x0a2f: Z80.a = read8(Z80.ix + 15); return indexed(0x0a32, 11);
    case 0x0a32: cmp(Z80.h); return step(0x0a33, 4);
    case 0x0a33: return branch(!zero(), 0x0a3c, 0x0a35);
    case 0x0a35: Z80.a = Z80.l; return step(0x0a36, 4);
    case 0x0a36: return call(0x0f58, 0x0a39);
    case 0x0a39: return step(POLL, 10);
    case 0x0a3c: Z80.ix = add_pair(Z80.ix, de()); return indexed(0x0a3e, 15);
    case 0x0a3e: Z80.l = inc(Z80.l); return step(0x0a3f, 4);
    case 0x0a3f: Z80.b = dec(Z80.b); return step(0x0a40, 4);
    case 0x0a40: return branch(!zero(), 0x0a23, 0x0a42);
    case 0x0a42: return call(DEQUEUE, 0x0a45);
    case 0x0a45: return call(DEQUEUE, 0x0a48);
    case 0x0a48: return step(POLL, 10);
    case 0x0a4b: return call(DEQUEUE, 0x0a4e);
    case 0x0a4e: return call(SCALE_AND_ASSIGN, 0x0a51);
    case 0x0a51: return step(POLL, 10);
    case 0x0a54: return call(SELECT_TRACK, 0x0a57);
    case 0x0a57: Z80.b = Z80.a; return step(0x0a58, 4);
    case 0x0a58: return call(DEQUEUE, 0x0a5b);
    case 0x0a5b: write8(Z80.ix + 29, Z80.a); return indexed(0x0a5e, 11);
    case 0x0a5e: test_bit(indexed_bit_byte(Z80.ix + 6), 6, true); return indexed(0x0a62, 20);
    case 0x0a62: return step(!zero() ? POLL : 0x0a65, 10);
    case 0x0a65: Z80.c = Z80.a; return step(0x0a66, 4);
    case 0x0a66: Z80.e = Z80.b; return step(0x0a67, 4);
    case 0x0a67: return call(0x0e2f, 0x0a6a);
    case 0x0a6a: return step(POLL, 10);
    case 0x0a6d: return call(SELECT_TRACK, 0x0a70);
    case 0x0a70: return call(DEQUEUE, 0x0a73);
    case 0x0a73: logic(Z80.a, 0); return step(0x0a74, 4);
    case 0x0a74: return branch(zero(), 0x0a7d, 0x0a76);
    case 0x0a76: write8(Z80.ix + 6, indexed_bit_byte(Z80.ix + 6) | 0x40); return indexed(0x0a7a, 23);
    case 0x0a7a: return step(POLL, 10);
    case 0x0a7d: write8(Z80.ix + 6, indexed_bit_byte(Z80.ix + 6) & 0xbf); return indexed(0x0a81, 23);
    case 0x0a81: return step(POLL, 10);
    case 0x0a84: return call(DEQUEUE, 0x0a87);
    case 0x0a87: return call(LOAD_TRACKS, 0x0a8a);
    case 0x0a8a: return step(POLL, 10);
    case 0x0a8d: return call(DEQUEUE, 0x0a90);
    case 0x0a90: return call(FIND_TRACKS, 0x0a93);
    case 0x0a93: return step(POLL, 10);
    case 0x0a96: set_hl(0x0aa5); return step(0x0a99, 10);
    case 0x0a99: Z80.b = 0x0c; return step(0x0a9b, 7);
    case 0x0a9b: return call(DEQUEUE, 0x0a9e);
    case 0x0a9e: write8(hl(), Z80.a); return step(0x0a9f, 7);
    case 0x0a9f: set_hl(hl()+1); return step(0x0aa0, 6);
    case 0x0aa0: return loop(0x0a9b, 0x0aa2);
    case 0x0aa2: return step(POLL, 10);
    default: fail("unexpected PC in handle_command");
    }
}
