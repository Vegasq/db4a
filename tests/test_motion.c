/* Unit updates outside EMC. */
#include "unit_fixture.h"

enum { HOME = 17*64 + 10, TURN = 0x47e94, TIMER = 0xa786, IN_VIEW = 0x5de6 };

static void setup(void) {
    prepare();
    init_sprites();
    run(0xb064);
    run(0x20608);
    m68k_write16(0xffbea2, 64);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write16(MAP_CELLS + 4*HOME, 127);
    m68k_write8(self + OBJECT_TYPE, 7);
    m68k_write16(self + OBJECT_FLAGS2, 1);
    m68k_write16(other + OBJECT_FLAGS2, 1);
    m68k_write16(self + HIT_POINTS, 180);
}

static void rotation(void) {
    const struct { int rate, goal, now, next; } turns[] = {
        {0, 12, 1, 1}, {4, 0, 255, 0}, {-3, 251, 1, 254}, {2, 3, 253, 255},
        {-4, 5, 8, 5}, {2, 25, 15, 17}, {-128, 128, 0, 128}, {1, 1, 1, 1},
        {12, 4, 253, 4}, {-5, 128, 0, 251}, {6, 0, 128, 134}, {-1, 1, 3, 2}
    };
    for (unsigned i = 0; i < sizeof turns / sizeof turns[0]; ++i) {
        setup();
        unsigned turret = i & 1, axis = self + (turret ? TURRET_TURN : BODY_TURN);
        m68k_write8(axis, turns[i].rate);
        m68k_write8(axis + 1, turns[i].goal);
        m68k_write8(axis + 2, turns[i].now);
        m68k_write32(SP + 4, self);
        m68k_write16(SP + 8, turret);
        assert(!run(TURN));
        assert(m68k_read8(axis + 2) == turns[i].next);
        int rate = turns[i].next == turns[i].goal ? 0 : turns[i].rate;
        assert((int8_t)m68k_read8(axis) == rate);
    }
}

static void viewport(void) {
    prepare();
    m68k_write16(0xffe3be, 10*32 + 31);
    m68k_write16(0xffe3c0, 17*32 + 10);
    for (unsigned y = 16; y <= 25; ++y)
        for (unsigned x = 9; x <= 21; ++x) {
            m68k_write32(SP + 4, y << 24 | x << 8 | 0xff00ff);
            assert(run(IN_VIEW) == (x >= 10 && x < 21 && y >= 17 && y < 25));
        }
    m68k_write32(0xffe3be, 0);
    assert(words(IN_VIEW, 0, 0) == 1);
}

static void effect_timer(void) {
    prepare();
    assert(!words(TIMER, 0, 0));
    uint32_t entry = 0xffb830;
    m68k_write32(SP + 4, CTX);
    m68k_write16(CTX + 6, entry);
    m68k_write8(CTX + 5, 12);
    m68k_write16(0xfffffe, 3);
    m68k_write8(entry + 4, 1);
    m68k_write8(entry + 7, 0xff);
    assert(run(TIMER) == 9 && m68k_read8(CTX + 5) == 9);
    m68k_write8(entry + 4, 0);
    assert(run(TIMER) == 1 && m68k_read8(CTX + 5) == 6);
    m68k_write8(entry, 29);
    assert(run(TIMER) == 1 && last_sound == 29);
    m68k_write16(entry + 4, 0x1234);
    assert(!run(TIMER) && !m68k_read8(CTX + 5));
    assert(!m68k_read16(entry + 4) && m68k_read8(entry + 7) == 0xdf);
}

static void margins(void) {
    prepare();
    unsigned origin = 0x11800a80;
    const unsigned delta[] = {0, 0x1000100, -0x1000100, 0x1010000, -0x1010000, 0x101, -0x101};
    for (unsigned i = 0; i < sizeof delta / sizeof delta[0]; ++i) {
        m68k_write32(SP + 4, origin);
        m68k_write32(SP + 8, origin + delta[i]);
        assert(run(0x43fa) == (i <= 2 ? 0x1080 : 0));
    }
    m68k_write32(SP + 4, 0x01000100);
    m68k_write32(SP + 8, 0x01000100);
    assert(!run(0x43fa));
    unsigned seen = 0;
    for (unsigned i = 0; i < 8; ++i) {
        m68k_write32(0xffe016, i);
        unsigned offset = run(0x47a6) - 0x01000100;
        assert(!(offset & ~0x100010u));
        seen |= 1u << ((offset >> 19) + ((offset >> 4) & 1));
    }
    assert(seen == 15);
}

enum { COUNTS = 0x4aa06, NODE = 0x4c, DEVIATION = 0x5f, CONVERT = 0x47882 };

static unsigned invoke(unsigned pc, uint32_t unit, unsigned param) {
    m68k_write32(SP + 4, unit);
    m68k_write16(SP + 8, param);
    return run(pc);
}

static void candidate(uint32_t u, unsigned type, unsigned owner) {
    m68k_write8(u + OBJECT_TYPE, type);
    m68k_write8(u + HOUSE, owner);
    m68k_write8(u + 0x74, owner);
    m68k_write16(u + NODE, invoke(0x2058a, u, 0));
    m68k_write16(u + 0x10, 0xf500);
    m68k_write8(m68k_read32(COUNTS + 4*owner) + type, 1);
}

static void deviation(void) {
    setup();
    assert(!invoke(CONVERT, 0, 1));
    m68k_write8(self + OBJECT_TYPE, 18);
    assert(!invoke(CONVERT, self, 1));
    m68k_write8(self + OBJECT_TYPE, 6);
    assert(!invoke(CONVERT, self, 1));
    m68k_write8(self + OBJECT_TYPE, 7);
    m68k_write8(self + HOUSE, 3);
    assert(!invoke(CONVERT, self, 1) && !m68k_read32(0xffe016));
    for (unsigned i = 0; i < 2; ++i) {
        setup();
        unsigned type = i ? HARVESTER : 7;
        m68k_write16(PLAYER_HOUSE, i ? 2 : 0);
        candidate(self, type, 2);
        unsigned target = i ? 1 : 0;
        assert(!invoke(CONVERT, self, target));
        m68k_write32(0xffe016, 1);
        m68k_write16(self + ATTACK_TARGET, UNIT_TAG | 2);
        if (i) occupy(HOME, 8, 0);
        assert(invoke(CONVERT, self, target));
        assert(m68k_read8(self + HOUSE) == target && m68k_read8(self + DEVIATION) == 120);
        assert(!m68k_read8(m68k_read32(COUNTS + 8) + type));
        assert(m68k_read8(m68k_read32(COUNTS + 4*target) + type) == 1);
        assert(m68k_read16(self + ATTACK_TARGET) == (i ? (UNIT_TAG | 2) : 0));
        assert(!invoke(CONVERT, self, 2));
        assert(invoke(0x47a5a, self, 120));
        assert(m68k_read8(self + HOUSE) == 2 && !m68k_read8(self + DEVIATION));
    }
    setup();
    candidate(other, 2, 2);
    candidate(self, 7, 2);
    m68k_write32(0xffe016, 1);
    CPU.a[2] = building;
    m68k_write16(SP + 4, 7);
    m68k_write32(SP + 6, m68k_read32(self + POSITION));
    m68k_write16(SP + 10, 0);
    assert(!run(0xadbe));
    assert(!m68k_read8(self + HOUSE) && m68k_read8(other + HOUSE) == 2);
}

enum {
    ADVANCE = 0x4607c, INTEGRATE = 0x47fba, START = 0x11800a80, END = 0x11800b80,
    NEXT = HOME + 1, CELL = MAP_CELLS + 4*NEXT, DISTANCE = 0x58
};

static void moving(unsigned kind) {
    setup();
    m68k_write8(self + OBJECT_TYPE, kind);
    m68k_write8(self + LINKED_UNIT, 255);
    m68k_write16(self + DISTANCE, 0x7fff);
    m68k_write8(self + BODY_DIRECTION, 64);
    m68k_write8(self + BODY_GOAL, 64);
    m68k_write32(self + DESTINATION, END);
    m68k_write16(self + STEP_X, 256);
    m68k_write16(CELL, 127);
    m68k_write16(0xffc228, 208);
    m68k_write16(0xffc224, 111);
    m68k_write16(other + HIT_POINTS, 200);
    m68k_write8(other + OBJECT_TYPE, 2);
    m68k_write32(other + POSITION, END);
}

static unsigned advance(void) {
    return (uint16_t)invoke(ADVANCE, self, 255);
}

static void fraction(void) {
    moving(7);
    assert(!invoke(INTEGRATE, self, 0));
    m68k_write8(self + BODY_GOAL, 66);
    m68k_write8(self + BODY_TURN, 3);
    m68k_write8(self + SPEED, 2);
    m68k_write8(self + SPEED_FRACTION, 130);
    m68k_write16(self + STEP_X, 32);
    assert(!invoke(INTEGRATE, self, 0) && m68k_read8(self + BODY_DIRECTION) == 66);
    assert(!m68k_read8(self + SPEED_PROGRESS));
    assert(!invoke(INTEGRATE, self, 0) && m68k_read8(self + SPEED_PROGRESS) == 130);
    assert(m68k_read32(self + POSITION) == START);
    assert(!invoke(INTEGRATE, self, 0) && m68k_read8(self + SPEED_PROGRESS) == 4);
    assert(m68k_read32(self + POSITION) == START + 32);
    moving(1);
    m68k_write8(self + SPEED, 10);
    m68k_write8(self + SPEED_FRACTION, 1);
    m68k_write8(self + SPEED_PROGRESS, 255);
    m68k_write32(self + DESTINATION, START + 16);
    assert(!invoke(INTEGRATE, self, 0));
    assert(m68k_read32(self + POSITION) == START + 32);
}

static void aircraft(void) {
    moving(0);
    assert(!invoke(ADVANCE, 0, 1));
    m68k_write16(self + OBJECT_FLAGS, 0);
    assert(!advance());
    m68k_write16(self + OBJECT_FLAGS, 3);
    assert(!invoke(ADVANCE, self, 0));
    for (int action = 0; action <= 11; action += 11) {
        m68k_write8(other + ACTION, action);
        m68k_write16(self + OBJECT_LINK, UNIT_TAG | 2);
        assert(!advance() && !m68k_read16(self + OBJECT_LINK));
        assert(m68k_read32(self + POSITION) == START);
    }
    for (int i = 0; i < 3; ++i) {
        moving(i == 0 ? 23 : 0);
        m68k_write32(self + POSITION, 0x11803ff0);
        m68k_write16(self + OBJECT_FLAGS, i == 2 ? 0x203 : 3);
        advance();
        assert(!!(m68k_read16(self + OBJECT_FLAGS) & 1) == (i == 1));
    }
}

static void ground_motion(void) {
    moving(7);
    m68k_write8(self + HOUSE, 0);
    m68k_write32(SELECTED_UNIT, self);
    m68k_write16(self + MOVE_TARGET, tile_ref(NEXT));
    m68k_write32(self + 0x60, 12345);
    assert(advance() && m68k_read32(self + POSITION) == END);
    assert(m68k_read32(0xffbf5a) == END && !m68k_read16(self + MOVE_TARGET));
    assert(m68k_read32(self + 0x64) == 12345 && m68k_read32(self + 0x60) == START);
    assert(!m68k_read32(self + DESTINATION));
    moving(7);
    occupy(NEXT, 16, 3);
    m68k_write32(SELECTED_UNIT, other);
    assert(advance() && !m68k_read32(SELECTED_UNIT));
    assert(m68k_read8(other + ACTION) == 10 && m68k_read16(other + 0x24) == 1);
    moving(4);
    m68k_write16(self + OBJECT_FLAGS, 0x483);
    m68k_write32(0xffe016, 1);
    assert(advance());
    assert(m68k_read16(self + HIT_POINTS) == 179);
    moving(25);
    assert(advance());
    moving(7);
    m68k_write16(CELL, 208);
    m68k_write8(0xff6c98 + NEXT, 127);
    assert(advance());
    assert(!(m68k_read16(self + OBJECT_FLAGS) & 1));
    moving(7);
    occupy(NEXT, 32, 1);
    m68k_write8(building + OBJECT_TYPE, 8);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write32(building + POSITION, END);
    m68k_write16(building + HIT_POINTS, 300);
    assert(advance() && !m68k_read32(self + 0x60));
    for (unsigned i = 0; i < 3; ++i) {
        moving(6);
        if (i == 0) occupy(NEXT, 16, 3);
        if (i == 1) m68k_write16(self + MOVE_TARGET, tile_ref(HOME));
        assert(advance());
        assert(!!(m68k_read16(self + OBJECT_FLAGS) & 1) == (i == 2));
    }
}

static void sonic(void) {
    for (unsigned n = 0; n < 3; ++n) {
        moving(24);
        m68k_write16(self + HIT_POINTS, n ? 16 : 1);
        m68k_write8(self + FIRE_DELAY, 1);
        if (n == 1) {
            occupy(NEXT, 16, 3);
        } else if (n == 2) {
            occupy(NEXT, 32, 1);
            m68k_write8(building + OBJECT_TYPE, 12);
            m68k_write16(building + HIT_POINTS, 200);
        }
        assert(!advance());
        assert(m68k_read16(self + HIT_POINTS) == (n ? 15 : 0));
        assert(!!(m68k_read16(self + OBJECT_FLAGS) & 1) == !!n);
        assert(m68k_read16(other + HIT_POINTS) == (n == 1 ? 195 : 200));
        if (n == 2) assert(m68k_read16(building + HIT_POINTS) == 195);
    }
}

static void projectiles(void) {
    for (unsigned kind = 18; kind <= 23; ++kind) {
        moving(kind);
        m68k_write16(self + HIT_POINTS, 12);
        m68k_write8(self + LINKED_UNIT, 9);
        if (kind == 20) m68k_write8(self + FIRE_DELAY, 2);
        assert(advance() && !(m68k_read16(self + OBJECT_FLAGS) & 1));
        if (kind == 18) assert(last_sound == 14);
    }
    moving(19);
    m68k_write16(MAP_CELLS + 4*HOME, 124);
    assert(advance());
    moving(19);
    m68k_write16(CELL, 208);
    m68k_write8(0xff6c98 + NEXT, 127);
    assert(advance());
    moving(20);
    m68k_write16(MAP_CELLS + 4*HOME, 124);
    assert(advance());
    for (unsigned i = 0; i < 4; ++i) {
        moving(23);
        unsigned ground[] = {34, 46, 100, 208};
        m68k_write16(CELL, ground[i]);
        m68k_write8(0xff6c98 + NEXT, 127);
        m68k_write8(self + LINKED_UNIT, 9);
        m68k_write16(self + HIT_POINTS, 10);
        m68k_write8(self + FIRE_DELAY, 3);
        m68k_write16(self + ORIGIN, BUILDING_TAG);
        if (!i) occupy(NEXT, 2, 0);
        assert(advance());
        assert(!!(m68k_read16(self + OBJECT_FLAGS) & 1) == (i == 0 || i == 3));
    }
    /* Type 23 does not have motion flag 0x800 in the ROM. Enter its
     * dormant continuation after the ground explosion directly. */
    CPU.a[2] = self;
    CPU.a[7] = SP;
    assert(unit_test_step(0x4661e) == 0x46628);
    assert(unit_test_step(0x46628) == 0x46630);
    m68k_write8(self + LINKED_UNIT, 255);
    assert(unit_test_step(0x46628) == 0x466d2);
}

void motion_tests(void) {
    rotation();
    viewport();
    effect_timer();
    margins();
    deviation();
    fraction();
    aircraft();
    ground_motion();
    sonic();
    projectiles();
}
