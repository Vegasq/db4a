#include "unit_fixture.h"

enum { POOL = 0xffde58, COUNT = 0xffdcbc, LIST = 0xffdcc0, GOAL = 32 * 64 + 24 };

static void setup(void) {
    prepare();
    init_sprites();
    run(0x20608);
    m68k_write32(POOL, m68k_read32(UNIT_TABLE));
    m68k_write16(0xffc224, 111);
    m68k_write32(0xffe016, 0x123456);
    m68k_write8(0xa01b21, 0);
    m68k_write8(self + HOUSE, 0);
    m68k_write8(self + OBJECT_TYPE, 0);
    m68k_write8(self + LINKED_UNIT, 255);
    m68k_write8(other + OBJECT_TYPE, HARVESTER);
    m68k_write8(other + HOUSE, 2);
    m68k_write16(building + OBJECT_ID, 0);
    m68k_write8(building + HOUSE, 0);
    m68k_write8(building + OBJECT_TYPE, 12);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write32(LIST, self);
    m68k_write32(LIST + 4, other);
}

static uint32_t bring(unsigned house, unsigned type, unsigned target) {
    m68k_write16(SP + 8, target);
    words(0x48102, house, type);
    assert(!m68k_read16(0xffc148));
    return CPU.a[0];
}

static void replacement(void) {
    setup();
    m68k_write16(COUNT, 2);
    assert(words(0x432d2, -1, -1) == 1);
    assert(words(0x432d2, 2, HARVESTER) == 1);
    assert(words(0x432d2, 2, 3) == 0);
    assert(words(0x48060, 2, 0) == 1);
    assert(!words(0x48060, 0, 0));
    m68k_write8(self + LINKED_UNIT, 2);
    assert(words(0x48060, 0, 0) == 1);
    m68k_write8(other + OBJECT_TYPE, 3);
    assert(!words(0x48060, 0, 0));
    m68k_write16(0xffd318, 1);
    m68k_write32(0xffd31c, building);
    assert(words(0x48060, 0, 0) == 1);
    assert(m68k_read16(COUNT) == 4);
}

static void arrivals(void) {
    setup();
    assert(bring(0, 26, tile_ref(GOAL)) == m68k_read32(0xffc260));
    assert(m68k_read16(COUNT) == 1);
    setup();
    uint32_t unit = bring(0, HARVESTER, 0);
    assert(unit && m68k_read8(unit + AMOUNT) == 1 && m68k_read16(COUNT) == 2);
    uint32_t carrier = m68k_read32(LIST);
    assert(m68k_read8(carrier + LINKED_UNIT) == m68k_read16(unit));
    setup();
    assert(bring(1, 3, tile_ref(GOAL)));
    setup();
    m68k_write16(COUNT, 1);
    assert(bring(0, 3, 0));
    assert(m68k_read16(COUNT) == 2 && m68k_read8(self + LINKED_UNIT) != 255);
    setup();
    m68k_write16(COUNT, 1);
    m68k_write16(self + MOVE_TARGET, tile_ref(GOAL));
    assert(bring(0, 3, 0));
    assert(m68k_read16(COUNT) == 3);
    setup();
    m68k_write32(POOL, 0);
    assert(!bring(0, 26, 0));
    assert(!bring(0, HARVESTER, 0) && m68k_read16(HOUSE_BASE + 2) == 1);
    assert(!bring(0, HARVESTER, 0) && m68k_read16(HOUSE_BASE + 2) == 1);
    m68k_write16(COUNT, 1);
    assert(!bring(0, 3, 0));
    assert(!m68k_read16(COUNT));

    /* Put the viewport on the chosen edge to force the second draw. */
    setup();
    unit = bring(0, 26, 0);
    uint32_t pos = m68k_read32(unit + POSITION);
    setup();
    m68k_write16(0xffe3be, ((pos >> 8) & 255) * 32);
    m68k_write16(0xffe3c0, (pos >> 24) * 32);
    unit = bring(0, 26, 0);
    assert(unit && m68k_read32(unit + POSITION) != pos);
}

void reinforcement_tests(void) {
    replacement();
    arrivals();
}
