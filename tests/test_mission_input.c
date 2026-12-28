#include "unit_fixture.h"
#include "input.h"

enum {
    FRAME = 0xffe006, PREVIOUS = 0xffe008, ELAPSED = 0xfffffe, HANDLER = 0xffe002,
    COUNTDOWN = 0xffc574, HIGHLIGHT = 0xffbf88, PENDING = 0xffbf2a, CURSOR = 0xffbf12
};

static void frame_clock(void) {
    static const uint16_t pairs[][2] = {
        {0, 1}, {1, 0}, {2, 6}, {0xffff, 2}, {0x8000, 0x7fff}, {0x7fff, 0x8000}
    };
    for (unsigned i = 0; i < sizeof pairs / sizeof *pairs; ++i) {
        for (int timer = -1; timer <= 1; ++timer) {
            prepare();
            uint16_t old = pairs[i][0], now = pairs[i][1], delta = now - old;
            m68k_write16(PREVIOUS, old);
            m68k_write16(FRAME, now);
            m68k_write16(COUNTDOWN, 2);
            m68k_write16(HIGHLIGHT, timer);
            uint32_t full = delta + ((int16_t)now < (int16_t)old ? 65536u : 0);
            assert(run(0x4664) == full);
            assert(m68k_read16(PREVIOUS) == now && m68k_read16(ELAPSED) == delta);
            assert(m68k_read16(COUNTDOWN) == (uint16_t)(2 - delta));
            assert(m68k_read16(HIGHLIGHT) == (uint16_t)(timer > 0 ? timer - delta : timer));
        }
    }
    prepare();
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    m68k_write32(FRAME, 0xffffffff);
    uint32_t pc = 0x4664;
    for (int i = 0; i < 4; ++i) pc = unit_test_step(pc);
    assert(pc == 0xfda && CPU.a[7] == SP - 8);
    vblank(pc);
    for (int i = 0; pc != BACK; ++i) {
        assert(i < 10);
        pc = unit_test_step(pc);
    }
    assert(m68k_read16(ELAPSED) == 1 && !m68k_read16(PREVIOUS));
    assert(CPU.a[7] == SP + 4);
}

static void menu_buttons(void) {
    prepare();
    pad_write_ctrl(0, 64);
    pad_write_ctrl(1, 64);
    m68k_write8(0xa01b21, 0);
    for (int held = 255; held >= 0; --held) {
        for (int bit = 0; bit < PAD_COUNT; ++bit) pad_set(bit, (held >> bit) & 1);
        uint8_t want = held & 128 ? 'S' : held & 16 ? 'A' : held & 32 ? 'B' :
                       held & 64 ? 'C' : held & 1 ? 'U' : held & 2 ? 'D' :
                       held & 4 ? 'L' : held & 8 ? 'R' : 0;
        assert((uint8_t)run(0x4d46) == want && m68k_read8(PENDING + 1) == want);
    }
}

static void input_handoff(void) {
    for (int blocked = 0; blocked < 2; ++blocked) {
        prepare();
        CPU.a[7] = SP;
        m68k_write32(SP, BACK);
        m68k_write16(PENDING, 0x5342);
        m68k_write8(0xffbe9c, blocked);
        uint32_t pc = unit_test_step(0x4c88);
        if (!blocked) {
            assert(unit_test_step(pc) == 0xe260 && m68k_read32(SP - 4) == 0x4c96);
            /* Return from the order handler with all flags set. */
            CPU.a[7] = SP;
            set_sr(0x231f);
            pc = unit_test_step(0x4c96);
            assert(get_sr() == 0x231f);
        }
        assert(m68k_read16(PENDING) == (blocked ? 0x5342 : 'S'));
        assert(pc == 0x4cae && unit_test_step(pc) == 0x294be);
        assert(m68k_read32(SP - 4) == 0x4cb4);
        CPU.a[7] = SP;
        assert(unit_test_step(0x4cb4) == BACK);
    }
}

static void switch_handler(void) {
    prepare();
    m68k_write32(CURSOR, 0x00890065);
    m68k_write32(0xffe3be, 0x00100002);
    m68k_write32(0xffbf32, -1);
    m68k_write32(0xffbf36, -1);
    m68k_write16(0xffbf3a, -1);
    m68k_write16(0xffbf26, 9);
    m68k_write16(PENDING, 0x4142);
    run(0x4cbe);
    assert(m68k_read32(HANDLER) == 0x608e && m68k_read32(CURSOR) == 0x0070005e);
    assert(m68k_read16(PENDING) == 'B' && !m68k_read16(0xffbf26));
    assert(!m68k_read32(0xffbf32) && !m68k_read32(0xffbf36) && !m68k_read16(0xffbf3a));
    m68k_write16(0xffbf32, 5);
    run(0x4cbe);
    assert(m68k_read16(0xffbf32) == 5);
    run(0x4d16);
    assert(m68k_read32(HANDLER) == 0x6d0c && !m68k_read16(0xffbf32));
    m68k_write8(PENDING, 'A');
    run(0x4d16);
    assert(m68k_read8(PENDING) == 'A');
    m68k_write32(SP + 4, 0x00180018);
    m68k_write32(SP + 8, 0x012800c8);
    run(0x4da8);
    assert(m68k_read32(CURSOR + 8) == 0x00180018 && m68k_read32(CURSOR + 12) == 0x012800c8);
    m68k_write32(0xffe3ec, 0x00200040);
    words(0x4dc2, 0xf000 | (7 * 64 + 4), 0);
    assert(m68k_read32(CURSOR) == 0x006000a0);
    run(0x4de4);
    m68k_write16(0xffbf60, 0xf320);
    m68k_write8(0xfff327, 0x98);
    run(0x4de4);
    assert(m68k_read8(0xfff327) == 0x18);
    m68k_write32(0xffbf08, CTX);
    run(0x4de4);
    assert(m68k_read8(0xffbf0d) == 2);
    run(0x4de4);
    assert(!CPU.z);
}

void mission_input_tests(void) {
    frame_clock();
    menu_buttons();
    input_handoff();
    switch_handler();
}
