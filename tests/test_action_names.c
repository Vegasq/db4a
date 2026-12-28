#include "unit_fixture.h"

static int fold(int value) {
    return value >= 'A' && value <= 'Z' ? value + 32 : (int8_t)value;
}

void action_names_tests(void) {
    prepare();
    m68k_write32(SP + 4, 0);
    assert(run(0x130b0) == UINT32_MAX);
    m68k_write32(SP + 4, CTX);
    assert(run(0x130b0) == UINT32_MAX);
    for (unsigned i = 0; i < 14; ++i) {
        uint32_t name = m68k_read32(0x6cef4 + 12*i);
        for (unsigned j = 0; ; ++j) {
            uint8_t c = m68k_read8(name+j);
            m68k_write8(CTX+j, c == ' ' || !c ? c : c ^ 32);
            if (!c) break;
        }
        assert(run(0x130b0) == i);
    }

    for (unsigned i = 0; i < 256; ++i) m68k_write8(CTX+i, i+1);
    m68k_write8(CTX+256, 'a');
    run(0x29a80);
    assert(CPU.a[0] == CTX && m68k_read8(CTX+256) == 'a');
    for (unsigned i = 1; i < 256; ++i)
        assert(m68k_read8(CTX+i-1) == (i >= 'a' && i <= 'z' ? i-32 : i));

    m68k_write32(SP + 8, INFO);
    m68k_write32(CTX, 0x41004100);
    m68k_write32(INFO, 0x61004200);
    assert(!run(0x29a34));
    for (unsigned i = 0; i <= 3; ++i) {
        m68k_write32(SP + 12, i);
        assert(run(0x299e4) == (i == 3 ? UINT32_MAX : 0));
    }
    m68k_write32(SP + 12, 1);
    for (unsigned i = 0; i < 256; ++i) {
        m68k_write8(CTX, i);
        for (unsigned j = 0; j < 256; ++j) {
            m68k_write8(INFO, j);
            int diff = fold(i) - fold(j);
            int expected = (diff > 0) - (diff < 0);
            assert((int32_t)run(0x299e4) == expected);
            assert((int32_t)run(0x29a34) == expected);
        }
    }
}
