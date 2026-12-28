#include "unit_fixture.h"
#include "vdp.h"

static void setup(void) {
    prepare();
    vdp_reset();
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xc00004, 0x8f02);
    m68k_write16(0xffe00c, 0x8124);
    m68k_write16(0xffe00e, 0x8f02);
    m68k_write16(0xffe010, 1);
}

static void view(void) {
    setup();
    m68k_write16(0xffe3be, 32);
    m68k_write16(0xffe3c0, 64);
    for (int cell = 0; cell < 4096; ++cell) {
        int x = (cell & 63) - 4, y = (cell >> 6) - 3;
        words(0x4ef2, cell | 0xb000, 0);
        assert((int16_t)m68k_read16(0xffbf38) == (x < 0 ? 0 : 32*x) - 32);
        assert((int16_t)m68k_read16(0xffbf3a) == (y < 0 ? 0 : 32*y) - 64);
        assert(m68k_read16(0xffbf32) == 65535);
    }
    for (unsigned i = 0; i < 2; ++i) {
        CPU.d[1] = i ? 576 : 127;
        run(0x4f00);
        assert(m68k_read16(0xffbf38) == 65504 && m68k_read16(0xffbf32) == 65535);
        assert((int16_t)m68k_read16(0xffbf3a) == (i ? 128 : -64));
    }
    m68k_write16(CTX+6, 0xd200);
    m68k_write16(0xffbf18, 0xd200);
    m68k_write16(0xffbf58, 0xd300);
    m68k_write16(0xffbf14, 32);
    for (unsigned i = 0; i <= 64; ++i) {
        CPU.a[0] = CTX;
        m68k_write16(CTX, i);
        m68k_write16(CTX+2, 32);
        assert(run(0x5008) == (i > 0 && i < 63));
        m68k_write16(0xffbf12, i);
        m68k_write8(0xffd307, 0);
        assert(run(0x4ff2) == (i > 0 && i < 63));
        m68k_write8(0xffd307, 128);
        assert(!run(0x4ff2));
    }
}

static void transfer(void) {
    setup();
    /* $1780 has a saved status above its return address. */
    CPU.a[7] = SP - 2;
    m68k_write16(SP - 2, 0x2411);
    m68k_write32(SP, BACK);
    unsigned pc = 0x1780;
    while (pc != BACK) pc = unit_test_step(pc);
    assert(get_sr() == 0x2411 && CPU.a[7] == SP + 4);

    /* Exercise the actual MOVEM frame and both word arguments. */
    for (unsigned i = 0; i < 8; ++i) CPU.d[i] = 73+i;
    for (unsigned i = 0; i < 7; ++i) CPU.a[i] = 81+i;
    m68k_write16(SP + 4, 2);
    m68k_write16(SP + 6, 4);
    m68k_write16(0xffe01e, 0x6000);
    for (unsigned i = 0; i < 512; ++i) VDP.vram[0x6000+i] = 0x77;
    run_with_frames(0x1ffe8);
    for (unsigned i = 0; i < 8; ++i) assert(CPU.d[i] == 73+i);
    for (unsigned i = 0; i < 7; ++i) assert(CPU.a[i] == 81+i);
    for (unsigned i = 0; i < 3; ++i) assert(!VDP.vram[0x6000+i*128]);
    assert(VDP.vram[0x6180] == 0x77);
}

static void rows(unsigned offset) {
    setup();
    m68k_write16(0xffe022, 0xc000);
    m68k_write16(MAP_CELLS + 4, 0x2031);
    CPU.a[5] = 0xc00004;
    CPU.a[6] = 0xc00000;
    CPU.d[1] = 0x4000;
    CPU.d[2] = 0x44000000;
    CPU.d[3] = 0x40800000;
    CPU.d[4] = 0x4200 << 2;
    CPU.d[5] = 0x4100;
    CPU.d[6] = 4;
    CPU.a[7] = SP;
    m68k_write32(SP, offset);
    m68k_write32(SP+4, BACK);
    unsigned pc = 0x7d00;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 12);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP + 8 && CPU.a[0] == 0x4ade8 + 0x200);

    /* Position (64,32) selects cell +4. Discard sub-cell coordinates. */
    m68k_write16(0xffe024, offset);
    CPU.a[2] = CTX;
    for (unsigned i = 0; i < 32; ++i) {
        m68k_write16(CTX, 64+i);
        m68k_write16(CTX+2, 63-i);
        run(0x7c88);
        assert(CPU.a[4] == MAP_CELLS + 4 && CPU.a[0] == 0x4ade8 + 0x200);
    }
}

void video_fragments_tests(void) {
    view();
    transfer();
    rows(0x3f80);
    rows(0x3e80);
}
