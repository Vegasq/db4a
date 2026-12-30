#include "unit_fixture.h"

enum { AT = 17*64 + 10, GOAL = 20*64 + 14, MODE = 0xffc264, TILE = 0xffc244,
       FOCUS = 0xffc248, SAVED = 0xffc188, RECIPIENT = 0xffc18c, ORDER = 0xffc190,
       QUEUED = 0xffc174, PRODUCT = 0xffc170, ACTIVE = 0xffc578, OVERRIDE = 0xffc148 };

static void cell(unsigned tile, unsigned ground) {
    m68k_write16(MAP_CELLS + 4*tile, ground);
}

static void scene(unsigned mode) {
    prepare();
    init_sprites();
    run(0xb064);
    run(0x20608);
    m68k_write16(0xffbea2, 64);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write32(0xffd4b4, building);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffc224, 111);
    m68k_write16(0xffc230, 126);
    m68k_write16(0xffc234, 33);
    m68k_write16(MODE, mode);
    m68k_write16(TILE, GOAL);
    m68k_write16(FOCUS, AT);
    m68k_write16(SAVED, AT + 6);
    for (int y = -1; y < 4; ++y)
        for (int x = -1; x < 4; ++x) cell(AT + 64*y + x, 126);
}

/* Supply the decision normally returned by the interface at $27B4C.
 * The real target, placement and delivery code runs after that call. */
static void decide(unsigned yes) {
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    assert(unit_test_step(0xe260) == 0x27b4c && m68k_read32(CPU.a[7]) == 0xe26c);
    CPU.a[7] += 4;
    CPU.d[0] = yes;
    uint32_t pc = 0xe26c;
    for (unsigned i = 0; pc != BACK; ++i) {
        assert(i < 200000);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP + 4 && CPU.d[0] == 1);
}

static void neighbours(void) {
    scene(1);
    assert((uint16_t)words(0x48d24, AT, 0) == AT);
    occupy(AT + 63, 16, 3);
    assert((uint16_t)words(0x48d24, AT, 0) == GOAL);
    occupy(AT + 1, 16, 2);
    assert((uint16_t)words(0x48d24, AT, 0) == AT);
    occupy(AT + 1, 0, 0);
    occupy(AT, 32, 1);
    assert((uint16_t)words(0x48d24, AT, 0) == AT);
    occupy(AT, 0, 0);
    cell(AT, 208);
    assert((uint16_t)words(0x48d24, AT, 0) == AT);
    cell(AT, 64);
    m68k_write16(MODE, 2);
    assert((uint16_t)words(0x48d24, AT, 0) == AT);
    assert((uint16_t)words(0x27394, AT, 0) == AT);
    cell(AT + 64, 68);
    assert((uint16_t)words(0x27394, AT, 0) == AT + 64);
    cell(AT - 65, 68);
    assert((uint16_t)words(0x27394, AT, 0) == AT - 65);
    assert((uint16_t)words(0x27394, 65, 0) == 65);
}

static void target_orders(void) {
    for (unsigned action = 0; action <= 6; ++action) {
        scene(1);
        m68k_write32(RECIPIENT, self);
        m68k_write32(SELECTED_UNIT, self);
        m68k_write16(ORDER, action);
        m68k_write8(self + OBJECT_TYPE, 7);
        m68k_write16(0xffbf74, AT + 5);
        cell(AT + 5, action == 2 ? 34 : 127);
        decide(1);
        assert(!m68k_read32(RECIPIENT) && !m68k_read32(SELECTED_UNIT));
        assert(m68k_read16(ORDER) == 65535 && !m68k_read16(0xffbf74));
        assert(m68k_read16(MODE) == 3 && m68k_read8(self + ROUTE) == 255);
        if (action == 1 || action == 5) assert(m68k_read16(self + MOVE_TARGET) == tile_ref(AT + 5));
        if (action == 6) assert(!m68k_read16(self + ATTACK_TARGET));
    }
    const struct {
        unsigned kind, target, building_type;
        bool locked;
    } cases[] = {
        {6, BUILDING_TAG, 13, false}, {7, BUILDING_TAG, 13, true},
        {16, BUILDING_TAG, 12, true}, {16, BUILDING_TAG, 13, true},
        {16, BUILDING_TAG, 4, false}, {17, BUILDING_TAG, 12, false},
        {18, BUILDING_TAG, 13, false},
        {13, 0, 13, false}, {16, 0, 12, false},
        {13, UNIT_TAG | 1, 13, false}, {16, tile_ref(AT), 12, false}
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        scene(1);
        m68k_write32(RECIPIENT, self);
        m68k_write16(ORDER, 5);
        m68k_write8(self + OBJECT_TYPE, cases[i].kind);
        m68k_write8(self + ACTION, 10);
        m68k_write16(self + OBJECT_LINK, UNIT_TAG | 2);
        m68k_write16(other + ATTACK_TARGET, cases[i].target);
        m68k_write8(building + OBJECT_TYPE, cases[i].building_type);
        decide(1);
        assert(m68k_read16(self + MOVE_TARGET) == (cases[i].locked ? 0 : tile_ref(GOAL)));
    }
    scene(1);
    m68k_write32(SP + 4, building);
    m68k_write32(CURRENT_BUILDING, building);
    m68k_write8(building + OBJECT_TYPE, 2);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write16(HOUSE_BASE + OBJECT_FLAGS, 3);
    assert(run(0x22cc4) && m68k_read32(0xffc1a0));
    decide(1);
    assert(!m68k_read32(0xffc1a0) && m68k_read16(MODE) == 4);
}

static void placement(void) {
    for (unsigned i = 0; i < 6; ++i) {
        unsigned type = i == 0 ? 2 : i < 4 ? 12 : 9;
        scene(2);
        m68k_write16(SP + 8, 0);
        m68k_write16(SP + 10, -1);
        words(0xe580, -1, type);
        uint32_t b = CPU.a[0];
        assert(b);
        m68k_write32(QUEUED, b);
        m68k_write16(PRODUCT, type);
        if (i == 2) m68k_write16(OVERRIDE, 1);
        if (i == 3) m68k_write32(0xffde58, 0);
        if (i == 4) {
            m68k_write32(ACTIVE, self);
            m68k_write16(self + OBJECT_FLAGS2, 0xffff);
            occupy(AT + 6, 32, 2);
            uint32_t yard = m68k_read32(BUILDING_TABLE + 4);
            m68k_write8(yard + OBJECT_TYPE, 8);
            m68k_write16(yard + 0x52, 31);
        }
        if (i == 5) m68k_write16(FOCUS, -1);
        decide(1);
        if (i == 5) {
            assert(m68k_read32(QUEUED) == b && m68k_read16(MODE) == 2);
            continue;
        }
        assert(!m68k_read32(QUEUED) && m68k_read16(MODE) == 4);
        assert(m68k_read16(PRODUCT) == 65535 && m68k_read16(OVERRIDE) == (i == 2));
        if (!i) assert(m68k_read32(HOUSE_BASE + 34) == m68k_read32(b + POSITION));
        if (i == 1) assert(m68k_read16(0xffdcbc) == 2);
        if (i == 4) assert(m68k_read16(self + OBJECT_FLAGS2) == 0x9fff);
    }
}

void player_orders_tests(void) {
    neighbours();
    target_orders();
    placement();
    for (int mode = 1; mode <= 3; ++mode) {
        scene(mode);
        m68k_write16(PRODUCT, 8);
        decide(0);
        assert(m68k_read16(FOCUS) == (mode == 2 ? GOAL : AT));
    }
    scene(4);
    decide(1);
}
