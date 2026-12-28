/* Unit entry, repair, assault and capture via the same guest ABI. */
#include "unit_fixture.h"

enum { SITE = 32 * 64 + 18, COUNTS = 0x4a9f2, UNIT_COUNTS = 0x4aa06, ENTRY = 0x48802 };

static unsigned enter(uint32_t unit, uint32_t site) {
    m68k_write32(SP + 4, unit);
    m68k_write32(SP + 8, site);
    return (uint16_t)run(ENTRY);
}

static void scene(unsigned type, unsigned owner, unsigned hp) {
    prepare();
    init_sprites();
    run(0xb064);
    run(0x20608);
    m68k_write16(0xffbea2, 64);
    m68k_write8(building + OBJECT_TYPE, type);
    m68k_write8(building + HOUSE, owner);
    m68k_write16(building + HIT_POINTS, hp);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write16(building + OBJECT_FLAGS, 0x2001);
    m68k_write16(building + OBJECT_FLAGS2, 0x6010);
    m68k_write32(HOUSE_BASE + 70*owner + 14, (1u << type) | 2);
    m68k_write8(m68k_read32(COUNTS + 4*owner) + type, 1);
    m68k_write32(SP + 4, building);
    m68k_write16(building + 0x60, run(0x204e4));
    m68k_write8(self + HOUSE, 0);
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write16(self + HIT_POINTS, 25);
    m68k_write8(self + LINKED_UNIT, 255);
    m68k_write8(other + HOUSE, owner);
    m68k_write8(other + LINKED_UNIT, 255);
}

static void friendly(void) {
    scene(13, 0, 100);
    assert(!enter(0, building) && !enter(self, 0));
    m68k_write32(SELECTED_UNIT, self);
    m68k_write8(building + LINKED_UNIT, 2);
    m68k_write8(self + 0x73, 5);
    m68k_write16(self + OBJECT_FLAGS, 11);
    assert(enter(self, building) == 1);
    assert(!m68k_read32(SELECTED_UNIT) && m68k_read16(building + BUILDING_STATE) == 1);
    assert(m68k_read16(self + HIT_POINTS) == 50 && !m68k_read8(self + 0x73));
    assert(m68k_read16(building + 0x56) == 256 && m68k_read16(self + ATTACK_TARGET) == 256);
    assert(m68k_read8(self + LINKED_UNIT) == 2 && m68k_read8(building + LINKED_UNIT) == 1);
    assert(m68k_read32(self + POSITION) == 0x21001300);
    scene(13, 0, 100);
    m68k_write16(self + HIT_POINTS, 50);
    enter(self, building);
    assert(m68k_read16(building + 0x56) == 1);
    scene(12, 0, 100);
    m68k_write8(self + OBJECT_TYPE, HARVESTER);
    m68k_write16(self + ATTACK_TARGET, 0x5555);
    assert(enter(self, building) == 1);
    assert(m68k_read16(building + 0x4e) == 0x5555);
    assert(m68k_read16(building + BUILDING_STATE) == 2 && m68k_read8(self + BODY_DIRECTION) == 128);
    scene(12, 0, 0);
    enter(self, building);
    assert(!m68k_read16(self + OBJECT_FLAGS));
}

static void defended(void) {
    for (int i = 0; i < 2; ++i) {
        scene(3, 2, 200);
        m68k_write16(self + HIT_POINTS, i ? 80 : 25);
        enter(self, building);
        assert(!m68k_read16(self + OBJECT_FLAGS) && m68k_read8(building + HOUSE) == 2);
        assert(m68k_read16(building + HIT_POINTS) == (i ? 100 : 150));
    }
    scene(3, 2, 100);
    m68k_write8(self + OBJECT_TYPE, 6);
    enter(self, building);
    assert(!m68k_read16(self + OBJECT_FLAGS) && m68k_read8(building + HOUSE) == 2);
}

static void capture(void) {
    const unsigned types[] = {2, 3, 4, 4, 4, 5, 8, 12, 13, 17};
    const unsigned product[] = {0, 0, 13, 14, 15, 0, 1, 0, 0, 0};
    for (int i = 0; i < 10; ++i) {
        unsigned type = types[i];
        scene(type, 2, 1);
        if (type == 4) m68k_write16(building + 0x4c, i - 1);
        if (type != 17) m68k_write8(building + LINKED_UNIT, 2);
        if (type == 8) {
            uint32_t pending = m68k_read32(BUILDING_TABLE + 8);
            m68k_write16(pending, 2);
            m68k_write16(pending + OBJECT_FLAGS, 5);
            m68k_write8(pending + HOUSE, 2);
        }
        if (type == 12 || type == 13) {
            m68k_write16(other + 0x10, 0xe6a8);
            m68k_write8(other + OBJECT_TYPE, 2);
            m68k_write8(m68k_read32(UNIT_COUNTS + 8) + 2, 1);
            m68k_write32(SP + 4, other);
            m68k_write16(other + 0x4c, run(0x2058a));
        }
        if (type == 5) m68k_write8(m68k_read32(COUNTS + 8) + type, 2);
        enter(self, building);
        assert(!m68k_read16(self + OBJECT_FLAGS) && !m68k_read8(building + HOUSE));
        assert(m68k_read8(building + VISIBILITY) == 255);
        assert(m68k_read8(MAP_CELLS + SITE*4 + 3) == 1);
        assert(m68k_read16(building + 0x52) == product[i]);
        assert(m68k_read32(HOUSE_BASE + 14) == (1u << type));
        assert(m68k_read32(HOUSE_BASE + 140 + 14) == (type == 5 ? 34u : 2u));
        assert(m68k_read8(m68k_read32(COUNTS) + type) == 1);
        assert(m68k_read8(m68k_read32(COUNTS + 8) + type) == (type == 5));
        if (type == 12 || type == 13) {
            assert(m68k_read8(building + LINKED_UNIT) == 2);
            assert(!m68k_read8(other + HOUSE) && !m68k_read8(other + 0x74));
            assert(!m68k_read8(m68k_read32(UNIT_COUNTS + 8) + 2));
            assert(m68k_read16(0xffe6ae) == m68k_read16(0x4788));
            assert(m68k_read32(0xffdbe8) == sx16(m68k_read16(other + 0x4c)));
        } else assert(m68k_read8(building + LINKED_UNIT) == 255);
    }
    scene(3, 0, 199);
    m68k_write8(self + HOUSE, 2);
    enter(self, building);
    assert(m68k_read8(building + HOUSE) == 2 && m68k_read8(building + VISIBILITY) == 4);
}

void entry_tests(void) {
    friendly();
    defended();
    capture();
}
