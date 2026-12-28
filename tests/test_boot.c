#include "unit_fixture.h"
#include "vdp.h"
#include "input.h"

static void full_reset(void) {
    prepare();
    vdp_reset();
    CPU.a[7] = m68k_read32(0);
    set_sr(0x2700);
    uint32_t pc = m68k_read32(4);
    assert(pc == 0x200);
    unsigned words = 0, frames = 0;
    while (pc != 0x931c) {
        if (pc == 0x293c) ++words;
        if (pc == 0x2942) {
            assert(CPU.d[0] == 0x5e34 && CPU.a[0] == 0x100000);
            assert((uint16_t)CPU.d[1] == CPU.d[0]);
        }
        uint32_t next = unit_test_step(pc);
        if (next == pc && (pc == 0xfda || pc == 0xfee)) {
            vblank(pc);
            frames++;
        }
        pc = next;
        assert(CPU.cycles < 50000000);
    }
    /* 3 sweeps of 22 palette positions at 3 frames plus 2 upload waits. */
    assert(words == 524032 && frames == 200);
    assert(m68k_read8(0xffe000) == 64 && CPU.imask == 0);
    assert(VDP.reg[17] == 20 && VDP.reg[18] == 28);
    assert(m68k_read32(CPU.a[7]) == 0x41fa);
    while (pc != 0x41fa) {
        if (pc == 0x175ac) pad_set(PAD_B, 1);
        if (pc == 0x178c8) {
            pad_set(PAD_B, 0);
            pad_set(PAD_A, 1);
        }
        uint32_t next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
        assert(CPU.cycles < 200000000);
    }
    pad_set(PAD_A, 0);
    assert(m68k_read16(0xffc224) == 123 && m68k_read16(0xffc228) == 208);
    assert(m68k_read32(0xffc60c) == 0xff0400 && m68k_read16(0xffc608) == 1024);
    assert(unit_test_step(0x41fa) == 0x124d8);
    assert(m68k_read32(CPU.a[7]) == 0x4204 && !m68k_read32(CPU.a[7] + 4));
    assert(unit_test_step(0x4204) == 0x200);
}

static void warning_screen(void) {
    prepare();
    vdp_reset();
    m68k_write16(0xc00004, 0x8f02);
    CPU.a[7] = SP;
    set_sr(0x2700);
    uint32_t pc = 0x2860;
    for (int i = 0; pc != 0x28d6; ++i) {
        assert(i < 40000);
        pc = unit_test_step(pc);
    }
    assert(unit_test_step(pc) == pc && CPU.a[7] == SP && CPU.imask == 7);
    unsigned x = 1, y = 0;
    for (unsigned p = 0x28d8; m68k_read8(p); ++p) {
        uint8_t ch = m68k_read8(p);
        if (ch == 10) { x = 0; ++y; }
        else {
            assert(VDP.vram[0xa000 + y*128 + 2*x + 1] == ch - ' ');
            ++x;
        }
    }
    assert(m68k_read8(0xff0001) == 14);
    CPU.d[0] = 13;
    run(0x267c);
    assert(!m68k_read8(0xff0000));
}

void boot_tests(void) {
    full_reset();
    warning_screen();
    prepare();
    CPU.a[1] = 0xa11100;
    assert(unit_test_step(0x226) == 0x22e);
    CPU.d[0] = 1;
    CPU.d[1] = 0;
    assert(unit_test_step(0x2942) == 0x294c);
    assert(unit_test_step(0x294c) == 0x294e);
}
