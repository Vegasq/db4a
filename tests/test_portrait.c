#include "unit_fixture.h"

enum { FACE = 0xff3e80, TICK = 0xffe01a, SEED = 0xffe016, TAIL = 0xffe2ac };

static void animate(unsigned house, unsigned mode) {
    m68k_write16(SP + 4, house);
    m68k_write32(SP + 6, FACE);
    m68k_write16(SP + 10, mode);
    run(0x1f622);
}

static void timing(void) {
    prepare();
    for (unsigned off = 8; off <= 16; off += 4) m68k_write32(FACE + off, 100);
    m68k_write32(TICK, 100);
    m68k_write32(SEED, 0x654321);
    animate(2, 1);
    assert(m68k_read32(SEED) == 0x654321 && !m68k_read16(TAIL));
    m68k_write32(TICK, 101);
    animate(2, 1);
    assert(m68k_read16(TAIL) == 20);
    assert(m68k_read32(FACE + 16) == 107 && m68k_read16(FACE + 6) == 1);
    assert(m68k_read32(FACE + 12) > 101 && m68k_read32(FACE + 8) >= 101);
    m68k_write16(FACE + 4, 3);
    animate(0, 0);
    assert(!m68k_read16(FACE + 4) && !m68k_read32(FACE + 12));
}

static void expressions(void) {
    unsigned mouths = 0, eyes = 0;
    for (unsigned i = 0; i < 256; ++i) {
        prepare();
        m68k_write32(TICK, 600);
        m68k_write32(SEED, i*0x5493b);
        m68k_write16(FACE, i % 5);
        m68k_write16(FACE + 6, (i % 7) - 3);
        m68k_write32(FACE + 16, i & 1 ? 1 : 0);
        unsigned house = (i >> 2) % 3;
        animate(house, i % 3);
        unsigned mouth = m68k_read16(FACE + 4), eye = m68k_read16(FACE);
        assert(mouth < 5 && eye < 5);
        eyes |= 1u << eye;
        mouths |= 1u << mouth;
        if (!house) assert(m68k_read32(FACE + 16) == 18600);
        if (i % 3 == 1) {
            unsigned delay = m68k_read32(FACE + 12) - 600;
            if (!mouth) assert(delay >= 7 && delay <= 30);
            else if (mouth < 4) assert(delay >= 6 && delay <= 10);
            else assert(delay >= 5 && delay <= 6);
        } else assert(!mouth);
    }
    assert(mouths == 31 && eyes == 31);
    for (unsigned pending = 1; pending <= 4; ++pending) {
        prepare();
        m68k_write32(TICK, 2);
        m68k_write16(FACE + 2, pending);
        animate(2, 0);
        assert(m68k_read16(FACE) == pending && !m68k_read16(FACE + 2));
        assert(m68k_read32(FACE + 8) > 2);
    }
    prepare();
    m68k_write32(TICK, 1);
    animate(3, 3);
    assert(!m68k_read32(FACE + 16));
    CPU.a[7] = SP;
    CPU.d[4] = 1;
    CPU.a[2] = FACE;
    m68k_write16(FACE, 2);
    assert(unit_test_step(0x1f8f8) == 0x1f904 && unit_test_step(0x1f904) == 0x1f90a);
    assert(unit_test_step(0x1f90a) == 0x1f910 && unit_test_step(0x1f910) == 0x437e);
    assert(!m68k_read16(FACE) && m68k_read16(FACE + 2) == 1);
}

void portrait_tests(void) {
    timing();
    expressions();
}
