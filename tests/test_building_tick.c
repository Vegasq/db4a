/* Timed effects and nested calls from the cartridge's building loop. */
#include "unit_fixture.h"
#include "vdp.h"

enum {
    TICK = 0xbcd8, CLOCK = 0xffc598, PRODUCE = 0xffd5a0, DECAY = 0xffd5a4,
    SCRIPTS = 0xffd59c, PALACE = 0xffd598, STAGE = 0xffc050,
    LIST = 0xffd31c, COUNT = 0xffd318, MODE = 0xffc02c, PROGRAM = 0xff7300,
    HOUSE_FLAGS = HOUSE_BASE + OBJECT_FLAGS, MONEY = HOUSE_BASE + HOUSE_CREDITS,
    NEXT_TYPE = 0x52, LEVEL = 0x54, PERCENT = 0x55, TIME = 0x56,
    PAID = 0x5a, IP = 0x16, DELAY = 0x14, SITE = 17*64+10, COUNTS = 0x4a9f2,
    MINE = 0xffdbee, OTHERS = 0xffdbec
};

static unsigned max_hp(unsigned kind) {
    return m68k_read16(m68k_read32(BUILDING_TYPES + 4*kind) + MAX_HIT_POINTS);
}

static void scene(unsigned type) {
    prepare();
    vdp_reset();
    init_sprites();
    run(0xb064);
    run(0x20608);
    m68k_write8(0xa01b21, 0);
    m68k_write16(0xffbea2, 64);
    m68k_write32(0xffd4b4, building);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
    m68k_write32(MONEY, 5000);
    m68k_write16(HOUSE_BASE + 8, 40);
    m68k_write16(COUNT, 1);
    m68k_write32(LIST, building);
    m68k_write8(building + OBJECT_TYPE, type);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write16(building + HIT_POINTS, max_hp(type));
    m68k_write16(building + OBJECT_FLAGS, 3);
    m68k_write16(building + DELAY, 10);
    m68k_write8(0xffd54c, 50);
    m68k_write16(0xffc224, 111);
    m68k_write16(0xffc230, 126);
    m68k_write16(0xffc234, 33);
    m68k_write16(STAGE, 7);
    m68k_write32(DECAY, 100);
    m68k_write32(PALACE, 100);
    m68k_write32(0xffe016, 0x123456);
}

static void tick(uint32_t now) {
    m68k_write32(CLOCK, now);
    run(TICK);
    assert(CPU.a[6] == 0xffb018 && CPU.d[7] == 0xdead8887);
}

static void deadlines(void) {
    prepare();
    tick(10);
    assert(m68k_read32(PRODUCE) == 40 && !m68k_read32(DECAY));
    assert(m68k_read32(SCRIPTS) == 15 && m68k_read32(PALACE) == 70);
    m68k_write16(STAGE, 2);
    tick(11);
    assert(m68k_read32(DECAY) == 10811);
    tick(12);
    tick(UINT32_MAX);
    assert(m68k_read32(PRODUCE) == 29 && m68k_read32(DECAY) == 10799);
    assert(m68k_read32(SCRIPTS) == 15 && m68k_read32(PALACE) == 70);
    m68k_write32(SCRIPTS, UINT32_MAX);
    m68k_write32(PALACE, UINT32_MAX);
    tick(0);
    assert(m68k_read32(SCRIPTS) == 5 && m68k_read32(PALACE) == 60);
}

static void scripts(void) {
    for (unsigned stop = 0; stop <= 3; ++stop) {
        scene(6);
        m68k_write16(building + DELAY, 0);
        m68k_write32(building + IP, PROGRAM);
        m68k_write8(building + IP + 11, 15);
        m68k_write32(building + IP + 4, INFO);
        m68k_write32(INFO + 4, PROGRAM);
        for (unsigned i = 0; i < 3; ++i)
            m68k_write16(PROGRAM + 2*i, i == stop ? 0x5200 : 0x8001 + i);
        tick(0);
        assert(m68k_read32(building + IP) == (stop == 3 ? PROGRAM + 6 : 0));
    }
    for (unsigned type = 15; type <= 16; ++type) {
        scene(type);
        m68k_write16(building + DELAY, 0);
        m68k_write32(building + IP + 4, INFO);
        m68k_write32(INFO + 4, PROGRAM);
        m68k_write32(INFO + 8, INFO + 32);
        m68k_write16(INFO + 32 + 2*type, 3);
        tick(0);
        assert(m68k_read32(building + IP) == PROGRAM + 6);
    }
    scene(6);
    m68k_write16(COUNT, 2);
    uint32_t next = m68k_read32(BUILDING_TABLE + 4);
    m68k_write32(LIST + 4, next);
    m68k_write16(next, 1);
    m68k_write16(next + OBJECT_FLAGS, 3);
    m68k_write8(next + OBJECT_TYPE, 6);
    m68k_write8(next + HOUSE, 1);
    m68k_write16(next + DELAY, 2);
    m68k_write16(next + HIT_POINTS, 100);
    tick(0);
    tick(1);
    assert(m68k_read16(building + DELAY) == 9 && m68k_read16(next + DELAY) == 1);
    assert(m68k_read32(CURRENT_BUILDING) == next && m68k_read32(SCRIPT_OBJECT) == next);
    assert(m68k_read16(MINE) == 1 && m68k_read16(OTHERS) == 1);
    for (unsigned populated = 0; populated < 2; ++populated) {
        scene(0);
        m68k_write16(MODE, 1);
        if (populated) {
            m68k_write32(0xffdbdc, 0xffd720);
            m68k_write32(0xffdbd8, 0xffd720);
        }
        tick(0);
        assert(m68k_read16(MINE) == populated && m68k_read16(OTHERS) == populated);
    }
}

static void special(void) {
    for (int i = 0; i < 5; ++i) {
        scene(2);
        m68k_write32(PALACE, 0);
        if (i == 0) m68k_write16(building + 0x4e, 2);
        if (i == 1) m68k_write16(building + TIME, 3);
        if (i == 2) {
            m68k_write16(HOUSE_FLAGS, 9);
            m68k_write16(PLAYER_HOUSE, 1);
        }
        if (i >= 3) m68k_write8(building + HOUSE, 2);
        if (i == 4) {
            m68k_write16(0xffdcbc, 1);
            m68k_write32(0xffdcc0, self);
            m68k_write8(self + OBJECT_TYPE, 6);
            m68k_write16(self + HIT_POINTS, 20);
            m68k_write16(self + OBJECT_FLAGS2, 1);
            m68k_write8(self + LINKED_UNIT, 255);
        }
        tick(0);
        if (i == 0) assert(m68k_read16(building + 0x4e) == 1);
        if (i == 1) assert(m68k_read16(building + TIME) == 2);
        if (i == 2) assert(m68k_read16(building + 0x4e) == 300);
        if (i >= 2) assert(m68k_read16(building + OBJECT_FLAGS2) & 128);
    }
    scene(9);
    m68k_write32(DECAY, 0);
    m68k_write16(building + OBJECT_FLAGS, 0x403);
    tick(0);
    assert(m68k_read16(building + HIT_POINTS) == max_hp(9) - m68k_read16(0x6c75a) - 1);
}

static void upgrades(void) {
    const unsigned types[] = {3, 3, 4, 4, 10, 8, 8, 8, 5};
    const unsigned owners[] = {0, 1, 2, 0, 2, 0, 0, 0, 0};
    for (unsigned i = 0; i < sizeof types / sizeof *types; ++i) {
        unsigned type = types[i], owner = owners[i];
        scene(type);
        m68k_write8(building + HOUSE, owner);
        m68k_write32(MONEY + 70*owner, 5000);
        m68k_write16(building + OBJECT_FLAGS2, 2);
        m68k_write8(building + LEVEL, 1);
        m68k_write8(building + 0x50, 16);
        m68k_write8(building + PERCENT, 20);
        if (i == 6 || i == 7) m68k_write8(m68k_read32(COUNTS) + 18, 1);
        if (i == 7) m68k_write8(m68k_read32(COUNTS) + 9, 1);
        tick(0);
        assert(m68k_read8(building + PERCENT) == 10);
        tick(30);
        unsigned after = type == 3 ? 4 : type == 10 ? 7 : type;
        assert(m68k_read8(building + OBJECT_TYPE) == after);
        assert(m68k_read16(building + HIT_POINTS) == max_hp(after));
        assert(!(m68k_read16(building + OBJECT_FLAGS2) & 2));
        if (after == 4) assert(m68k_read16(building + NEXT_TYPE) == (owner ? owner+12 : 15));
        if (type == 8) assert(m68k_read16(building + NEXT_TYPE) == (i == 7 ? 16 : 1));
        if (i == 2) assert(m68k_read8(building + LEVEL) == 3);
    }
}

static void repairs(void) {
    for (unsigned i = 0; i < 5; ++i) {
        scene(i == 4 ? 2 : 9);
        m68k_write16(building + OBJECT_FLAGS, 0x2003);
        m68k_write16(building + HIT_POINTS, 386);
        if (i == 1) m68k_write32(MONEY, 0);
        if (i == 2 || i == 3) m68k_write16(PLAYER_HOUSE, 1);
        if (i == 2) m68k_write16(STAGE, 2);
        tick(0);
        const unsigned hp[] = {400,386,392,394,400};
        assert(m68k_read16(building + HIT_POINTS) == hp[i]);
        assert(!!(m68k_read16(building + OBJECT_FLAGS) & 0x2000) == (i != 1));
        if (i == 4) assert(m68k_read32(MONEY) == 5000);
        if (!i) {
            tick(30);
            assert(m68k_read16(building + HIT_POINTS) == 400);
            assert(!(m68k_read16(building + OBJECT_FLAGS) & 0x2000));
        }
    }
}

static void working(unsigned type, unsigned item, unsigned time) {
    scene(type);
    m68k_write16(building + BUILDING_STATE, 1);
    m68k_write8(building + LINKED_UNIT, 1);
    m68k_write16(building + TIME, time);
    m68k_write8(self + OBJECT_TYPE, item);
    m68k_write8(self + HOUSE, 0);
    m68k_write16(self + OBJECT_FLAGS, 7);
    m68k_write8(self + LINKED_UNIT, 255);
}

static void production(void) {
    for (unsigned type = 3; type <= 10; ++type) {
        if (type == 6 || type == 8 || type == 9) continue;
        working(type, 15, 255);
        tick(0);
        assert(!m68k_read16(building + TIME) && m68k_read16(building + BUILDING_STATE) == 2);
        assert(m68k_read16(building + PAID) && !m68k_read16(building + 0x58));
        assert(m68k_read32(MONEY) + m68k_read16(building + PAID) == 5000);
        assert(!!(m68k_read16(building + OBJECT_FLAGS2) & 0x2000) == (type != 7 && type != 10));
    }
    working(4, 15, 800);
    m68k_write32(MONEY, 1);
    tick(0);
    assert(m68k_read16(building + TIME) == 544 && m68k_read16(building + PAID) == 1);
    tick(30);
    assert(m68k_read16(building + TIME) == 544 && m68k_read16(building + OBJECT_FLAGS) & 0x4000);
    m68k_write32(MONEY, 300);
    tick(60);
    assert(!(m68k_read16(building + OBJECT_FLAGS) & 0x4000));
    tick(90);
    assert(m68k_read16(building + TIME) == 288);
    for (unsigned damaged = 0; damaged <= 1; ++damaged) {
        working(4, 15, 500);
        m68k_write16(PLAYER_HOUSE, 1);
        if (damaged) m68k_write16(building + HIT_POINTS, 600);
        tick(0);
        assert(m68k_read16(building + TIME) == 500 - (damaged ? 128 : 235));
    }
    /* Type 13 has a dedicated repair path. Its quarter-price branch
     * inside ordinary production is unreachable with the ROM type flags. */
    for (unsigned input = 4; input <= 8; input += 4) {
        scene(13);
        CPU.a[2] = building;
        CPU.d[3] = input;
        uint32_t pc = 0xc218;
        while (pc != 0xc232) pc = unit_test_step(pc);
        assert((uint16_t)CPU.d[3] == input/4);
    }
}

static void yard_delivery(void) {
    for (unsigned available = 0; available < 2; ++available) {
        scene(8);
        m68k_write16(PLAYER_HOUSE, 1);
        m68k_write32(SP + 4, building);
        m68k_write16(SP + 8, 9);
        assert(run(0xfa84));
        uint32_t product = m68k_read32(BUILDING_TABLE + 4);
        assert(m68k_read8(building + LINKED_UNIT) == 1);
        m68k_write16(building + TIME, 1);
        m68k_write16(HOUSE_BASE + 50, 9);
        m68k_write16(HOUSE_BASE + 52, 0xffff);
        if (available) {
            m68k_write16(HOUSE_BASE + 54, 9);
            m68k_write16(HOUSE_BASE + 56, SITE);
            for (int x = -1; x <= 2; ++x) for (int y = -1; y <= 2; ++y)
                m68k_write16(MAP_CELLS + 4*(SITE + 64*y + x), 126);
        }
        tick(0);
        assert(m68k_read8(building + LINKED_UNIT) == 255);
        assert(!m68k_read16(building + BUILDING_STATE));
        if (available) {
            assert(m68k_read8(product + VISIBILITY) == 255);
            assert(m68k_read32(product + POSITION) == 0x11000a00);
            assert(!m68k_read32(HOUSE_BASE + 54));
        } else {
            assert(!(m68k_read16(product + OBJECT_FLAGS) & 1));
            assert(m68k_read32(MONEY) > 5000);
        }
    }
}

static void repair_unit(void) {
    for (unsigned type = 15; type <= 16; ++type) {
        working(13, type, 300);
        m68k_write16(building + 0x4e, 0x4011);
        tick(0);
        assert(m68k_read16(building + TIME) == 44);
        m68k_write16(building + HIT_POINTS, 900);
        tick(30);
        assert(!m68k_read16(building + TIME) && m68k_read16(building + BUILDING_STATE) == 2);
        assert(m68k_read16(self + ATTACK_TARGET) == (type == 16 ? 0x4011 : 0));
    }
    working(13, 15, 300);
    m68k_write32(MONEY, 0);
    m68k_write16(building + OBJECT_FLAGS, 0x4003);
    tick(0);
    assert(m68k_read16(building + TIME) == 300);
    /* The common idle pass also unpauses a funded facility, so enter
     * the second pause check with the credit balance already restored. */
    m68k_write32(MONEY, 1);
    CPU.a[2] = building;
    CPU.a[3] = HOUSE_BASE;
    assert(unit_test_step(0xc4d0) == 0xc4d6);
    assert(unit_test_step(0xc4d6) == 0xc4dc && m68k_read16(building + OBJECT_FLAGS) == 3);
}

static void ai(void) {
    for (unsigned i = 0; i < 3; ++i) {
        scene(i == 1 ? 8 : 4);
        m68k_write16(HOUSE_FLAGS, 9);
        m68k_write16(PLAYER_HOUSE, 1);
        if (!i) m68k_write16(building + HIT_POINTS, 100);
        tick(0);
        if (!i) assert(m68k_read16(building + OBJECT_FLAGS) & 0x2000);
        else assert((m68k_read8(building + LINKED_UNIT) != 255) == (i == 2));
    }
}

void building_tick_tests(void) {
    deadlines();
    scripts();
    special();
    upgrades();
    repairs();
    production();
    yard_delivery();
    repair_unit();
    ai();
}
