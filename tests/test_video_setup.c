#include "unit_fixture.h"
#include "vdp.h"
#include "input.h"

enum { MODE = 0xffe00c, HANDLER = 0xffe002, FRAME = 0xffe006,
       CALLBACK = 0xffe012, COLORS = 0xffe2b4, DATA = 0xff1000 };

static void setup(void) {
    prepare();
    vdp_reset();
    m68k_write8(0xa01b21, 0);
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    m68k_write16(MODE, 0x8124);
    m68k_write16(MODE + 2, 0x8f02);
    m68k_write16(0xffe010, 1);
    m68k_write16(0xc00004, 0x8f02);
}

/* Allow frame and transfer waits to spin once, then deliver a real
 * level-six interrupt, including queue handling and any active hook. */
uint32_t run_frame_stack(uint32_t pc, uint32_t sp) {
    CPU.a[7] = sp;
    m68k_write32(sp, BACK);
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 1000000);
        unsigned next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(CPU.a[7] == sp + 4);
    return CPU.d[0];
}

uint32_t run_with_frames(uint32_t pc) {
    return run_frame_stack(pc, SP);
}

static void work_memory(void) {
    setup();
    /* The boot clear would overwrite the normal fixture return address. */
    CPU.a[7] = 0xfffffc;
    m68k_write32(CPU.a[7], BACK);
    uint32_t pc = 0x496;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 30000);
        pc = unit_test_step(pc);
    }
    assert(m68k_read32(0xfff3b0) == UINT32_MAX && !m68k_read32(0xfff3ac));
    assert(m68k_read32(0xfffff8) == UINT32_MAX && CPU.a[7] == 0x1000000);
    setup();
    for (int i = 0; i < 2; ++i) {
        uint32_t p = m68k_read32(i ? 0x4aa06 : 0x4a9f2);
        m68k_write32(p, -1);
        m68k_write32(p + 156, -1);
    }
    run(0x45de);
    for (int i = 0; i < 2; ++i) {
        uint32_t p = m68k_read32(i ? 0x4aa06 : 0x4a9f2);
        assert(!m68k_read32(p) && !m68k_read32(p + 156));
    }
    m68k_write32(DATA - 4, -1);
    m68k_write32(DATA, -1);
    CPU.a[7] = 0xfff800;
    m68k_write32(CPU.a[7], BACK);
    pc = 0x45fc;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 6000);
        pc = unit_test_step(pc);
    }
    assert(m68k_read32(DATA - 4) && !m68k_read32(DATA) && CPU.a[0] == DATA + 8*0x15df);
}

static void configure(void) {
    setup();
    run(0x442e);
    words(0x4430, 1, 3);
    assert(VDP.reg[16] == 0x13);
    unsigned base[] = {0xc000, 0xe000, 0xd400, 0xfc00};
    unsigned reg[] = {2, 4, 13, 5}, expected[] = {0x30, 7, 0x35, 0x7e};
    for (int i = 0; i < 4; ++i) {
        words(0x4448 + 30*i, base[i], 0);
        assert(VDP.reg[reg[i]] == expected[i]);
    }
    m68k_write32(0xffe3b6, 0x01230456);
    m68k_write32(0xffe3ba, 0x009a0021);
    run(0xfa2);
    assert(VDP.vram[0xd400] == 1 && VDP.vram[0xd403] == 0x56);
    assert(VDP.vsram[0] == 0x9a && VDP.vsram[1] == 0x21);
    run(0x536);
    assert(!VDP.vsram[0] && !VDP.vsram[1]);
    m68k_write32(DATA, 0x02460ace);
    m68k_write16(SP + 8, 2);
    m68k_write32(SP + 10, DATA);
    words(0x44c0, 1, 5);
    assert(VDP.cram[21] == 0x246 && VDP.cram[22] == 0xace);
    run(0x41c);
    for (unsigned i = 0; i < 64; i++) assert(!VDP.cram[i]);
    run(0x4304);
    assert(vdp_autoinc() == 2 && !VDP.vram[0xd400]);
    run(0x4352);
    assert(VDP.reg[1] == 0x64 && m68k_read16(MODE) == 0x8164);
    run(0x4342);
    assert(VDP.reg[1] == 0x24 && m68k_read16(MODE) == 0x8124);
    words(0x43a2, 0, 0);
    assert(m68k_read16(0xffe00a) == 256);
    words(0x43a2, 1, 0);
    assert(m68k_read16(0xffe00a) == 320);
    words(0x439a, 0x143, 0);
    assert(m68k_read8(0xffe41e) == 67);
    run(0x4372);
    run(0x4318);
}

static void timing(void) {
    setup();
    assert(!run(0x4612) && m68k_read32(HANDLER) == 0x4500);
    assert(words(0x4792, 0, 0) == 0x4500 && !m68k_read32(HANDLER));
    run_with_frames(0x43f2);
    assert(run(0x433c) == 1);
    run(0x4764);
    assert(m68k_read16(FRAME + 2) == 1);
    m68k_write16(0xffe41a, 123);
    run(0x49be);
    assert(!m68k_read16(0xffe41a));
    run_with_frames(0x4716);
    run_with_frames(0x474c);
    assert(!m68k_read32(FRAME) && !m68k_read16(0xfffffe));
}

static void fades(void) {
    setup();
    m68k_write32(DATA, 0x0e42064c);
    m68k_write32(SP + 4, DATA);
    run(0x43ce);
    run_with_frames(0x43f6);
    assert(VDP.cram[0] == 0xe42 && VDP.cram[1] == 0x64c);
    CPU.d[0] = 1;
    CPU.d[1] = 1;
    run(0x47a);
    run_with_frames(0x43f6);
    assert(VDP.cram[0] == 0xe42 && !VDP.cram[1]);
    assert((uint16_t)words(0x43c2, 2, 0) == 1);
    m68k_write32(SP + 4, DATA);
    m68k_write32(DATA, 0x02200eee);
    run_with_frames(0x4320);
    assert(VDP.cram[0] == 0x220 && VDP.cram[1] == 0xeee);
    m68k_write32(CALLBACK, 0x433c);
    run_with_frames(0x4330);
    for (unsigned i = 0; i < 64; ++i) assert(!VDP.cram[i]);
    m68k_write32(SP + 4, DATA);
    run_with_frames(0x4a20);
    assert(!CPU.c && m68k_read16(COLORS) == 0x220);
    m68k_write32(CALLBACK, 0);
    m68k_write32(SP + 4, 0);
    run_with_frames(0x4a20);
    m68k_write32(SP + 4, 0x00010001);
    m68k_write32(SP + 8, DATA);
    run_with_frames(0x4308);
    assert(!VDP.cram[0] && VDP.cram[1] == 0xeee);
}

void video_setup_tests(void) {
    work_memory();
    configure();
    timing();
    fades();
}
