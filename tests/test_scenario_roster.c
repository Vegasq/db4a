#include "unit_fixture.h"

static uint32_t allocate(unsigned pc, unsigned slot) {
    words(pc, slot, 0);
    return CPU.a[0];
}

void scenario_roster_tests(void) {
    prepare();
    assert(!allocate(0x2282a, -1));
    assert(!allocate(0x2282a, 6));
    assert(!allocate(0x2282a, 1));
    unsigned last = HOUSE_BASE + 70*4;
    assert(allocate(0x2282a, 4) == last);
    assert(m68k_read16(last + 48) == 65535 && m68k_read16(0xffdc08) == 5);
    m68k_write32(SP + 4, HOUSE_BASE + 70);
    run(0x228bc);
    assert(!m68k_read16(HOUSE_BASE + 74) && m68k_read16(0xffdc08) == 4);
    assert(m68k_read32(0xffdc10) == HOUSE_BASE + 140 && m68k_read32(0xffdc18) == last);
    m68k_write32(SP + 4, last);
    run(0x228bc);
    assert(m68k_read16(0xffdc08) == 3);
    m68k_write32(HOUSE_TABLE, 0);
    assert(!allocate(0x2282a, 2));

    prepare();
    assert(!allocate(0x2defe, -1));
    unsigned pool = 0xff47cc;
    m68k_write32(TEAM_TABLE, pool);
    assert(allocate(0x2defe, 5) == pool + 84*5);
    assert(!allocate(0x2defe, 5));
    m68k_write32(0xffc1e4, 0x20000);
    m68k_write32(0xffc1e8, CTX);
    m68k_write16(CTX + 6, 100);
    m68k_write16(SP + 8, 2);
    m68k_write16(SP + 10, 4);
    m68k_write16(SP + 12, 7);
    words(0x2dfb4, 1, 3);
    assert(CPU.a[0] == pool && m68k_read32(pool + 30) == 0x200c8);
    assert(m68k_read16(pool + TEAM_HOUSE) == 1 && m68k_read16(pool + TEAM_DEFAULT) == 3);
    assert(m68k_read16(pool + TEAM_MIN) == 4 && m68k_read16(pool + TEAM_MAX) == 7);
    assert(m68k_read32(0xffdc60) == pool + 84*5);
    run(0x2dde4);
    assert(m68k_read16(0xffdc5c) == 2 && m68k_read32(0xffdc60) == pool);
    for (unsigned i = 1; i < 16; i++)
        if (i != 5) assert(allocate(0x2defe, -1) == pool + 84*i);
    assert(!allocate(0x2dfb4, 0) && m68k_read16(0xffdc5c) == 16);

    prepare();
    run(0xb790);
    assert(m68k_read16(0xffd318) == 1 && m68k_read32(0xffd31c) == building);
    run(0x4318e);
    assert(m68k_read16(0xffdcbc) == 2 && m68k_read32(0xffdcc0) == self);
    assert(m68k_read16(HOUSE_BASE + 6) == 1 && m68k_read16(HOUSE_BASE + 146) == 1);
}
