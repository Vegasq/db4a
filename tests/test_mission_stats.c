#include "unit_fixture.h"
#include "vdp.h"
#include "input.h"

enum { TOP = 0xffffc0, RATE = 0xffe010, INPUT = 0xffe41e };

static void setup(void) {
    prepare();
    vdp_reset();
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    for (int button = 0; button < PAD_COUNT; ++button) pad_set(button, 0);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(RATE, 1);
    m68k_write16(INPUT, 0x5900);
    m68k_write16(0xffe01e, 0xd000);
    m68k_write32(0xffe022, 0xe000c000);
}

static void math(void) {
    setup();
    for (unsigned pal = 0; pal <= 1; ++pal) {
        m68k_write8(0xffe000, pal);
        unsigned minute = pal ? 3000 : 3600;
        for (unsigned i = 0; i <= 180; ++i) {
            CPU.d[0] = i * minute + (i & 1 ? minute - 1 : 0);
            assert(run(0x26ce4) == i/60 && CPU.d[1] == i%60);
        }
        CPU.d[0] = UINT32_MAX;
        run(0x26ce4);
    }

    const unsigned cases[] = {0, 1, 167, 168, 169, 336, 64999, 65000, 65535};
    for (unsigned i = 0; i < sizeof cases/sizeof *cases; ++i)
        for (unsigned j = 0; j < sizeof cases/sizeof *cases; ++j) {
            CPU.d[0] = cases[i];
            CPU.d[1] = cases[j];
            unsigned top = cases[i] > cases[j] ? cases[i] : cases[j];
            if (top > 65000) top = 65000;
            assert((uint16_t)run(0x270ea) == (top <= 168 ? 1 : top/168 + 1));
        }
    /* Normal acceleration reverses before hitting the top speed. */
    CPU.d[2] = 0xfe000;
    CPU.d[3] = 0x50000;
    assert(unit_test_step(0x27034) == 0x27064);
    assert(unit_test_step(0x27064) == 0x2706e && CPU.d[3] == 0x150000);
}

static void digits(void) {
    setup();
    CPU.d[0] = 1024;
    CPU.d[1] = 0x8000;
    CPU.d[2] = 5;
    CPU.d[6] = 1;
    run(0x26d38);
    for (unsigned i = 0; i < 5; ++i) {
        assert(VDP.vram[0x8000 + 2*i] == 0x45);
        assert(VDP.vram[0x8001 + 2*i] == "01024"[i]);
    }
    CPU.d[0] = 19;
    CPU.d[1] = 0x8100;
    CPU.d[2] = 0x2500;
    run(0x26dea);
    assert(VDP.vram[0x8100] == 0x25 && VDP.vram[0x8101] == 23);
    assert(VDP.vram[0x8103] == 23 && VDP.vram[0x8105] == 27);
}

static void screen(unsigned mission, bool win) {
    setup();
    m68k_write16(PLAYER_HOUSE, 1);
    m68k_write16(TOP + 4, mission);
    m68k_write16(TOP + 6, 1234);
    m68k_write32(TOP + 8, 3600*64);
    for (int i = 0; i < 6; ++i) m68k_write16(TOP + 12 + 2*i, i*4);
    m68k_write16(TOP + 24, win);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned first = 0, second = 0, reads = 0, bars = 0;
    for (unsigned i = 0, pc = 0x271de; pc != BACK; ++i) {
        assert(i < 1200000);
        if (pc == 0x272ca) pad_set(PAD_A, ++first == 2);
        if (pc == 0x272f2) pad_set(PAD_A, ++second == 2);
        if (pc == 0x27142) ++reads;
        if (pc == 0x26f94) ++bars;
        unsigned next = unit_test_step(pc);
        if (next == pc && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    pad_set(PAD_A, 0);
    assert(first == 2 && second == (win && mission < 9 ? 2u : 0u));
    assert(reads == 897 && bars == 6 && CPU.a[7] == TOP + 4);
    assert(m68k_read16(INPUT) == 0x5900 && m68k_read16(RATE) == 1);
    assert(VDP.reg[16] == 1 && !CPU.imask);
}

void mission_stats_tests(void) {
    math();
    digits();
    screen(1, true);
    screen(2, false);
    screen(9, true);
}
