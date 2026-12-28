#include "unit_fixture.h"
#include "input.h"
#include "vdp.h"

enum { X = 0xffbef8, PHASE = 0xffbf00, DISTANCE = 0xffbf02, TOP = 0xffffe0 };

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
    m68k_write8(0xffe2b2, 255);
}

static void moving(void) {
    setup();
    m68k_write16(TOP + 4, 27);
    run_frame_stack(0x48bc, TOP);
    assert(m68k_read32(X) == 0x200088);
    pad_set(PAD_LEFT, 1);
    assert(!(uint16_t)run(0x4930));
    pad_set(PAD_LEFT, 0);
    pad_set(PAD_RIGHT, 1);
    assert((uint16_t)run(0x4930) == 0x5252);
    for (unsigned i = 0; i < 22; ++i) {
        run_frame_stack(0x4808, TOP);
        assert(m68k_read16(X) == 36 + 4*i && m68k_read16(DISTANCE) == 84 - 4*i);
        unsigned shade = (1 + (((i + 1) & 31) >> 3))*17;
        for (unsigned j = 0; j < 256; ++j)
            assert(m68k_read8(0xff0000 + j) == (m68k_read8(0x64246 + j) ? shade : 0));
        if (i == 0) {
            assert((uint16_t)run(0x4930) == 8);
            pad_set(PAD_RIGHT, 0);
            pad_set(PAD_A, 1);
            assert((uint16_t)run(0x4930) == 64);
            pad_set(PAD_A, 0);
        }
    }
    assert(m68k_read16(PHASE) == 22);
    pad_set(PAD_LEFT, 1);
    assert((uint16_t)run(0x4930) == 0x4c4c);
    assert((uint16_t)run(0x4930) == 4);
    for (int i = 0; i < 22; ++i) run_frame_stack(0x4808, TOP);
    assert(m68k_read16(X) == 32 && !m68k_read16(DISTANCE));
    pad_set(PAD_LEFT, 0);
}

static void pick(unsigned crest, bool reject) {
    setup();
    if (crest) m68k_write32(X, (32 + 88*crest) << 16 | 136);
    m68k_write16(0xffc050, 5);
    CPU.a[7] = TOP;
    m68k_write32(TOP, BACK);
    unsigned confirms = 0, ticks = 0, taps = 0, polls = 0;
    for (uint32_t pc = 0x26b86, i = 0; pc != BACK; ++i) {
        assert(i < 1000000);
        if (pc == 0x26be0) {
            pad_set(PAD_RIGHT, crest == 2);
            pad_set(PAD_C, ++polls > 1);
        }
        if (pc == 0x26be6) {
            pad_set(PAD_RIGHT, 0);
            pad_set(PAD_C, 0);
        }
        if (pc == 0x1fa3a) {
            vblank(pc);
            pad_set(PAD_B, ++taps & 1);
        }
        if (pc == 0x25bb4) {
            pad_set(PAD_B, 0);
            ticks = 0;
            ++confirms;
        }
        if (pc == 0x25caa) {
            ++ticks;
            pad_set(PAD_DOWN, ticks == 1 && confirms == 1 && reject);
            pad_set(PAD_A, ticks == 2);
        }
        if (pc == 0x25da6) pad_set(PAD_A, 0);
        uint32_t next = unit_test_step(pc);
        if (pc == next && (pc == 0xfda || pc == 0xfee)) vblank(pc);
        pc = next;
    }
    assert(confirms == 1u + reject && CPU.a[7] == TOP + 4);
    assert((uint16_t)CPU.d[0] == (crest + 1) % 3 && m68k_read16(PLAYER_HOUSE) == (uint16_t)CPU.d[0]);
    assert(m68k_read8(0xffc194) && !m68k_read16(0xffc050));
}

void house_picker_tests(void) {
    moving();
    for (unsigned i = 0; i < 3; ++i) pick(i, i == 1);
    setup();
    CPU.d[4] = 0;
    assert(unit_test_step(0x26c32) == 0x26b98);
}
