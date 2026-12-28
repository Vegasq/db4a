/* Real team and candidate list layouts. The extended mission runs both
 * callbacks but does not recruit, so exercise both choices explicitly. */
#include "unit_fixture.h"

enum {
    TEAM = 0xff7300, RIVAL = TEAM + 84, NODES = 0xfff500,
    PLAYER_HEAD = 0xffdbe4, OTHER_HEAD = 0xffdbe8, LIST = 0xffdcc0,
    RECRUIT = 0x2e544, CENTRE = 0x2e67c
};

static void roster(void) {
    prepare();
    m68k_write32(TEAM_TABLE, TEAM);
    m68k_write32(CURRENT_TEAM, TEAM);
    m68k_write16(TEAM + TEAM_MAX, 4);
    m68k_write16(TEAM + TEAM_HOUSE, 2);
    m68k_write32(TEAM + TEAM_POSITION, 0x10000a00);
    m68k_write16(PLAYER_HOUSE, 2);
    m68k_write16(RIVAL, 1);
    m68k_write16(RIVAL + TEAM_COUNT, 2);
    m68k_write16(RIVAL + TEAM_MIN, 2);
    m68k_write16(RIVAL + TEAM_MAX, 5);
    m68k_write32(PLAYER_HEAD, NODES);
    for (unsigned i = 0; i < 3; ++i) {
        uint32_t node = NODES + 6 * i;
        uint32_t unit = m68k_read32(UNIT_TABLE + 4 * (i + 1));
        m68k_write16(node, i + 1);
        m68k_write16(node + 4, i == 2 ? 0 : node + 6);
        m68k_write32(LIST + 4 * i, unit);
        m68k_write16(unit + OBJECT_ID, i + 1);
        m68k_write8(unit + HOUSE, 2);
        m68k_write8(unit + OBJECT_TYPE, 2);
        m68k_write32(unit + POSITION, 0x10000c00 + (i == 1 ? 0 : 0x400));
    }
    m68k_write16(0xffdcbc, 3);
}

static void recruit_tests(void) {
    roster();
    words(0x2e080, 0xffff, 0);
    assert(!CPU.a[0]);
    words(0x2e080, 16, 0);
    assert(!CPU.a[0]);
    words(0x2e080, 15, 0);
    assert(CPU.a[0] == TEAM + 15 * 84);
    m68k_write32(SP + 4, 0);
    assert(!run(0x2e406) && !run(0x2e3dc));
    m68k_write32(SP + 4, TEAM);
    m68k_write32(SP + 8, 0);
    assert(!run(0x2e3dc));
    m68k_write16(TEAM + TEAM_COUNT, 4);
    assert(callback(RECRUIT, 0) == 0 && m68k_read16(TEAM + TEAM_COUNT) == 4);
    m68k_write16(TEAM + TEAM_COUNT, 0);
    assert(callback(RECRUIT, 0) == 3 && m68k_read8(other + TEAM_NUMBER) == 1);
    assert(m68k_read16(TEAM + TEAM_COUNT) == 1 && !m68k_read8(self + TEAM_NUMBER));
    m68k_write32(SP + 4, other);
    assert((uint16_t)run(0x2e406) == 4 && !m68k_read8(other + TEAM_NUMBER));

    roster();
    uint32_t third = m68k_read32(LIST + 8);
    m68k_write8(self + TEAM_NUMBER, 2);
    m68k_write8(other + TEAM_NUMBER, 2);
    m68k_write8(third + OBJECT_TYPE, 6);
    assert(callback(RECRUIT, 0) == 3 && m68k_read8(other + TEAM_NUMBER) == 1);
    assert(m68k_read8(self + TEAM_NUMBER) == 2 && m68k_read16(RIVAL + TEAM_COUNT) == 1);
    m68k_write16(RIVAL + TEAM_MIN, 0);
    assert(!callback(RECRUIT, 0));
    m68k_write8(self + HOUSE, 1);
    m68k_write8(other + OBJECT_TYPE, 16);
    m68k_write16(third + OBJECT_FLAGS, 0x203);
    assert(!callback(RECRUIT, 0));

    roster();
    m68k_write16(PLAYER_HOUSE, 1);
    assert(!callback(RECRUIT, 0));
    m68k_write32(OTHER_HEAD, NODES);
    m68k_write8(other + TEAM_NUMBER, 2);
    assert(callback(RECRUIT, 0) == 3 && m68k_read8(self + TEAM_NUMBER) == 1);
    assert(m68k_read16(RIVAL + TEAM_COUNT) == 2);
}

static void centre_tests(void) {
    roster();
    assert(!callback(CENTRE, 0) && m68k_read32(TEAM + TEAM_POSITION) == 0x10000a00);
    m68k_write8(self + TEAM_NUMBER, 1);
    m68k_write8(other + TEAM_NUMBER, 1);
    assert(callback(CENTRE, 0) == 2);
    assert(m68k_read32(TEAM + TEAM_POSITION) == 0x10000e00);
    m68k_write16(TEAM + TEAM_TARGET, tile_ref(16 * 64 + 24));
    assert(callback(CENTRE, 0) == 2 && !m68k_read16(TEAM + TEAM_STATE));
    m68k_write16(TEAM + TEAM_STATE, 1);
    m68k_write16(TEAM + TEAM_TARGET, tile_ref(16 * 64 + 25));
    assert(callback(CENTRE, 0) == 2 && m68k_read16(TEAM + TEAM_STATE) == 1);
    m68k_write16(TEAM + TEAM_TARGET, tile_ref(16 * 64 + 24));
    assert(callback(CENTRE, 0) == 2 && m68k_read16(TEAM + TEAM_STATE) == 2);
    m68k_write32(other + POSITION, 0x13f00fa0);
    callback(CENTRE, 0);
    assert(m68k_read32(TEAM + TEAM_POSITION) == 0x11000f00);
}

static void member_orders(void) {
    enum { REGROUP = 0x2e7c0, ATTACK = 0x2e9c4, OTHER = UNIT_TAG | 2 };
    roster();
    m68k_write8(self + TEAM_NUMBER, 1);
    assert(!callback(REGROUP, 6) && m68k_read8(self + ACTION) == 3);
    m68k_write16(self + MOVE_TARGET, tile_ref(16 * 64 + 20));
    assert(!callback(REGROUP, 4)); /* ahead, exactly at radius + 2 */
    assert(callback(REGROUP, 3) == 1 && m68k_read8(self + ACTION) == 1);
    assert((m68k_read16(self + MOVE_TARGET) & TILE_TAG) == TILE_TAG);
    assert(!callback(ATTACK, 0));
    for (unsigned i = 0; i < 4; ++i) {
        roster();
        m68k_write8(self + TEAM_NUMBER, 1);
        m68k_write16(TEAM + TEAM_TARGET, OTHER);
        m68k_write8(other + HOUSE, 1);
        m68k_write32(other + POSITION, 0x14801000);
        if (i == 0) m68k_write8(self + ACTION, 3);
        if (i == 1) {
            m68k_write16(self + ATTACK_TARGET, OTHER);
            m68k_write16(self + MOVE_TARGET, OTHER);
        }
        if (i == 2) m68k_write16(self + ATTACK_TARGET, OTHER);
        if (i == 3)
            for (int t = 0; t < 4096; ++t) occupy(t, 0x10, 2);
        assert(!callback(ATTACK, 0));
        assert(!m68k_read8(self + ACTION) && m68k_read16(self + ATTACK_TARGET) == OTHER);
    }
    /* The target can disappear between the initial check and the member visit. */
    CPU.a[2] = TEAM;
    CPU.a[3] = self;
    CPU.a[7] = SP;
    m68k_write16(TEAM + TEAM_TARGET, 0);
    assert(unit_test_step(0x2ea2e) == 0x2eb3c);
    assert(unit_test_step(0x2eb3c) == 0x436a0);
}

static void approach_tests(void) {
    enum { MIDDLE = 32*64 + 32, SEED = 0xffe016 };
    prepare();
    assert(!words(0x1b03a, 0, MIDDLE));
    assert(!words(0x1b03a, MIDDLE, 0));
    assert(!words(0x1b03a, MIDDLE - 10, MIDDLE));
    assert(!m68k_read32(SEED));
    for (int i = 0; i < 2; ++i) {
        m68k_write32(SEED, i*4);
        uint16_t dest = words(0x1b03a, MIDDLE - 11, MIDDLE);
        /* The vector helper wraps the scaled products at 16 bits. */
        assert(dest == (i ? MIDDLE + 64 : MIDDLE - 1));
    }
    m68k_write32(SEED, 0);
    uint16_t far = words(0x1b03a, MIDDLE - 20, MIDDLE);
    m68k_write32(SEED, 0);
    assert(far && words(0x1b03a, MIDDLE - 30, MIDDLE) == far);

    /* Four failed attempts consume exactly eight random bytes. */
    m68k_write16(0xffc068, 1);
    m68k_write32(SEED, 0);
    assert(!words(0x1b03a, MIDDLE, 1));
    uint32_t after = m68k_read32(SEED);
    m68k_write32(SEED, 0);
    for (unsigned i = 0; i < 8; ++i) run(0x4396);
    assert(m68k_read32(SEED) == after);
}

void team_tests(void) {
    approach_tests();
    recruit_tests();
    centre_tests();
    member_orders();
}
