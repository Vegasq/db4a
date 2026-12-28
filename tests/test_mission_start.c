#include "unit_fixture.h"
#include "script.h"

static void pools(void) {
    static const struct { unsigned pc, ptr, size; } cases[] = {
        {0x4313c, 0xffde58, 0x37c8}, {0x2de28, TEAM_TABLE, 0x540},
        {0x227b4, HOUSE_TABLE, 0x1a4}, {0xb7fe, 0xffd4b4, 0x1bf2}
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        prepare();
        m68k_write32(cases[i].ptr, 0);
        assert(words(cases[i].pc, 0, 0) == cases[i].size);
        m68k_write32(SP + 4, 0xff1000);
        unsigned end = 0xff1000 + cases[i].size;
        m68k_write16(end, 0x1234);
        for (int j = 0; j < 2; ++j) {
            m68k_write16(end-2, -1);
            assert(run(cases[i].pc) == cases[i].size);
            assert(m68k_read32(cases[i].ptr) == 0xff1000);
            assert(!m68k_read16(end-2) && m68k_read16(end) == 0x1234);
            m68k_write32(SP + 4, 0);
        }
        if (cases[i].ptr == HOUSE_TABLE) {
            /* Clearing all six records also clears their active bits.
             * Re-enter the loop with one active house to test +8. */
            for (int h = 0; h < 6; ++h) assert(!m68k_read16(0xff1008 + 70*h));
            m68k_write16(0xff1000 + 70 + OBJECT_FLAGS, 1);
            uint32_t pc = 0x227ee;
            for (int j = 0; pc != 0x2280e; ++j) {
                assert(j < 100);
                pc = unit_test_step(pc);
            }
            assert(m68k_read16(0xff1008 + 70) == 10);
        }
    }
}

/* Stop at the house picker and scenario transition. Supply their
 * return values while preserving the caller's exact stack layout. */
static void start(bool resume) {
    prepare();
    m68k_write16(0xffc024, resume);
    m68k_write16(0xffc050, 4);
    m68k_write16(PLAYER_HOUSE, 2);
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    uint32_t pc = 0x16ba4;
    unsigned picked = 0, loaded = 0;
    for (int step = 0; pc != BACK; ++step) {
        assert(step < 50000);
        if (pc == 0x26b86 || pc == 0x264f4) {
            if (pc == 0x26b86) {
                assert(m68k_read16(PLAYER_HOUSE) == 5);
                ++picked;
                CPU.d[0] = 1;
            } else {
                assert(m68k_read16(CPU.a[7]+4) == (resume ? 2 : 1));
                assert(m68k_read16(CPU.a[7]+6) == (resume ? 5 : 1));
                ++loaded;
            }
            pc = m68k_read32(CPU.a[7]);
            CPU.a[7] += 4;
        } else pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP + 4 && picked == !resume && loaded == 1);
    assert(m68k_read32(0xffde58) == 0xff1000 && m68k_read32(TEAM_TABLE) == 0xff47cc);
    assert(m68k_read32(HOUSE_TABLE) == 0xff4d10 && m68k_read32(0xffd4b4) == 0xff4eb8);
    assert(script_read_descriptor(0xffc1b0).callbacks == 0xfed20);
    assert(script_read_descriptor(0xffc1e0).callbacks == 0xfece4);
    assert(script_read_descriptor(0xffc1c8).callbacks == 0x6b998);
    assert(m68k_read16(0xffc264) == 4);
}

void mission_start_tests(void) {
    pools();
    prepare();
    words(0x126c8, 0, 0);
    assert(!CPU.a[0]);
    for (unsigned i = 0; i < 5; ++i) {
        m68k_write8(0xffc03c, i);
        m68k_write32(SP + 4, 0x16b96);
        run(0x126c8);
        assert(CPU.a[0] == 0xffd6d8 && m68k_read8(CPU.a[0]+4) == '.');
        for (int j = 0; j < 4; ++j)
            assert(m68k_read8(CPU.a[0]+5+j) == m68k_read8(0x6c6e4+4*i+j));
    }
    start(false);
    start(true);
}
