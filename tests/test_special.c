/* Palace actions and sampling of map locations. */
#include "unit_fixture.h"

enum { POINT = 0x1ad6c, SEED = 0xffe016, BASE = 0xffdbdc, NODE = 0xffd720 };

static void map_points(void) {
    prepare();
    assert(!words(POINT, -1, 0) && !words(POINT, 8, 0));
    m68k_write32(SEED, 0x123456);
    uint16_t north = words(POINT, 0, 0);
    assert(north >> 6 == 1);
    m68k_write32(SEED, 0x123456);
    occupy(north, 0x10, 2);
    uint16_t retry = words(POINT, 0, 0);
    assert(retry != north && retry >> 6 == 1);
    assert((words(POINT, 1, 0) & 63) == 62);
    assert(((uint16_t)words(POINT, 2, 0) >> 6) == 62);
    assert((words(POINT, 3, 0) & 63) == 1);
    m68k_write16(0xffc238, 12*64 + 14);
    for (unsigned i = 0; i < 16; ++i) {
        unsigned tile = (uint16_t)words(POINT, 4, 0);
        assert((tile & 63) >= 1 && (tile & 63) <= 62 && tile >= 64 && tile < 63*64);
        tile = (uint16_t)words(POINT, 5, 0);
        assert((tile & 63) >= 14 && (tile & 63) <= 20 && tile >= 12*64 && tile < 17*64);
    }
    assert(!words(POINT, 6, 0));
    m68k_write32(BASE, NODE);
    assert(words(POINT, 7, 0));
    m68k_write16(0xffc068, 1);
    m68k_write32(building + POSITION, 0x02000200);
    assert(!words(POINT, 6, 0));
}

enum {
    ACTION_PC = 0x22cc4, LAUNCH = 0x2313a, MISSILE = 0xffc1a0, TARGET = 0xffc1a8,
    COUNTDOWN = 0xffc1a4, POOL = 0xffde58, UNITS = 0xffdcbc, BUILDINGS = 0xffd318,
    TIMER = 0x56, DURATION = 0x4e, GOAL = 24*64+24, SITE = 32*64+18
};

static void setup(unsigned owner) {
    prepare();
    init_sprites();
    run(0x20608);
    m68k_write32(POOL, m68k_read32(UNIT_TABLE));
    m68k_write32(0xffd4b4, building);
    m68k_write32(CURRENT_BUILDING, building);
    m68k_write32(HOUSE_BASE + 70*owner + 34, 0x20801280);
    m68k_write8(building + OBJECT_TYPE, 2);
    m68k_write8(building + HOUSE, owner);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write32(SP + 4, building);
    m68k_write32(SEED, 0x123456);
    m68k_write16(0xffc224, 111);
    m68k_write16(0xffc238, 32*64+20);
    m68k_write8(0xa01b21, 0);
}

static void missile(void) {
    setup(0);
    words(LAUNCH, GOAL, 0);
    assert(!m68k_read16(UNITS));
    m68k_write32(SP + 4, building);
    m68k_write32(POOL, 0);
    assert(!run(ACTION_PC) && !m68k_read16(0xffc148));

    setup(0);
    m68k_write16(HOUSE_BASE + OBJECT_FLAGS, 3);
    assert(run(ACTION_PC) == 1);
    assert(m68k_read32(MISSILE) && m68k_read16(COUNTDOWN) == 7);
    assert(m68k_read16(building + TIMER) == 400 && m68k_read16(building + DURATION) == 300);
    assert(m68k_read16(0xffc264) == 1 && m68k_read16(UNITS) == 1);
    words(LAUNCH, GOAL, 0);
    assert(!m68k_read32(MISSILE) && !m68k_read16(COUNTDOWN));
    assert(m68k_read16(0xffc264) == 4 && m68k_read16(UNITS) == 1);
    uint32_t projectile = m68k_read32(0xffdcc0);
    assert(m68k_read8(projectile + OBJECT_TYPE) == 18 && m68k_read16(projectile + HIT_POINTS) == 500);

    for (unsigned enemy = 0; enemy < 2; ++enemy) {
        setup(0);
        m68k_write16(PLAYER_HOUSE, 1);
        m68k_write16(BUILDINGS, 1 + enemy);
        m68k_write32(BUILDINGS + 4, building);
        uint32_t second = m68k_read32(BUILDING_TABLE + 4);
        m68k_write32(BUILDINGS + 8, second);
        m68k_write8(second + HOUSE, 1);
        m68k_write16(second + OBJECT_FLAGS, 1);
        m68k_write32(second + POSITION, 0x18801880);
        assert(run(ACTION_PC) == 1);
        assert(!m68k_read32(MISSILE) && m68k_read16(UNITS) == enemy);
    }
}

static void reinforcement(void) {
    for (int target = 0; target < 4; ++target) {
        setup(1);
        for (unsigned i = 0; i < 4096; i++) m68k_write16(MAP_CELLS + 4*i, 127);
        m68k_write8(0xffbe5f, 2);
        if (target == 3) m68k_write32(POOL, 0);
        if (target) m68k_write16(TARGET, GOAL);
        if (target == 1) occupy(GOAL, 0x10, 2);
        if (target == 2) occupy(GOAL, 0x20, 1);
        assert(run(ACTION_PC) == 1);
        assert(m68k_read16(building + TIMER) == 50 && m68k_read16(building + DURATION) == 180);
        assert(!m68k_read16(0xffc148));
        unsigned count = m68k_read16(UNITS);
        assert(target == 3 ? !count : count > 0 && count <= 4);
        for (unsigned i = 0; i < count; ++i) {
            uint32_t unit = m68k_read32(0xffdcc0 + 4*i);
            unsigned kind = m68k_read8(unit + OBJECT_TYPE);
            assert((kind == 3 || kind == 5) && m68k_read8(unit + HOUSE) == 3);
            assert(m68k_read16(unit + HIT_POINTS) == 2*m68k_read16(m68k_read32(UNIT_TYPES + 4*kind) + 16));
        }
    }
}

static void saboteur(void) {
    setup(2);
    m68k_write32(POOL, 0);
    assert(!run(ACTION_PC));
    setup(2);
    m68k_write16(TARGET, GOAL);
    for (int i = -2; i < 5; ++i)
        for (int j = -2; j < 5; ++j) m68k_write16(MAP_CELLS + 4*(SITE + 64*i + j), 34);
    assert(!run(ACTION_PC));
    assert(m68k_read16(building + TIMER) == 1);
    unsigned id = m68k_read8(building + LINKED_UNIT);
    assert(id < 102);
    for (int i = -2; i < 5; ++i)
        for (int j = -2; j < 5; ++j) m68k_write16(MAP_CELLS + 4*(SITE + 64*i + j), 127);
    assert(run(ACTION_PC) == 1);
    assert(m68k_read16(building + TIMER) == 125 && m68k_read16(building + DURATION) == 240);
    assert(m68k_read8(building + LINKED_UNIT) == 255 && m68k_read16(UNITS) == 1);
    uint32_t agent = m68k_read32(UNIT_TABLE + id*4);
    assert(m68k_read8(agent + OBJECT_TYPE) == 6 && m68k_read8(agent + ACTION) == 9);
}

/* Active houses always have bit zero set. Every campaign house maps to
 * 1..3 in the ROM, and BSET at $22F20 forces a nonzero result. Exercise
 * the otherwise dormant exits without modifying the cartridge tables. */
static void alternate_paths(void) {
    setup(1);
    CPU.a[7] = SP;
    CPU.a[2] = INFO;
    assert(unit_test_step(0x22cf2) == 0x22cfc);
    assert(unit_test_step(0x22cfc) == 0x23132 && !CPU.d[0]);
    CPU.d[0] = 4;
    assert(unit_test_step(0x22d28) == 0x22d30);
    assert(unit_test_step(0x22d30) == 0x23120);
    assert(unit_test_step(0x23120) == 0x23132 && !CPU.d[0]);

    CPU.a[2] = self;
    m68k_write8(self + OBJECT_TYPE, 3);
    m68k_write16(self + OBJECT_FLAGS2, 1);
    m68k_write16(TARGET, GOAL);
    uint32_t pc = 0x22fa4;
    for (unsigned i = 0; pc != 0x22ff6; ++i) {
        assert(i < 20000);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP && m68k_read16(self + MOVE_TARGET) == tile_ref(GOAL));
}

void special_tests(void) {
    map_points();
    missile();
    reinforcement();
    saboteur();
    alternate_paths();
}
