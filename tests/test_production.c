/* Production masks, menu availability and factory orders. */
#include "unit_fixture.h"

enum {
    STAGE = 0xffc050, BUILDINGS = 0xffc63c, UNITS = 0xffc620, COUNTS = 0x4a9f2,
    LEVEL = 0x54, FACTION = 0x4c, UPGRADING = 0x55, CHOICES = 0xfe58
};

static void factory(unsigned type, unsigned faction, unsigned level, unsigned stage) {
    prepare();
    m68k_write8(building + OBJECT_TYPE, type);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write16(building + HIT_POINTS, 100);
    m68k_write16(building + FACTION, faction);
    m68k_write16(STAGE, stage);
    m68k_write8(building + LEVEL, level);
    m68k_write32(SP + 4, building);
}

static void yard(void) {
    factory(8, 0, 0, 0);
    assert(run(CHOICES) == ((1 << 9) | 2));
    m68k_write16(STAGE, 8);
    m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
    m68k_write8(building + UPGRADING, 1);
    uint32_t mask = run(CHOICES);
    assert((mask & 0x804) == 0x804 && !(mask & 0x10000));
    assert(m68k_read8(BUILDINGS + 16) == 255 && !m68k_read8(BUILDINGS));
    m68k_write8(building + LEVEL, 1);
    m68k_write8(m68k_read32(COUNTS) + 2, 1);
    m68k_write8(m68k_read32(COUNTS) + 11, 1);
    assert(run(CHOICES) == ((mask & ~0x804) | 0x10000));
    m68k_write16(building + OBJECT_FLAGS2, 256);
    assert(run(CHOICES) == 0x4002);
    m68k_write16(building + OBJECT_FLAGS2, 0);
    m68k_write16(PLAYER_HOUSE, 2);
    assert(!(run(CHOICES) & (1 << 7)));
    m68k_write8(building + HOUSE, 1);
    m68k_write8(building + LEVEL, 0);
    assert(run(CHOICES) & 0x10000);
}

static void verify_status(uint32_t mask) {
    for (unsigned i = 0; i < 27; ++i)
        assert(m68k_read8(UNITS + i) == (mask & (1u << i) ? 1 : 255));
}

static void vehicles(void) {
    for (unsigned stage = 0; stage <= 9; ++stage) {
        for (unsigned house = 0; house <= 4; ++house) {
            factory(4, house, stage & 3, stage);
            if (stage != 7) m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
            m68k_write16(PLAYER_HOUSE, house == 4 && stage >= 6 ? stage-6 : 0);
            uint32_t mask = run(CHOICES);
            assert(mask & (1 << 15));
            if (stage == 7) assert(!(mask & 0x20680));
            verify_status(mask);
            m68k_write8(building + OBJECT_TYPE, 3);
            mask = run(CHOICES);
            verify_status(mask);
            m68k_write8(building + OBJECT_TYPE, 5);
            mask = run(CHOICES);
            uint32_t expected = stage < 4 || stage > 8 ? 0 : stage >= 6 && (stage & 3) ? 3 : 1;
            assert(mask == expected);
            verify_status(mask);
        }
    }
    for (unsigned player = 0; player < 4; ++player) {
        factory(4, 4, 3, 6);
        m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
        m68k_write16(PLAYER_HOUSE, player);
        uint32_t mask = run(CHOICES);
        const unsigned unique[] = {0x1000, 0x800, 0x1800, 0};
        assert((mask & 0x1800) == unique[player]);
    }
}

static void list(void) {
    factory(2, 0, 0, 0);
    assert(!words(CHOICES, 0, 0));
    m68k_write32(SP + 4, building);
    assert(!run(CHOICES));
    m68k_write8(building + OBJECT_TYPE, 12);
    assert(!run(CHOICES));
    m68k_write8(building + OBJECT_TYPE, 11);
    assert(run(CHOICES) == UINT32_MAX);
    for (int i = 0; i < 2; ++i) {
        factory(i ? 7 : 10, 2, 0, 0);
        m68k_write8(building + HOUSE, 2);
        m68k_write8(building + UPGRADING, 1);
        uint32_t mask = run(CHOICES);
        assert(mask == (i ? 52u : 16u));
        assert(m68k_read8(UNITS + 1) == 255);
        m68k_write8(building + LEVEL, 1);
        assert(run(CHOICES) == (i ? 60u : 20u));
    }
}

/* The regular dispatch uses the campaign branches for types 3, 4
 * and 5. Exercise the dormant table handlers with those same records. */
static void alternate_list(void) {
    for (unsigned i = 0; i < 8; ++i) {
        unsigned type = i < 5 ? 4 : i == 5 ? 3 : 5;
        unsigned faction = i == 4 || i == 5 ? 2 : 4;
        factory(type, faction, 2, i & 1 ? 5 : 7);
        m68k_write16(PLAYER_HOUSE, i & 3);
        m68k_write8(building + HOUSE, 4);
        m68k_write8(building + UPGRADING, 1);
        CPU.a[7] = SP;
        CPU.a[2] = building;
        CPU.a[3] = m68k_read32(BUILDING_TYPES + type*4);
        CPU.d[3] = 0;
        CPU.d[5] = UINT32_MAX;
        uint32_t pc = 0x101d0;
        for (int guard = 0; pc != 0x1039c; ++guard) {
            assert(guard < 1000);
            pc = unit_test_step(pc);
        }
        assert(CPU.d[0] == CPU.d[3]);
        if (i == 0) assert(!(CPU.d[0] & 0x800));
        if (type == 5) assert(CPU.d[0] & 2);
    }
}

enum {
    REQUEST = 0xfa84, PRODUCT = 0x52, TIME = 0x56, PAID = 0x5a,
    CART = 0xffc2d8, ORDERS = 0xffc348, STOCK = 0xffc2a0, MENU = 0xffc344
};

static unsigned order(uint16_t item) {
    m68k_write32(SP + 4, building);
    m68k_write16(SP + 8, item);
    return run(REQUEST);
}

static void refresh(void) {
    factory(8, 0, 0, 7);
    assert(!words(REQUEST, 0, 0));
    m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
    m68k_write16(building + PAID, 234);
    assert(!order(-3) && !m68k_read16(building + PAID));
    assert(!order(-2) && m68k_read16(building + PRODUCT) == 1);
    assert(!order(-1) && m68k_read8(MENU));
    assert(m68k_read8(BUILDINGS + 19) == 16);
    for (int i = 3; i <= 10; ++i) {
        factory(i, 0, 0, 7);
        m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
        m68k_write8(building + UPGRADING, 1);
        assert(!order(-1));
        assert(!order(-2));
    }
    factory(5, 1, 0, 7);
    assert(!order(-1) && !m68k_read8(MENU));
    factory(11, 0, 0, 7);
    assert(!order(-2) && m68k_read16(building + PRODUCT) == 0xfffe);

    /* Stock prices are positive. Check the signed rounding path
     * separately with a negative price and a captured high-tech factory. */
    CPU.a[2] = building;
    CPU.a[3] = INFO;
    m68k_write8(building + OBJECT_TYPE, 5);
    m68k_write16(INFO + 0x16, -11);
    assert(unit_test_step(0xfb18) == 0xfb1e);
    assert(unit_test_step(0xfb1e) == 0xfb20);
    assert(unit_test_step(0xfb20) == 0xfb2a && (int16_t)CPU.d[5] == -5);
    assert(unit_test_step(0xfb2a) == 0xfb30);
    assert(unit_test_step(0xfb30) == 0xfb32 && CPU.d[5] == 0);
}

static void available(void) {
    init_sprites();
    run(0xb064);
    run(0x20608);
    m68k_write16(0xffbea2, 64);
    m68k_write32(0xffd4b4, building);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write16(HOUSE_BASE + 8, 90);
}

static void start(void) {
    factory(4, 0, 0, 7);
    assert(!order(15));
    available();
    assert(order(15));
    assert(m68k_read8(building + LINKED_UNIT) == 25);
    assert(m68k_read16(building + PRODUCT) == 15);
    assert(m68k_read16(building + TIME) ==
        (uint16_t)(m68k_read16(m68k_read32(UNIT_TYPES + 60) + 24) << 8));
    assert(!order(15));
    m68k_write16(building + PAID, 489);
    assert(order(7) && m68k_read32(HOUSE_BASE + HOUSE_CREDITS) == 489);
    assert(m68k_read16(building + PRODUCT) == 7 && !m68k_read16(building + PAID));
    factory(8, 0, 0, 7);
    available();
    assert(order(9));
    uint32_t next = m68k_read32(BUILDING_TABLE + 4);
    assert(m68k_read8(building + LINKED_UNIT) == 1);
    assert(m68k_read8(next + OBJECT_TYPE) == 9);
    assert(m68k_read16(next + OBJECT_FLAGS) & 4);
    assert(!order(9));
    assert(order(8) && m68k_read8(next + OBJECT_TYPE) == 8);
}

static void starport(void) {
    /* Synthetic maximum base price. With the same first roll, increasing
     * the second by one forces quotient overflow and a second DIVU. */
    for (unsigned roll = 20; roll <= 21; ++roll) {
        prepare();
        CPU.a[7] = SP - 8;
        m68k_write32(SP - 4, 20);
        m68k_write32(SP, BACK);
        m68k_write16(SP + 4, 65535);
        CPU.d[0] = roll;
        assert(unit_test_step(0x27352) == 0x49b42);
        assert(CPU.d[0] == 100 && CPU.d[1] == (80 + roll) * 65535);
        for (unsigned pc = 0x49b42; pc != 0x49b56; )
            pc = unit_test_step(pc);
        uint32_t exit = unit_test_step(0x49b56);
        assert(exit == (roll == 20 ? 0x49b5a : 0x49b62));
        assert(unit_test_step(exit) == 0x2737c && CPU.d[1] == (80 + roll) * 65535 / 100);
        assert(unit_test_step(0x2737c) == BACK && CPU.a[7] == SP + 4);
        assert((uint16_t)CPU.d[0] == (uint16_t)CPU.d[1]);
    }
    for (int owner = 0; owner <= 1; ++owner) {
        factory(11, 0, 0, 7);
        m68k_write8(building + HOUSE, owner);
        m68k_write16(CART, 15);
        m68k_write8(CART + 2, 3);
        m68k_write16(CART + 4, 83);
        m68k_write16(STOCK + 30, 2);
        assert(order(0) && !m68k_read16(ORDERS));
        assert(order(1) && !m68k_read16(ORDERS));
        uint32_t house = HOUSE_BASE + 70*owner;
        unsigned price = owner ? m68k_read16(m68k_read32(UNIT_TYPES + 60) + 0x16) : 83;
        assert(m68k_read32(house + HOUSE_CREDITS) == price);
        assert(m68k_read8(CART + 2) == 3 && !m68k_read16(0xffc148));
        available();
        m68k_write16(house + 0x30, 0xffff);
        assert(order(1) && m68k_read16(ORDERS) == 3);
        assert(!m68k_read8(CART + 2) && !m68k_read16(STOCK + 30));
        assert(m68k_read16(house + 0x2e) == m68k_read16(0x6c752 + 14 + 30*owner));
        assert(m68k_read16(house + 0x30) == 27);
        for (int i = 25; i <= 27; ++i) {
            uint32_t u = m68k_read32(UNIT_TABLE + 4*i);
            assert(m68k_read8(u + LINKED_UNIT) == (i == 25 ? 255 : i-1));
            assert(m68k_read8(u + OBJECT_FLAGS2) & 2);
        }
    }
}

/* Losing dependencies while an order is active. The building and unit
 * tables both have a zero pointer immediately before their first record. */
static unsigned recheck(unsigned kind, unsigned house, uint32_t built, int item,
                        unsigned next, bool running) {
    factory(kind, 0, 0, 0);
    m68k_write8(building + HOUSE, house);
    m68k_write32(HOUSE_BASE + 70*house + 14, built);
    m68k_write16(building + PRODUCT, next);
    m68k_write16(building + OBJECT_FLAGS2, running ? 0x4000 : 0);
    m68k_write16(building + PAID, 150);
    m68k_write16(building + TIME, 80);
    uint32_t record = kind == 8 ? m68k_read32(BUILDING_TABLE + 4) : self;
    if (item >= 0) {
        m68k_write8(building + LINKED_UNIT, 1);
        m68k_write8(record + OBJECT_TYPE, item);
        m68k_write16(record + OBJECT_ID, 1);
        m68k_write16(record + OBJECT_FLAGS, 1);
        m68k_write8(record + HOUSE, house);
    }
    run(0xdea0);
    if (item < 0 || !running) assert(!(m68k_read16(building + OBJECT_FLAGS2) & 0x6000));
    return m68k_read16(building + PRODUCT);
}

static void prerequisites(void) {
    const unsigned without_power[] = {1, 1, 9, 9, 9, 9, 1, 9, 1, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 1};
    const uint32_t power = 1 << 9, research = 1 << 18;
    assert(recheck(7, 1, 0, -1, 2, true) == 2);
    for (unsigned type = 0; type < 20; ++type) {
        assert(recheck(8, 0, 0, type, type, false) == without_power[type]);
        bool needs_research = type == 5 || type == 7 || type == 10 || (type >= 13 && type <= 16);
        assert(recheck(8, 0, power, type, type, false) == (needs_research ? 18 : type));
        unsigned backup = type == 5 || type == 13 ? 4 : type == 2 ? 11 : type;
        assert(recheck(8, 0, power | research, type, type, false) == backup);
        assert(recheck(8, 0, UINT32_MAX, type, type, true) == type);
    }
    for (unsigned house = 0; house < 3; house++) {
        unsigned backup = house ? 12 + house : 15;
        for (unsigned type = 6; type < 19; type++) {
            bool first = type == 7 || type == 9 || type == 10 || type == 17;
            bool second = type == 8 || type == 11 || type == 12;
            assert(recheck(4, house, 0, type, type, false) == (first || second ? backup : type));
            assert(recheck(4, house, research, type, 1, false) == (second ? backup : 1));
            assert(recheck(4, house, UINT32_MAX, type, type, true) == type);
        }
    }
    /* All six cancellation sites have to clear the live link, release the
     * record and refund the order to its owner. */
    const unsigned params[][3] = {
        {8, 0, 3}, {8, power, 4}, {8, power | research, 13},
        {8, power | research, 2}, {4, 0, 7}, {4, research, 8}
    };
    for (unsigned i = 0; i < 6; ++i) {
        recheck(params[i][0], 0, params[i][1], params[i][2], params[i][2], true);
        assert(m68k_read8(building + LINKED_UNIT) == 255);
        assert(!(m68k_read16(building + OBJECT_FLAGS2) & 0x4000));
        assert(!m68k_read16(building + TIME) && !m68k_read16(building + PAID));
        assert(m68k_read32(HOUSE_BASE + HOUSE_CREDITS) == 150);
    }
    recheck(4, 0, 0, -1, 10, false);
    recheck(8, 0, power, -1, 10, false);
    recheck(8, 0, power | research, -1, 10, false);
}

static void ai_orders(void) {
    const uint32_t choose = 0x234fc, linked = 0x48eda;
    factory(8, 0, 0, 0);
    assert((uint16_t)words(choose, 0, 0) == 0xffff);
    words(linked, 0, 0);
    assert(!CPU.a[0]);
    m68k_write32(SP + 4, building);
    run(linked);
    assert(!CPU.a[0]);
    m68k_write8(building + LINKED_UNIT, 1);
    run(linked);
    assert(CPU.a[0] == m68k_read32(BUILDING_TABLE + 4));
    m68k_write8(building + LINKED_UNIT, 255);
    assert(run(choose) == UINT32_MAX);
    m68k_write16(HOUSE_BASE + 50, 17);
    m68k_write16(HOUSE_BASE + 54, 9);
    m68k_write16(HOUSE_BASE + 58, 1);
    assert((uint16_t)run(choose) == 9);
    factory(5, 0, 1, 6);
    assert((uint16_t)run(choose) == 0);
    m68k_write16(0xffdcbc, 1);
    m68k_write32(0xffdcc0, self);
    m68k_write8(self + HOUSE, 0);
    assert((uint16_t)run(choose) == 1);
    for (unsigned seed = 0; seed < 32; ++seed) {
        factory(4, 2, 2, 7);
        m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
        uint32_t mask = run(CHOICES) & 0xfffcffff;
        m68k_write32(0xffe016, seed);
        uint16_t product = run(choose);
        assert(product < 32 && (mask & (1u << product)));
    }
}

void production_tests(void) {
    ai_orders();
    prerequisites();
    yard();
    vehicles();
    list();
    alternate_list();
    refresh();
    start();
    starport();
}
