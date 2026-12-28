#include "unit_fixture.h"

static void idle(void) {
    prepare();
    assert(!callback(0x1143e, UNIT_TAG | 2));
    assert(!callback(0x1143e, BUILDING_TAG));
    m68k_write8(building + HOUSE, 2);
    assert(callback(0x1143e, BUILDING_TAG) == 1);
    m68k_write16(building + BUILDING_STATE, 1);
    assert(!callback(0x1143e, BUILDING_TAG));
    m68k_write16(0xffd318, 1);
    m68k_write32(0xffd31c, building);
    m68k_write8(building + OBJECT_TYPE, 12);
    assert(!callback(0x1143e, 12));
    m68k_write16(building + BUILDING_STATE, 0);
    assert(callback(0x1143e, 12) == BUILDING_TAG);
}

static void message(void) {
    prepare();
    m68k_write32(SP + 4, CTX);
    m68k_write32(CTX + 4, INFO);
    m68k_write32(INFO, INFO + 16);
    m68k_write16(INFO + 18, 8);
    const char *fmt = "%d %d %d";
    for (unsigned i = 0; i <= 8; ++i) m68k_write8(INFO + 24 + i, fmt[i]);
    m68k_write8(CTX+11, -1);
    m68k_write16(CTX+20, 1);
    m68k_write16(CTX+22, -5);
    m68k_write16(CTX+24, 7);
    m68k_write16(CTX+26, 42);
    assert(!run(0x11014));
    const char *line = "-5 7 42";
    for (unsigned i = 0; i <= 7; ++i) assert(m68k_read8(0xffc5b0+i) == line[i]);
}

void script_queries_tests(void) {
    idle();
    message();
    prepare();
    assert(!run(0xc64e) && !run(0x11106) && !run(0x2e500) && !run(0x43cec));
    m68k_write32(CURRENT_TEAM, INFO);
    assert(!run(0x2e504) && CPU.a[0] == INFO);
    assert(!run(0x457ee));
    m68k_write16(self + OBJECT_FLAGS, 0x103);
    assert(run(0x457ee) == 1);
    m68k_write32(CURRENT_BUILDING, building);
    m68k_write16(building + 0x4e, 3);
    assert(callback(0xcd06, 0) == 96);
    assert(!(callback(0xcd06, UNIT_TAG | 2) & 31));
    assert(!callback(0xcfe2, 47) && last_sound == 47);
    m68k_write8(building + HOUSE, 1);
    assert(!callback(0xcfe2, 38) && last_sound == 47);
    assert(callback(0x11260, 0) == 65535);
    assert(callback(0x11260, UNIT_TAG | 2) == 2);
    assert(callback(0x11260, TILE_TAG | 0x381) == 192);
    assert(!callback(0x43cf0, 0));
    callback(0x43cf0, UNIT_TAG | 2);
    callback(0x43cf0, BUILDING_TAG);
}
