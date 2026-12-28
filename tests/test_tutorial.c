#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

enum { TOP = 0xffffc0, PLANE = 0xffe022, POINTER = 0xffd70c };

static void setup(void) {
    prepare();
    vdp_reset();
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, 0);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write16(0xffe01e, 0x6000);
    m68k_write32(PLANE, 0xe000c000);
    m68k_write8(0xffe2b2, 255);
}

static void program(bool interrupt) {
    setup();
    m68k_write8(0xffdc50, !interrupt);
    pad_set(interrupt ? PAD_START : PAD_A, 1);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned scenes = 0;
    for (uint32_t pc = 0x30674, i = 0; pc != BACK; ++i) {
        assert(i < 3000000);
        if (pc == 0x418d4) {
            static const unsigned ids[] = {0, 1, 3, 5, 6, 7};
            assert(scenes < 6 && m68k_read16(CPU.a[7] + 8) == ids[scenes]);
            ++scenes;
        }
        unsigned next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert((uint16_t)CPU.d[0] == (interrupt ? 65535 : 0));
    assert(scenes == (interrupt ? 1u : 6u) && CPU.a[7] == TOP + 4);
    assert(m68k_read32(PLANE) == 0xe000c000);
    pad_set(interrupt ? PAD_START : PAD_A, 0);
}

static void handlers(void) {
    setup();
    static const uint32_t target[] = {
        0x41964, 0x41970, 0x41980, 0x41996, 0x4199c, 0x419a8, 0x419ae,
        0x419b8, 0x419c6, 0x419ce, 0x419da, 0x419fc, 0x41a0e, 0x41a1a,
        0x41a24, 0x41a2e, 0x41a3e, 0x41a50, 0x41a5a, 0x41a6a, 0x41a9c,
        0x41ace, 0x41ad8, 0x41ae0, 0x41b04, 0x41b0e
    };
    for (unsigned k = 0; k < sizeof target / sizeof *target; ++k) {
        CPU.a[7] = TOP;
        CPU.d[0] = 2*k + 2;
        assert(unit_test_step(0x418f8) == target[k]);
        assert(m68k_read32(TOP-4) == 0x41904);
    }
    CPU.a[6] = CTX;
    CPU.a[2] = INFO;
    m68k_write32(INFO, 0x41b7a);
    assert(!run(0x419a8) && CPU.a[2] == 0x41b7a);
    m68k_write16(CTX+4, 71);
    m68k_write16(CTX+14, 19);
    run(0x41a24);
    assert(m68k_read16(CTX+4) == 71 && !m68k_read16(CTX+14));
    m68k_write16(CTX+14, 29);
    run(0x41a0e);
    assert(!m68k_read16(CTX+4) && !m68k_read16(CTX+14));
    assert(!run_frame_stack(0x41a2e, TOP) && m68k_read32(0xffe002) == 0x13144);
    assert(!run_frame_stack(0x41ad8, TOP));
    m68k_write16(TOP+4, 3);
    assert(!run_frame_stack(0x418a4, TOP));
    assert(!run_frame_stack(0x41a50, TOP) && !m68k_read32(0xffe002));
    assert(m68k_read32(POINTER) == UINT32_MAX);
}

static void packet(void) {
    setup();
    /* 39 repeats, two literals straddling the row edge, two rows
     * unchanged, one final tile. Start the packet at an odd address. */
    static const uint8_t bytes[] = {
        0, 13, 39, 1, 2, 130, 3, 4, 5, 6, 128, 80, 1, 7, 8, 255, 255
    };
    for (unsigned i = 0; i < sizeof bytes; ++i) m68k_write8(CTX + 1 + i, bytes[i]);
    CPU.a[0] = CTX + 1;
    CPU.a[1] = 0xff0000;
    assert(run(0x417e0) == 15 && CPU.a[0] == CTX+16);
    assert(m68k_read16(0xff004c) == 0x0102 && m68k_read16(0xff004e) == 0x0304);
    assert(!m68k_read16(0xff0050) && m68k_read16(0xff0080) == 0x0506);
    assert(m68k_read16(0xff0182) == 0x0708 && run(0x417e0) == UINT32_MAX);
}

void tutorial_tests(void) {
    packet();
    handlers();
    program(true);
    program(false);
}

/* Read back the actual pattern transfer length and the 40 visible
 * columns of each 64-column row. Preserve the preceding frame for
 * $80 skip packets. Isolate each plane from earlier scratch RAM. */
static void pattern_bytes(uint32_t list, unsigned start) {
    unsigned bytes = 0;
    if (!list) return;
    for (; m68k_read16(list); list += 6)
        bytes += (m68k_read16(list) & 0x7fff) * 32;
    assert(start + bytes <= VRAM_SIZE);
    assert(fwrite(VDP.vram + start, 1, bytes, stdout) == bytes);
}

static void overlay_frame(uint32_t descriptor, unsigned x, unsigned y) {
    enum { NODE = 0xfff3b0, POS = 0xff7000, SAT = 0xffe428 };
    m68k_write32(POS, (x << 16) | y);
    m68k_write32(NODE, POS);
    m68k_write16(NODE + 6, 0x40);
    m68k_write32(NODE + 8, descriptor);
    m68k_write16(NODE + 14, 0);
    CPU.a[0] = NODE;
    run_frame_stack(0x1088, TOP);
    unsigned pieces = m68k_read16(descriptor) + 1;
    assert(pieces <= 36);
    for (unsigned i = 0; i < pieces; ++i) {
        uint32_t p = SAT + 8*i;
        for (unsigned j = 0; j < 8; ++j)
            if (j != 3) assert(putchar(m68k_read8(p+j)) != EOF);
        assert(m68k_read8(p+3) == (i+1 == pieces ? 0 : i+1));
    }
}

static void drain(void) {
    CPU.a[5] = 0xc00004;
    CPU.a[6] = 0xc00000;
    run_frame_stack(0x82e, TOP);
    assert(m68k_read16(0xffe2aa) == m68k_read16(0xffe2ac));
}

void tutorial_snapshots(void) {
    enum { CTL = 0xffd900 };
    setup();
    for (unsigned id = 0; id < 12; ++id) {
        m68k_write32(TOP+4, CTL);
        m68k_write16(TOP+8, id);
        run_frame_stack(0x41662, TOP);
        pattern_bytes(m68k_read32(0x416da + 12*id), 0);
        for (unsigned plane = 0; plane < 2; ++plane) {
            if (!m68k_read32(CTL + 10*plane)) continue;
            unsigned base = 0xff0000 + 0xe00*plane;
            for (unsigned p = base; p < base+0xe00; p += 4) m68k_write32(p, 0);
            m68k_write32(TOP+4, CTL);
            m68k_write16(TOP+8, plane);
            m68k_write16(TOP+10, 1);
            unsigned frames = 0;
            while (run_frame_stack(0x4176a, TOP) != UINT32_MAX) {
                assert(++frames <= 29);
                /* $0417B8 enqueues the plane. Drain it before reading
                 * VRAM or allowing the next packet to mutate its source. */
                drain();
                unsigned dest = m68k_read16(PLANE + 2*plane);
                for (unsigned row = 0; row < 28; ++row)
                    assert(fwrite(VDP.vram + dest + row*128, 1, 80, stdout) == 80);
            }
            assert(frames);
        }
    }
    setup();
    run_frame_stack(0x130f0, TOP);
    pattern_bytes(0x13872, 0x5960);
    for (unsigned i = 0; i < 6; ++i) overlay_frame(m68k_read32(0x1321a + 8*i), 0, 0);
    setup();
    run_frame_stack(0x17d98, TOP);
    pattern_bytes(0x17f2a, 0x6200);
    for (unsigned group = 0; group < 3; ++group) {
        uint32_t start = m68k_read32(0x19576 + group*4);
        for (unsigned i = 0; i < 15; ++i) overlay_frame(m68k_read32(start + 4*i), 0, 0);
    }
}

static void step_to(uint32_t pc, uint32_t end) {
    CPU.a[7] = TOP;
    for (unsigned i = 0; pc != end; ++i) {
        assert(i < 20000);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == TOP);
}

/* Start where action and terrain have selected harvesting. Continue
 * through both sprite selectors, stopping before the saved registers
 * are popped. Return body flags and the two 24-bit addresses. */
static void harvesting_snapshots(void) {
    enum { UNIT = 0xff1000, BODY = 0xffe6a8, EFFECT = 0xffe6b8 };
    setup();
    m68k_write8(UNIT+2, 16);
    m68k_write16(UNIT+0x10, (uint16_t)BODY);
    m68k_write16(UNIT+0x5a, (uint16_t)EFFECT);
    for (unsigned house = 0; house < 3; ++house)
        for (unsigned phase = 0; phase < 3; ++phase)
            for (unsigned angle = 0; angle < 256; ++angle) {
                CPU.a[2] = UNIT;
                CPU.d[3] = m68k_read16(m68k_read32(0x6c5b4 + 16*4) + 0x46);
                m68k_write8(UNIT+8, house);
                m68k_write8(UNIT+0x73, phase);
                m68k_write8(UNIT+0x6a, angle);
                m68k_write16(BODY+6, 0);
                m68k_write16(EFFECT+6, 128);
                step_to(0x12386, 0x124d0);
                assert(m68k_read16(EFFECT+6) == 0);
                assert(putchar(m68k_read8(BODY+6)) != EOF);
                for (unsigned node = BODY; node <= EFFECT; node += 16)
                    for (unsigned i = 9; i <= 11; ++i)
                        assert(putchar(m68k_read8(node+i)) != EOF);
            }
}

void interface_snapshots(void) {
    harvesting_snapshots();
    setup();
    for (unsigned frame = 0; frame < 8; ++frame) {
        m68k_write8(0xffbf68, frame);
        if (frame & 1) step_to(0x6d22, 0x6da8);
        else step_to(0x60a4, 0x612c);
        assert(fwrite(VDP.vram+0x57c0, 1, 128, stdout) == 128);
    }
    setup();
    step_to(0x80cc, 0x814a);
    drain();
    assert(fwrite(VDP.vram+0x7c00, 1, 384, stdout) == 384);
    assert(fwrite(VDP.vram+0x5d80, 1, 512, stdout) == 512);
    for (unsigned mode = 0; mode <= 1; ++mode) {
        m68k_write8(0xffc614, mode);
        run_frame_stack(0x821a, TOP);
        drain();
        assert(fwrite(VDP.vram+0x5c00, 1, 384, stdout) == 384);
    }
    setup();
    run_frame_stack(0x42a4e, TOP);
    drain();
    assert(fwrite(VDP.vram+0xce00, 1, 192, stdout) == 192);
    for (int first = 32; first < 128; first += 16) {
        for (int i = 0; i < 16; ++i) m68k_write8(CTX+i, first+i);
        m68k_write8(CTX+16, 0);
        CPU.a[0] = CTX;
        run_frame_stack(0x429fe, TOP);
        drain();
        assert(fwrite(VDP.vram+0xcec0, 1, 512, stdout) == 512);
    }
    unsigned addr, n = 0;
    while (scanf("%x", &addr) == 1) {
        assert(addr < 0x100000);
        overlay_frame(addr, addr == 0x42b48 ? 0 : 96, 64);
        ++n;
    }
    assert(feof(stdin) && n);
}
