#include "unit_fixture.h"

static void factory_level(unsigned kind, unsigned house, unsigned stage) {
    prepare();
    m68k_write16(0xffc050, stage);
    m68k_write16(PLAYER_HOUSE, house);
    m68k_write8(building + HOUSE, house);
    m68k_write16(building + 0x4c, house);
    m68k_write8(building + OBJECT_TYPE, kind);
    uint32_t counts = m68k_read32(0x4a9f2 + house*4);
    m68k_write8(counts + 3, 1);
    m68k_write32(SP + 4, building);
    run(0x293c4);
    unsigned level = 0;
    if (kind == 3 && stage >= 3 && stage <= 8) {
        if (stage == 3) level = 1;
        else {
            assert(m68k_read8(building + OBJECT_TYPE) == 4);
            assert(!m68k_read8(counts + 3) && m68k_read8(counts + 4) == 1);
            level = (stage >= 5) + (stage >= 6 && house != 2) + (stage >= 7 && house == 1);
        }
    }
    if ((stage == 7 || stage == 8) && (kind == 8 || (kind == 5 && house))) level = 1;
    assert(m68k_read8(building + 0x54) == level);
}

void order_feedback_tests(void) {
    for (unsigned s = 2; s <= 9; ++s)
        for (unsigned h = 0; h < 3; ++h) {
            factory_level(3, h, s);
            factory_level(5, h, s);
            factory_level(8, h, s);
        }
    prepare();
    m68k_write16(0xffc224, 111);
    for (unsigned i = 0; i < 256; ++i) {
        m68k_write8(MAP_CELLS + 4*94, i);
        unsigned frame = i/2 < 96 || i/2 > 111 ? 1 : m68k_read8(0x45cc + i/2 - 96);
        assert((uint16_t)words(0x4590, 94, 0) == frame);
    }
    words(0x4b24, -10, 7);
    assert(m68k_read32(0xffbf0e) == 0xfff60007);
    words(0xa74e, 0, 0);
    uint32_t record = 0xff8200;
    m68k_write32(SP + 4, CTX);
    m68k_write16(SP + 8, 260);
    m68k_write16(SP + 10, 9);
    m68k_write16(SP + 12, 6);
    m68k_write16(CTX + 6, (uint16_t)record);
    m68k_write8(record + 7, 129);
    run(0xa74e);
    assert(last_sound == 6 && m68k_read8(record) == 6 && m68k_read8(CTX + 5) == 9);
    assert(m68k_read16(record + 4) == 0x0404 && m68k_read8(record + 7) == 161);
}
