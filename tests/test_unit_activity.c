/* Script activity using the real RNG and terrain table. */
#include "unit_fixture.h"

enum {
    SEED = 0xffe016, AMOUNT_QUERY = 0x457c2, HARVEST = 0x45a9c, IDLE = 0x45cd8,
    HOME = 17 * 64 + 10, CELL = MAP_CELLS + 4 * HOME
};

static void cargo_tests(void) {
    prepare();
    m68k_write8(self + AMOUNT, 98);
    m68k_write8(self + LINKED_UNIT, 0xff);
    assert(callback(AMOUNT_QUERY, 0) == 98);
    m68k_write8(self + LINKED_UNIT, 2);
    m68k_write8(other + AMOUNT, -3);
    assert(callback(AMOUNT_QUERY, 0) == 0xfffd);
    assert(CPU.a[0] == other);
}

static void harvest_tests(void) {
    prepare();
    m68k_write16(CELL, 64);
    assert((uint16_t)words(0x57e6, HOME, 0) == 8);
    assert(callback(HARVEST, 0) == 0);
    m68k_write8(self + OBJECT_TYPE, HARVESTER);
    m68k_write8(self + AMOUNT, 100);
    assert(callback(HARVEST, 0) == 0);
    m68k_write8(self + AMOUNT, 99);
    m68k_write16(CELL, (33 << 9) | 64);
    assert((uint16_t)words(0x57e6, HOME, 0) == 13);
    assert(callback(HARVEST, 0) == 0);
    assert(m68k_read32(SEED) == 0 && m68k_read8(self + AMOUNT) == 99);

    m68k_write16(CELL, 68);
    m68k_write16(self + OBJECT_FLAGS2, 0x4ff);
    m68k_write32(SEED, 2);
    assert(callback(HARVEST, 0) == 1 && m68k_read16(self + OBJECT_FLAGS2) == 0x4ff);
    m68k_write32(SEED, 0);
    assert(callback(HARVEST, 0) == 0 && m68k_read16(self + OBJECT_FLAGS2) == 0xff);
    assert(m68k_read8(self + AMOUNT) == 99);

    /* Draws 2 and 129 hold the amount. Draws 1 and 0 fill the load
     * and invoke the map service with (home, -1). */
    m68k_write32(SEED, 4);
    assert(callback(HARVEST, 0) == 1 && m68k_read8(self + AMOUNT) == 99);
    /* Carrying a load and marked for refresh by $019B48. */
    assert(m68k_read16(self + OBJECT_FLAGS) == 0x1103);
    m68k_write16(CELL, 64);
    m68k_write32(SEED, 3);
    assert(callback(HARVEST, 0) == 0 && m68k_read8(self + AMOUNT) == 100);

    /* The entry guard makes the post-refresh clamp unreachable
     * without an intervening write. Resume with an overfull load. */
    CPU.a[2] = self;
    CPU.a[7] = SP - 6;
    m68k_write8(self + AMOUNT, 101);
    assert(unit_test_step(0x45b34) == 0x45b3e);
    assert(unit_test_step(0x45b3e) == 0x45b44 && m68k_read8(self + AMOUNT) == 100);
}

static void idle_tests(void) {
    static const struct {
        uint8_t movement, seed, body, turret, field;
    } cases[] = {
        {0, 16, 0, 0, 0}, {0, 18, 0, 0, 4}, {0, 20, 0, 0, 5},
        {0, 0, 0, 224, 0}, {1, 4, 64, 0, 0}, {3, 2, 0, 160, 0},
        {1, 6, 0, 0, 0}, {2, 2, 0, 0, 0}, {4, 4, 0, 0, 0}
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        prepare();
        m68k_write16(INFO + MOVEMENT_CLASS, cases[i].movement);
        m68k_write32(SEED, cases[i].seed);
        assert(callback(IDLE, 0) == 0);
        assert(m68k_read8(self + BODY_GOAL) == cases[i].body);
        assert(m68k_read8(self + TURRET_GOAL) == cases[i].turret);
        assert(m68k_read8(self + 0x73) == cases[i].field);
    }
}

static uint32_t object_arg(uint32_t pc, uint32_t object, uint16_t arg) {
    m68k_write32(SP + 4, object);
    m68k_write16(SP + 8, arg);
    return run(pc);
}

static uint32_t entry(uint32_t unit, uint32_t target) {
    m68k_write32(SP + 4, unit);
    m68k_write32(SP + 8, target);
    return run(0x556a);
}

static void destination_tests(void) {
    enum { SET = 0x44d7e, ASSIGN = 0x47d18, OTHER = UNIT_TAG | 2 };
    prepare();
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write16(self + MOVE_TARGET, OTHER);
    m68k_write8(self + ROUTE, 3);
    assert(callback(SET, OTHER) == 0 && m68k_read8(self + ROUTE) == 3);
    assert(callback(SET, 0) == 0 && m68k_read16(self + MOVE_TARGET) == 0);
    m68k_write16(self + MOVE_TARGET, OTHER);
    assert(callback(SET, UNIT_TAG | 102) == 0 && m68k_read16(self + MOVE_TARGET) == 0);
    assert(!object_arg(ASSIGN, 0, OTHER) && !(uint16_t)object_arg(ASSIGN, self, 0));
    assert(m68k_read8(self + ROUTE) == 3);

    uint16_t ref = tile_ref(HOME);
    for (int i = 0; i < 4; ++i) {
        static const uint8_t kind[] = {0, 0x10, 0x30, 0x20};
        static const uint8_t index[] = {0, 2, 3, 1};
        const uint16_t expected[] = {ref, ref, OTHER, BUILDING_TAG};
        m68k_write16(self + MOVE_TARGET, 0);
        m68k_write8(self + ROUTE, 3);
        occupy(HOME, kind[i], index[i]);
        assert(!callback(SET, ref));
        assert(m68k_read16(self + MOVE_TARGET) == expected[i]);
        assert(m68k_read8(self + ROUTE) == 0xff && !m68k_read16(self + OBJECT_LINK));
    }

    /* Harvester takes the raw tile even when a building is present.
     * A direct building reference must wait until the link is free. */
    m68k_write8(self + OBJECT_TYPE, HARVESTER);
    assert(!callback(SET, ref) && m68k_read16(self + MOVE_TARGET) == ref);
    m68k_write8(building + OBJECT_TYPE, 12);
    m68k_write8(building + HOUSE, 2);
    m68k_write8(building + LINKED_UNIT, 0xff);
    m68k_write16(building + OBJECT_LINK, OTHER);
    assert(!callback(SET, BUILDING_TAG) && m68k_read16(self + MOVE_TARGET) == ref);
    m68k_write16(building + OBJECT_LINK, 0);
    assert(!callback(SET, BUILDING_TAG));
    assert(m68k_read16(self + MOVE_TARGET) == BUILDING_TAG);
    assert(m68k_read16(self + OBJECT_LINK) == BUILDING_TAG);
    assert(m68k_read16(building + OBJECT_LINK) == (UNIT_TAG | 1));
    assert(m68k_read16(building + BUILDING_STATE) == 1);
    assert(entry(self, building) == 2);
    object_arg(0x23e04, self, 0);
    assert(!m68k_read16(self + OBJECT_LINK) && !m68k_read16(building + OBJECT_LINK));
    assert(!m68k_read16(building + BUILDING_STATE));
    assert(entry(self, building) == 1);
    m68k_write8(building + LINKED_UNIT, 2);
    assert(entry(self, building) == 0);
    m68k_write8(self + OBJECT_TYPE, 2);
    assert(entry(self, building) == 0);
    m68k_write8(building + HOUSE, 1);
    assert(entry(self, building) == 2);
    m68k_write16(self + MOVE_TARGET, 0);
    assert(entry(self, building) == 1);
    m68k_write8(building + OBJECT_TYPE, 0);
    assert(entry(self, building) == 0);
    m68k_write8(self + OBJECT_TYPE, 6);
    m68k_write16(self + MOVE_TARGET, BUILDING_TAG);
    assert(entry(self, building) == 2);
    m68k_write8(self + OBJECT_TYPE, 0);
    m68k_write8(self + 0x5f, 1);
    assert(!entry(self, building) && !entry(0, building) && !entry(self, 0));
    m68k_write16(self + MOVE_TARGET, 0);
    assert(!callback(SET, BUILDING_TAG) && m68k_read16(self + OBJECT_LINK) == BUILDING_TAG);
}

static void link_tests(void) {
    enum { PAIR = 0x23ccc, UNLINK = 0x23e04, FIRST = UNIT_TAG | 1, SECOND = UNIT_TAG | 2 };
    prepare();
    const uint32_t null_cases[] = {0x23d70, 0x23dd0, 0x23df2, UNLINK, 0x23e9e, 0x48eb4, 0xfa0e};
    for (unsigned i = 0; i < sizeof null_cases / sizeof *null_cases; i++)
        assert(!object_arg(null_cases[i], 0, 0));
    assert(!words(PAIR, 0, SECOND));
    assert(!words(PAIR, FIRST, 0));
    assert(!words(PAIR, tile_ref(HOME), SECOND));
    assert(!words(PAIR, FIRST, tile_ref(HOME)));
    m68k_write16(self + OBJECT_FLAGS2, 1);
    m68k_write16(other + OBJECT_FLAGS2, 1);
    assert(words(PAIR, FIRST, SECOND) == 1);
    assert(m68k_read16(self + OBJECT_LINK) == SECOND);
    assert(m68k_read16(other + OBJECT_LINK) == FIRST);
    m68k_write16(other + MOVE_TARGET, FIRST);
    assert(!object_arg(UNLINK, self, 0));
    assert(m68k_read16(other + MOVE_TARGET) == FIRST && !m68k_read16(other + OBJECT_LINK));
    m68k_write16(other + MOVE_TARGET, 0);
    m68k_write16(self + OBJECT_LINK, SECOND);
    assert(!object_arg(UNLINK, self, 0) && !m68k_read16(other + MOVE_TARGET));
    m68k_write16(self + OBJECT_LINK, tile_ref(HOME));
    assert(!object_arg(UNLINK, self, 0) && !m68k_read16(self + OBJECT_LINK));

    /* Matching nonzero links survive even if both point to a third object. */
    m68k_write16(self + OBJECT_LINK, BUILDING_TAG);
    m68k_write16(other + OBJECT_LINK, BUILDING_TAG);
    assert(words(PAIR, FIRST, SECOND) == 1);
    assert(m68k_read16(self + OBJECT_LINK) == BUILDING_TAG);
    m68k_write8(building + OBJECT_TYPE, 12);
    m68k_write8(building + LINKED_UNIT, 2);
    assert(object_arg(0x23d70, building, FIRST) == 1 && CPU.a[0] == other);
    assert(!m68k_read16(building + BUILDING_STATE));
    assert(!object_arg(UNLINK, self, 0) && !m68k_read16(building + OBJECT_LINK));
}

static void unit_iterator_tests(void) {
    enum { CURSOR = 0xffdcb4, COUNT = 0xffdcbc, LIST = 0xffdcc0, PRIVATE = 0xff7300 };
    prepare();
    assert(callback(0x11212, 0xffff) == 0);
    m68k_write16(COUNT, 3);
    uint32_t third = m68k_read32(UNIT_TABLE + 12);
    m68k_write32(LIST, self);
    m68k_write32(LIST + 4, other);
    m68k_write32(LIST + 8, third);
    m68k_write8(third + HOUSE, 2);
    m68k_write8(third + OBJECT_TYPE, 3);
    assert(callback(0x11212, 0xffff) == 2);
    assert(callback(0x11212, 3) == 1);
    assert(callback(0x11212, 1) == 0);
    m68k_write16(third + OBJECT_FLAGS, 7);
    assert(callback(0x11212, 3) == 0);
    m68k_write16(0xffc148, 1);
    assert(callback(0x11212, 3) == 1);
    assert(m68k_read16(CURSOR + 4) == 3);

    /* Explicit iterator with wildcard filters. The default cursor
     * stays at the end, including after another call to next. */
    m68k_write16(SP + 10, 0xffff);
    object_arg(0x4321c, PRIVATE, 0xffff);
    assert(CPU.a[0] == self && m68k_read16(CURSOR + 4) == 3);
    object_arg(0x43246, PRIVATE, 0);
    assert(CPU.a[0] == other && m68k_read16(PRIVATE + 4) == 1);
    object_arg(0x43246, 0, 0);
    assert(!CPU.a[0] && m68k_read16(CURSOR + 4) == 3);
}

void activity_tests(void) {
    unit_iterator_tests();
    destination_tests();
    link_tests();
    cargo_tests();
    harvest_tests();
    idle_tests();
}
