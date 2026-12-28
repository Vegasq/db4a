/* Placement preview, site validation and mode changes. */
#include "unit_fixture.h"

enum {
    HOME = 17 * 64 + 10, FOCUS = 0xffc248, SAVED = 0xffc188,
    MODE = 0xffc264, MASK = 0xffc258, ENABLE = 0xffc59b,
    ROCK = 124, SLAB = 126, SAND = 127, WALL = 34
};

static void ground(unsigned tile, unsigned index, unsigned house) {
    m68k_write16(MAP_CELLS + 4*tile, index);
    occupy(tile, house, 0);
}

static void fill(unsigned index) {
    prepare();
    for (int y = -2; y <= 4; ++y)
        for (int x = -2; x <= 4; ++x)
            ground(HOME + 64*y + x, index, 0);
}

static int16_t site(unsigned tile, unsigned type) {
    return words(0xf0fc, tile, type);
}

static void foundation(void) {
    fill(ROCK);
    assert(site(0, 0) == 0 && m68k_read16(MASK) == 15);
    assert(site(0, 1) == 0 && m68k_read16(MASK) == 15);
    assert(site(HOME, 8) == -4 && m68k_read16(MASK) == 0xffff);
    assert(site(HOME, 0) == 0 && site(HOME, 1) == 0);
    assert(site(HOME, 5) == 0);
    ground(HOME - 64, WALL, 0);
    assert(site(HOME, 0) == 1);
    assert(site(HOME, 5) == -4);
    assert(site(HOME, 1) == 1 && !m68k_read16(MASK));
    ground(HOME - 64, WALL, 1);
    assert(site(HOME, 5) == 0);
    ground(HOME, SLAB, 0);
    assert(site(HOME, 5) == -3);
    ground(HOME, SLAB, 1);
    assert(site(HOME, 5) == 0);
    fill(SLAB);
    assert(site(HOME, 5) == 1 && !site(HOME, 0));
    assert(!site(HOME, 1) && m68k_read16(MASK) == 15);
    ground(HOME, ROCK, 0);
    assert(site(HOME, 1) == -3 && m68k_read16(MASK) == 14);
    occupy(HOME, 16, 2);
    assert(!site(HOME, 5) && !site(HOME, 1));

    fill(SAND);
    assert(!site(HOME, 1) && !site(HOME, 0) && !site(HOME, 8));
    m68k_write16(0xffc148, 1);
    assert(site(HOME, 0) == 1 && site(HOME, 8) == -4);
    ground(HOME, WALL, 0);
    ground(HOME + 1, 50, 0);
    assert(site(HOME, 5) == -2);

    fill(ROCK);
    ground(HOME, 208, 0);
    ground(HOME + 1, 127, 0);
    ground(HOME + 64, 50, 0);
    occupy(HOME + 64, 32, 1);
    assert(site(HOME, 1) == -3 && m68k_read16(MASK) == 7);
    ground(HOME + 64, ROCK, 0);
    occupy(HOME + 64, 32, 1);
    ground(HOME + 66, SLAB, 0);
    assert(site(HOME, 1) == -2 && m68k_read16(MASK) == 7);
    ground(HOME + 66, SAND, 0);
    occupy(HOME - 64, 32, 1);
    assert(!site(HOME, 1));
    occupy(HOME + 66, 32, 1);
    assert(site(HOME, 1) == -2);
    ground(HOME, ROCK, 0);
    ground(HOME + 1, ROCK, 0);
    occupy(HOME + 64, 0, 0);
    assert(site(HOME, 5) == -4);
    m68k_write8(building + HOUSE, 2);
    assert(!site(HOME, 5));
}

static void mode(unsigned id) {
    assert(!words(0x203dc, id, 0));
    assert(m68k_read16(MODE) == m68k_read16(0xffc268));
}

static void selection(void) {
    fill(ROCK);
    m68k_write16(0xffc224, 111);
    assert(!words(0x203b4, 1, 0) && m68k_read8(ENABLE + 1) == 255);
    assert(words(0x203b4, 0, 0) == 255 && !m68k_read8(ENABLE + 1));
    words(0x11e78, HOME, 0);
    assert(m68k_read16(FOCUS) == HOME);
    mode(3);
    assert(m68k_read16(MODE) == 4 && m68k_read8(ENABLE + 2));
    mode(4);
    mode(1);
    assert(m68k_read16(SAVED) == HOME);
    words(0x11e78, 65, 0);
    assert(m68k_read16(FOCUS) == HOME);
    m68k_write16(0xffc170, 8);
    mode(2);
    assert(m68k_read16(0xffc180) == 0xfffc);
    m68k_write32(SELECTED_UNIT, self);
    mode(3);
    assert(m68k_read32(SELECTED_UNIT) == self);
    mode(1);
    assert(m68k_read32(SELECTED_UNIT) == self);
    mode(2);
    assert(!m68k_read32(SELECTED_UNIT));
    mode(0);
    assert(!m68k_read8(ENABLE + 2));
    m68k_write32(SELECTED_UNIT, self);
    mode(4);
    assert(!m68k_read32(SELECTED_UNIT));
    occupy(HOME, 32, 1);
    words(0x11e78, HOME, 0);
    assert(m68k_read16(FOCUS) == 32*64 + 18);
    occupy(HOME, 16, 2);
    words(0x11e78, HOME, 0);
    assert(m68k_read16(FOCUS) == HOME);
    m68k_write16(MAP_CELLS + 4*HOME, 111 << 9);
    occupy(HOME, 32, 1);
    words(0x11e78, HOME, 0);
    assert(m68k_read16(FOCUS) == HOME);
}

static uint32_t allocate(unsigned id, unsigned type) {
    words(0xb906, id, type);
    return CPU.a[0];
}

static void pool(void) {
    enum { COUNT = 0xffd318, LIST = 0xffd31c, BASE = 0xffd4b4 };
    prepare();
    assert(!allocate(1, 3));
    m68k_write32(BASE, building);
    assert(!allocate(0, 4));
    assert(allocate(0xffff, 10) == m68k_read32(BUILDING_TABLE + 4));
    unsigned types[] = {0, 1, 14, 15, 16};
    unsigned ids[] = {72, 71, 70, 2, 3};
    for (int i = 0; i < 5; ++i) {
        uint32_t record = m68k_read32(BUILDING_TABLE + 4*ids[i]);
        m68k_write16(record + 96, 0xcdef);
        m68k_write16(record + 98, 0x1234);
        assert(allocate(i < 3 ? 0 : ids[i], types[i]) == record);
        assert(m68k_read16(record) == ids[i] && m68k_read8(record + OBJECT_TYPE) == types[i]);
        assert(m68k_read16(record + OBJECT_FLAGS) == 3 && m68k_read8(record + LINKED_UNIT) == 255);
        assert(m68k_read8(record + 15) == (i < 3 ? 255 : 127));
        assert(!m68k_read16(record + 96) && m68k_read16(record + 98) == 0x1234);
        assert(m68k_read32(LIST + 4*(i+1)) == record);
    }
    for (unsigned i = 0; i < 70; ++i)
        m68k_write16(m68k_read32(BUILDING_TABLE + 4*i) + OBJECT_FLAGS, 1);
    assert(!allocate(0xffff, 10) && m68k_read16(COUNT) == 6);
    prepare();
    words(0x1086c, 0, 0);
    m68k_write8(building + OBJECT_TYPE, 8);
    m68k_write8(building + HOUSE, 1);
    m68k_write32(SP + 4, building);
    run(0x1086c);
    assert(!(m68k_read8(MAP_CELLS + 4*(32*64 + 18) + 2) & 8));
    m68k_write8(building + HOUSE, 0);
    run(0x1086c);
    assert(m68k_read8(MAP_CELLS + 4*(32*64 + 18) + 2) & 8);
}

static unsigned initial_level(unsigned type, unsigned house, unsigned stage) {
    switch (type) {
    case 3: return stage >= 2;
    case 4: return stage < 3 || stage > 8 ? 0 : stage < 5 ? stage-2 : 3;
    case 5: return stage >= 6 && house != 0;
    case 7: return (house == 0 && stage >= 3) || (house == 2 && stage >= 5);
    case 8: return stage >= 5;
    case 10: return stage != 0;
    default: return 0;
    }
}

static void upgrade(void) {
    enum { SCENARIO = 0xffc050, PRODUCTION_HOUSE = 0x4c, LEVEL = 0x54 };
    prepare();
    assert(!words(0x10ba2, 0, 0));
    m68k_write32(SP + 4, building);
    for (int type = 2; type <= 11; ++type) {
        m68k_write8(building + OBJECT_TYPE, type);
        for (int house = 0; house < 3; ++house) {
            m68k_write16(building + PRODUCTION_HOUSE, house);
            for (int stage = 0; stage <= 9; ++stage) {
                m68k_write16(SCENARIO, stage);
                m68k_write8(building + LEVEL, 0);
                run(0x10a98);
                assert(m68k_read8(building + LEVEL) == initial_level(type, house, stage));
                for (int level = 0; level < 3; ++level) {
                    m68k_write8(building + LEVEL, level);
                    uint32_t result = run(0x10ba2);
                    assert(result <= 1);
                    if (type == 5 && !house) assert(!result);
                    if (type == 4 && house == 2 && stage >= 5) assert(result == (stage == 5));
                    if (type == 7 && !house && !level) assert(result == (stage >= 3));
                    if (type == 8) assert(!result);
                    if (type == 10 && house == 1 && level == 1) assert(!result);
                }
            }
        }
    }
    m68k_write16(SCENARIO, 7);
    m68k_write8(building + OBJECT_TYPE, 8);
    m68k_write8(building + LEVEL, 0);
    m68k_write32(HOUSE_BASE + 140 + 14, 0x40200);
    assert(run(0x10ba2) == 1);
    /* The initial house-2 exception normally exits before this
     * second check. Resume it with a changed production house. */
    CPU.a[2] = building;
    m68k_write8(building + OBJECT_TYPE, 4);
    assert(unit_test_step(0x10c98) == 0x10ca0);
    assert(unit_test_step(0x10ca0) == 0x10caa);
    assert(unit_test_step(0x10caa) == 0x10cd6 && !CPU.d[0]);
}

static void layout(void) {
    enum { CHECK = 0xf4be };
    fill(ROCK);
    assert(!words(CHECK, 0, 0));
    assert(words(CHECK, HOME, 0) == 1);
    assert((int16_t)words(CHECK, HOME, 5) == -4);
    assert(!site(HOME, 5));
    fill(SLAB);
    assert(words(CHECK, HOME, 5) == 1);
    fill(SAND);
    assert(!words(CHECK, HOME, 0) && !words(CHECK, HOME, 5));
    m68k_write16(0xffc148, 1);
    assert(words(CHECK, HOME, 0) == 1 && (int16_t)words(CHECK, HOME, 5) == -4);
    CPU.d[6] = 12;
    assert(unit_test_step(0xf572) == 0xf578);
    assert(unit_test_step(0xf578) == 0xf594);
}

static void wall(void) {
    static const int delta[] = {-64, 1, 64, -1};
    static const uint8_t connection[] = {0, 3, 1, 2, 3, 3, 4, 5, 1, 6, 1, 7, 8, 9, 10, 11};
    fill(SAND);
    m68k_write16(0xffc234, 33);
    for (unsigned mask = 0; mask < 16; ++mask) {
        ground(HOME, (18 << 9) | 45, 0);
        for (int i = 0; i < 4; ++i)
            ground(HOME + delta[i], mask & (1 << i) ? WALL : SAND, 0);
        words(0xedae, HOME, 0);
        assert(m68k_read16(MAP_CELLS + HOME*4) == ((18 << 9) | (34 + connection[mask])));
        assert(!words(0xedae, HOME, 0));
    }
    assert(m68k_read16(0xffd5b0) && m68k_read8(0xffd5b4 + 136) == 14);
    ground(HOME, 33, 0);
    assert(!words(0xedae, HOME, 1));
    assert(m68k_read16(MAP_CELLS + HOME*4) == 33);
    assert(m68k_read16(MAP_CELLS + (HOME - 64)*4) == 37);
}

static void cancel(void) {
    prepare();
    assert(!words(0x103a6, 0, 0));
    for (int i = 0; i < 3; ++i) {
        prepare();
        m68k_write16(building + OBJECT_FLAGS2, 2);
        m68k_write8(building + OBJECT_TYPE, i ? 8 : 3);
        m68k_write8(building + LINKED_UNIT, i == 2 ? 255 : 2);
        uint32_t product = i ? m68k_read32(BUILDING_TABLE + 8) : other;
        m68k_write16(product + OBJECT_FLAGS, 5);
        m68k_write8(building + 0x55, 50);
        m68k_write16(building + 0x5a, 0xff10);
        m68k_write32(HOUSE_BASE + HOUSE_CREDITS, 0xff00);
        m68k_write32(SP + 4, building);
        run(0x103a6);
        assert(!m68k_read16(building + 0x5a) && !m68k_read8(building + 0x55));
        assert(m68k_read8(building + LINKED_UNIT) == 255 && !m68k_read16(building + OBJECT_FLAGS2));
        assert(m68k_read16(product + OBJECT_FLAGS) == (i == 2 ? 5 : 0));
        assert(m68k_read32(HOUSE_BASE + HOUSE_CREDITS) == 0x1fe10);
        assert(m68k_read16(building + 0x52) == (i != 0));
        run(0x103a6);
        assert(m68k_read32(HOUSE_BASE + HOUSE_CREDITS) == 0x1fe10);
    }
}

static void next_product(void) {
    static const struct { unsigned type, house, level, outpost, expect; } cases[] = {
        {2,0,0,0,0}, {11,0,0,0,0}, {3,0,0,0,15}, {3,0,1,0,16},
        {4,0,0,0,16}, {4,0,0,1,17}, {4,0,1,1,7}, {4,2,1,1,10}, {4,0,2,1,10},
        {5,0,0,0,0}, {5,2,0,0,1}, {7,0,0,0,3},
        {10,0,1,0,2}, {10,2,0,0,2}, {10,2,1,0,5}
    };
    prepare();
    m68k_write32(SP + 4, building);
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        unsigned house = cases[i].house;
        m68k_write8(building + OBJECT_TYPE, cases[i].type);
        m68k_write8(building + HOUSE, house);
        m68k_write16(building + 0x4c, house);
        m68k_write8(building + 0x54, cases[i].level);
        m68k_write32(HOUSE_BASE + 70*house + 14, cases[i].outpost << 18);
        assert((uint16_t)run(0x10d9e) == cases[i].expect);
    }
}

void site_tests(void) {
    foundation();
    selection();
    pool();
    upgrade();
    layout();
    wall();
    cancel();
    next_product();
}
