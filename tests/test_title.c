#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

enum { TOP = 0xffffc0, PLANE = 0xffe022, MENU = 0xffd70c };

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

static void video(void) {
    setup();
    for (unsigned channel = 2; channel <= 512; channel *= 16) {
        for (unsigned direction = 0; direction <= 1; ++direction) {
            VDP.cram[42] = direction ? 7*channel : 0;
            m68k_write16(SP+8, direction ? 0 : 7*channel);
            for (unsigned i = 1; i <= 8; ++i) {
                assert(words(0x4208, 2, 10) == (i >= 7));
                unsigned level = i < 7 ? i : 7;
                assert(VDP.cram[42] == channel * (direction ? 7-level : level));
            }
        }
    }
    VDP.vram[0xe000] = VDP.vram[0xffff - 4096] = 1;
    run_with_frames(0x17d4e);
    assert(!VDP.vram[0xe000] && !VDP.vram[0xefff]);
    m68k_write32(CTX, 0x410d420a);
    m68k_write32(CTX + 4, 0x01430000);
    m68k_write32(SP + 4, CTX);
    m68k_write32(SP + 8, 0x00030002);
    m68k_write16(SP + 12, 1);
    run_with_frames(0x1ff62);
    assert(VDP.vram[0xe106] == 0x24 && VDP.vram[0xe107] == 0xc1);
    assert(VDP.vram[0xe183] == 0xc2 && VDP.vram[0xe203] == 0xc3);
    run(0x2dce8);
    m68k_write16(0xffbf2a, -1);
    m68k_write16(0xffe41a, -1);
    run(0x2dc98);
    assert(!m68k_read16(0xffbf2a) && !m68k_read16(0xffe41a));
}

static void menu(void) {
    setup();
    run(0x17a1c);
    uint32_t pointer = sx16(m68k_read16(MENU + 4));
    assert(m68k_read32(pointer) == MENU && m68k_read32(MENU) == 0x7800a0);
    run_with_frames(0x17a88);
    for (unsigned row = 0; row < 3; ++row) {
        assert(m68k_read16(MENU + 2) == 160 + 8*row);
        for (const char *p = "ABCS"; *p; ++p)
            assert((uint16_t)words(0x17a9a, *p, 0) == 'A' + row);
        assert(!words(0x17a9a, 'D', 0));
    }
    assert(m68k_read16(MENU + 2) == 160);
    assert(!words(0x17a9a, 'U', 0) && m68k_read16(MENU + 2) == 176);
    assert(!words(0x17a9a, 'U', 0) && m68k_read16(MENU + 2) == 168);
    assert(!words(0x17a9a, 'L', 0));
    run_with_frames(0x17a5a);
    assert(m68k_read8(pointer + 7) & 128);
    m68k_write8(0xffd70b, 1);
    run(0x17d44);
    assert(!m68k_read8(0xffd70b));
    m68k_write32(0xffd6fc, 3);
    assert(!run_with_frames(0x17d16));
    m68k_write32(0xffd700, 3);
    assert(run_with_frames(0x17d16) == 1);
    pad_set(PAD_B, 1);
    assert(run_with_frames(0x17d16) == 2);
    pad_set(PAD_B, 0);
}

static void sequences(void) {
    for (int id = 0; id < 3; ++id) {
        for (unsigned skip = 0; skip <= 1; ++skip) {
            setup();
            run_frame_stack(0x17d98, TOP);
            m68k_write16(TOP+4, id);
            CPU.a[7] = TOP;
            m68k_write32(TOP, BACK);
            unsigned polls = 0;
            for (unsigned pc = 0x17dc4, i = 0; pc != BACK; ++i) {
                assert(i < 500000);
                if (pc == 0xec0) {
                    ++polls;
                    pad_set(PAD_START, skip && polls == 4u + id);
                }
                uint32_t next = unit_test_step(pc);
                if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
                pc = next;
            }
            assert(CPU.a[7] == TOP + 4 && CPU.d[0] == skip);
            assert(!m68k_read16(MENU + 4) && m68k_read8(MENU + 7) == id);
            assert(skip ? polls == 4u + id : polls > 30);
            pad_set(PAD_START, 0);
        }
    }
}

/* Re-entering the menu skips the intro. On the first visit, try each
 * of the interruptible sequences and the natural finish. */
static void start(unsigned skip, unsigned row, bool intro) {
    setup();
    m68k_write8(0xffdc50, 1);
    m68k_write8(0xffdc51, 1);
    m68k_write16(TOP + 4, intro);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned polls = 0, sequences = 0;
    for (uint32_t pc = 0x17414, i = 0; pc != BACK; ++i) {
        assert(i < 2800000);
        if (pc == 0x17dc4) ++sequences;
        if (pc == 0x175ac || pc == 0x17610 || pc == 0x17742 || pc == 0x17e82) {
            unsigned phase = pc == 0x175ac ? 1 : pc == 0x17610 ? 2 :
                             pc == 0x17742 ? 6 : 2 + sequences;
            pad_set(PAD_B, phase == skip);
        }
        if (pc == 0x178c8) {
            pad_set(PAD_B, 0);
            ++polls;
            pad_set(PAD_DOWN, row == 1 && polls == 1);
            pad_set(PAD_UP, row == 2 && polls == 1);
            pad_set(PAD_A, row < 3 && polls == 36);
        }
        uint32_t next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    pad_set(PAD_A, 0);
    assert((uint16_t)CPU.d[0] == row && CPU.a[7] == TOP+4);
    assert(polls == (row == 3 ? 900u : 36u));
    if (intro) assert(sequences == (skip == 0 || skip == 6 ? 3u : skip <= 2 ? 0u : skip - 2));
    assert(!m68k_read16(0xffbf2a) && !m68k_read32(0xffe002));
}

/* Verify the dispatcher's branching and return values independently
 * of the options and tutorial loops, including cancellation and retry. */
static void dispatch(void) {
    setup();
    CPU.a[7] = TOP;
    CPU.d[3] = 1;
    assert(unit_test_step(0x9470) == 0x9488);
    assert(unit_test_step(0x9488) == 0x20da2);
    CPU.a[7] += 4;
    CPU.d[0] = 3;
    assert(unit_test_step(0x9492) == 0x949a);
    assert(unit_test_step(0x949a) == 0x215bc);
    CPU.a[7] += 4;
    CPU.d[0] = 0;
    assert(unit_test_step(0x94a0) == 0x94aa);
    assert(unit_test_step(0x94aa) == 0x94b0);
    assert(unit_test_step(0x94b0) == 0x9488);
    CPU.d[0] = 1;
    assert(unit_test_step(0x94a0) == 0x94a8);
    assert(unit_test_step(0x94a8) == 0x94aa);
    assert(unit_test_step(0x94aa) == 0x94ce);
    assert(unit_test_step(0x94ce) == 0x94e2);
    for (unsigned k = 2; k <= 4; ++k) {
        CPU.d[3] = k;
        unsigned pc = 0x9470;
        while (pc != 0x94ce && pc != 0x30674) pc = unit_test_step(pc);
        if (k == 4) assert(pc == 0x94ce);
        else {
            assert(pc == 0x30674);
            pc = m68k_read32(CPU.a[7]);
            CPU.a[7] += 4;
            CPU.d[0] = 0;
            if (k == 2) assert(unit_test_step(pc) == 0x94ce);
            else {
                assert(unit_test_step(pc) == 0x94c4);
                assert(unit_test_step(0x94c4) == 0x4a00);
                CPU.a[7] += 4;
            }
        }
    }
}

void title_tests(void) {
    for (unsigned i = 0; i <= 6; ++i) start(i, i%3, true);
    start(0, 3, false);
    dispatch();
    menu();
    sequences();
    video();
}
