/* Construction from real production records and MCV deployment. */
#include "unit_fixture.h"

enum {
    HOME = 17 * 64 + 10, ROCK = 124, SLAB = 126, SAND = 127, WALL = 34,
    COUNT = 0xffd318, LIST = 0xffd31c, OVERRIDE = 0xffc148, COUNTS = 0x4a9f2
};

static void scene(unsigned ground) {
    prepare();
    init_sprites();
    run(0xb064);
    run(0x20608);
    m68k_write16(0xffbea2, 64);
    m68k_write32(0xffd4b4, building);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write16(0xffc230, SLAB);
    m68k_write16(0xffc234, WALL - 1);
    m68k_write16(0xffc224, 111);
    for (int y = -2; y < 4; ++y)
        for (int x = -2; x < 4; ++x)
            m68k_write16(MAP_CELLS + 4*(HOME + 64*y + x), ground);
}

static uint32_t create(unsigned kind, unsigned owner, uint16_t tile) {
    m68k_write16(SP + 4, 0xffff);
    m68k_write16(SP + 6, kind);
    m68k_write16(SP + 8, owner);
    m68k_write16(SP + 10, tile);
    run(0xe580);
    return CPU.a[0];
}

static void deploy(void) {
    /* Each of the four overlapping yard footprints has one unique
     * corner. Leave the first n corners on sand to force n retries. */
    const int corners[] = {65, 63, -63, -65};
    for (unsigned n = 0; n <= 4; ++n) {
        scene(ROCK);
        for (unsigned i = 0; i < n; ++i)
            m68k_write16(MAP_CELLS + 4*(HOME + corners[i]), SAND);
        unsigned ok = n != 4;
        assert(callback(0x45e2c, 0) == ok);
        assert(m68k_read16(COUNT) == ok);
        assert(m68k_read8(m68k_read32(COUNTS + 8) + 8) == ok);
        assert(!!(m68k_read16(self + OBJECT_FLAGS) & 1) == !ok);
        if (ok) {
            uint32_t b = m68k_read32(LIST);
            uint16_t cell = HOME + m68k_read16(0xfee20 + 2*n);
            assert(m68k_read8(b + HOUSE) == 2 && m68k_read8(b + OBJECT_TYPE) == 8);
            assert(m68k_read32(b + POSITION) == ((uint32_t)(cell >> 6) << 24 | (cell & 63) << 8));
        }
    }
}

static void foundation(void) {
    scene(ROCK);
    m68k_write16(MAP_CELLS + 4*(HOME + 66), SLAB);
    assert(!words(0xf0fc, HOME, 0));
    assert(create(1, 0, HOME));
    for (int i = 0; i < 4; ++i) {
        unsigned cell = HOME + (i & 1) + 64 * (i >> 1);
        assert((m68k_read16(MAP_CELLS + 4*cell) & 511) == SLAB);
    }
    assert(!m68k_read16(COUNT));
    scene(ROCK);
    m68k_write16(MAP_CELLS + 4*(HOME - 1), WALL);
    assert(create(0, 0, HOME));
    assert((m68k_read16(MAP_CELLS + 4*HOME) & 511) == SLAB);
    scene(ROCK);
    assert(!create(0, 1, HOME));
    m68k_write16(OVERRIDE, 1);
    assert(create(1, 1, HOME));
    assert((m68k_read8(MAP_CELLS + 4*HOME + 2) & 7) == 1);
}

static void buildings(void) {
    const uint16_t powers[] = {18, 3, 6, 0xffff, 18};
    for (unsigned owner = 0; owner < 5; ++owner) {
        scene(SLAB);
        uint32_t house = HOUSE_BASE + owner*70;
        m68k_write16(house, owner);
        m68k_write16(house + OBJECT_FLAGS, 1);
        uint32_t b = create(2, owner, HOME);
        assert(b && m68k_read16(b + 0x52) == powers[owner]);
        assert(m68k_read32(house + 14) & 4);
        assert(m68k_read16(b + HIT_POINTS) == m68k_read16(b + 0x5e));
    }
    for (int n = 0; n <= 4; ++n) {
        scene(ROCK);
        for (int i = 0; i < n; ++i)
            m68k_write16(MAP_CELLS + 4*(HOME + (i & 1) + 64*(i >> 1)), SLAB);
        m68k_write16(MAP_CELLS + 4*(HOME - 1), SLAB);
        uint32_t b = create(9, 0, HOME);
        assert(b && m68k_read16(HOUSE_BASE + 30) == 1);
        unsigned max = m68k_read16(b + 0x5e);
        assert(m68k_read16(b + HIT_POINTS) == max - (max/2 * (4-n) + 2)/4);
        assert(!!(m68k_read8(b + OBJECT_FLAGS) & 4) == (n != 4));
    }
    scene(ROCK);
    m68k_write16(0xffc050, 7);
    m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
    for (int kind = 2; kind <= 18; ++kind) {
        uint32_t b = create(kind, 0, -1);
        assert(b && !m68k_read32(b + POSITION));
        assert(m68k_read8(b + 0x54) == (kind == 3));
        assert(m68k_read16(b + OBJECT_FLAGS) & 4);
    }
}

static void deploy_here(void) {
    for (unsigned i = 0; i <= 3; ++i) {
        scene(i ? ROCK : SAND);
        m68k_write8(self + HOUSE, 0);
        m68k_write16(0xffc050, 3 + i);
        occupy(HOME, 16, 2);
        if (i == 1) m68k_write32(0xffd4b4, 0);
        assert(run(0x45f86) == (i >= 2));
        if (i < 2) {
            assert(last_sound == 47 && !m68k_read16(COUNT));
            assert(m68k_read8(MAP_CELLS + 4*HOME + 3) == 2);
            continue;
        }
        uint32_t b = m68k_read32(LIST);
        assert(last_sound == 20 && m68k_read16(COUNT) == 1);
        assert(m68k_read8(b + 0x54) == (i == 3));
        assert(!(m68k_read8(b + OBJECT_FLAGS) & 4));
        assert(m68k_read16(b + HIT_POINTS) == m68k_read16(b + 0x5e));
        assert(m68k_read8(b + VISIBILITY) == 255);
    }
}

void construction_tests(void) {
    deploy();
    deploy_here();
    foundation();
    buildings();
    prepare();
    assert(!create(8, 0, HOME));
    scene(ROCK);
    assert(!words(0xe6cc, 0, 0));
    m68k_write32(SP + 4, building);
    m68k_write16(SP + 8, -1);
    assert(!run(0xe6cc));
    assert(!create(14, 0, HOME));
    assert(!create(5, 0, HOME));
    m68k_write16(MAP_CELLS + 4*(HOME - 64), WALL);
    assert(create(14, 0, HOME));
    assert(!m68k_read16(COUNT));
}
