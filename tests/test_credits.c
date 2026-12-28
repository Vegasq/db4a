#include "unit_fixture.h"

enum {
    SHOWN = 0xffc058, TICKS = 0xffc594, CADENCE = 0xffd6b4, NEXT_TICK = 0xffd6b8,
    FRACTION = 0xffd6bc, ROLLING = 0xffd6c0, DIGITS = 0xffc85a, WARNING = 0xffc862,
    VISIBLE_TIME = 0xffc864, DELAY = 0xffc866, TAIL = 0xffe2ac, QUEUE = 0xffe02a
};

static void setup(unsigned shown, unsigned balance, unsigned rolling, int fraction) {
    prepare();
    init_sprites();
    run(0x9bda);
    m68k_write32(SHOWN, shown);
    m68k_write32(HOUSE_BASE + HOUSE_CREDITS, balance);
    m68k_write32(ROLLING, rolling);
    m68k_write32(FRACTION, fraction);
    m68k_write32(TICKS, 100);
}

static void digits(unsigned number) {
    char expected[16];
    assert(snprintf(expected, sizeof expected, "%6u", number) == 6);
    for (int i = 0; i < 6; ++i) assert(m68k_read8(DIGITS + i) == expected[i]);
}

static void timer(void) {
    setup(30, 30, 30, 0);
    m68k_write16(0xfffffe, 2);
    uint32_t sprite = sx16(m68k_read16(WARNING));
    m68k_write8(sprite + 7, 0);
    words(0x11f34, 0, 0);
    assert(m68k_read32(NEXT_TICK) == 101 && m68k_read16(DELAY) == 65535);
    words(0x11f34, 0, 0);
    words(0x99a8, 0, 0);
    assert(m68k_read16(VISIBLE_TIME) == 90 && !m68k_read16(DELAY));
    words(0x99a8, 1, 0);
    assert(m68k_read16(DELAY) == 65534);
    words(0x99a8, 1, 0);
    assert(m68k_read16(VISIBLE_TIME) == 88);
    m68k_write16(0xfffffe, 89);
    words(0x99a8, 1, 0);
    assert(m68k_read16(VISIBLE_TIME) == 60 && m68k_read16(DELAY) == 900);
}

static void counter(void) {
    setup(0, 1000, 0, 0);
    words(0x11f34, 0, 2);
    digits(16);
    assert(m68k_read32(SHOWN) == 16 && last_sound == 52);
    assert(m68k_read16(TAIL) == 60);
    for (unsigned i = 0; i < 6; ++i) {
        unsigned addr = QUEUE + 10*i;
        assert(m68k_read32(addr + 2) == 0x50acc + 32*(i < 4 ? 0 : i == 4 ? 2 : 7));
        assert(m68k_read32(addr + 6) == 0xf6c00010u + (i << 21));
    }
    words(0x11f34, 0, 3);
    assert(m68k_read16(TAIL) == 60);
    m68k_write32(SHOWN, 17);
    words(0x11f34, 0, 3);
    digits(17);
    assert(m68k_read16(TAIL) == 70 && m68k_read32(ROLLING) == 17);
    words(0x11f34, 0, 1);
    assert(m68k_read16(CADENCE) == 2);

    setup(50, 51, 50, 0);
    words(0x11f34, 0, 0);
    assert(m68k_read32(FRACTION) == 1 && m68k_read32(SHOWN) == 50);
    digits(51);
    setup(51, 50, 51, 0);
    words(0x11f34, 0, 1);
    assert(m68k_read32(FRACTION) == UINT32_MAX && m68k_read32(SHOWN) == 50);
    digits(51);
    setup(2000, 1, 2000, 0);
    words(0x11f34, 0, 0);
    assert(m68k_read32(SHOWN) == 1984 && m68k_read32(ROLLING) == 1985 && last_sound == 53);
    setup(1, 0, 0, 0);
    words(0x11f34, 0, 0);
    assert(!m68k_read16(CADENCE));
    words(0x11f34, 0, 1);
    digits(0);
    setup(1, 65535, 0, 0);
    words(0x11f34, 0, 1);
    assert(!m68k_read32(FRACTION));
    for (int i = 0; i < 2; ++i) {
        setup(1, i ? UINT32_MAX : 0, 1, -64);
        words(0x11f34, 0, 1);
        assert(!m68k_read32(HOUSE_BASE + HOUSE_CREDITS) && !m68k_read32(SHOWN));
    }
}

void credits_tests(void) {
    timer();
    counter();
    prepare();
    init_sprites();
    m68k_write16(0xffc754, 177);
    run(0xa62e);
    assert(m68k_read16(0xffc754) == 176 && m68k_read8(0xffc757) == 2);
    for (int i = 0; i < 3; ++i) run(0xa62e);
    assert(m68k_read16(0xffc754) == 176);
}
