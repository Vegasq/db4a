/* Action transitions enter the real EMC reset/start code. Check both
 * the unit state and the selected entry in a synthetic order table. */
#include "unit_fixture.h"

enum {
    ORDER = 0x44f2e, DEFAULT_ORDER = 0x44f78, SET_ACTION = 0x436a0,
    TEAM = 0xff7300, ENTRIES = 0xff7500, CODE = 0x63500, OTHER = UNIT_TAG | 2,
    RATE = 0x44380, BEARING = 0x44d2e, STEER = 0x44f92, APPROACH = 0x4442a
};

static void setup_script(uint32_t descriptor) {
    m68k_write32(descriptor + 4, CODE);
    m68k_write32(descriptor + 8, ENTRIES);
    m68k_write16(ENTRIES + 4, 0x38);
    m68k_write16(ENTRIES + 6, 0x40);
}

static void orders(void) {
    prepare();
    setup_script(0xffc1b0);
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write16(PLAYER_HOUSE, 2);
    m68k_write16(self + 0x14, 55);
    m68k_write8(self + PENDING_ACTION, 4);
    assert(!callback(ORDER, 5) && m68k_read8(self + PENDING_ACTION) == 4);
    m68k_write8(self + PENDING_ACTION, 0xff);
    assert(!callback(ORDER, 5) && m68k_read8(self + ACTION) == 5);
    assert(m68k_read32(self + 0x16) == CODE + 0x70 && m68k_read32(self + 0x1a) == 0xffc1b0);
    assert(!m68k_read16(self + 0x14) && m68k_read16(self + 0x22) == 5);
    m68k_write32(self + DESTINATION, 0x12345678);
    assert(!callback(ORDER, 2) && m68k_read8(self + PENDING_ACTION) == 2);
    assert(m68k_read8(self + ACTION) == 5);
    assert(!callback(ORDER, -1) && m68k_read8(self + PENDING_ACTION) == 2);
    assert(!callback(ORDER, 15) && m68k_read8(self + ACTION) == 5);
    assert(!callback(ORDER, 10) && m68k_read8(self + ACTION) == 10);
    assert(!m68k_read32(self + DESTINATION) && m68k_read8(self + PENDING_ACTION) == 0xff);
    assert(!callback(ORDER, 2) && m68k_read8(self + ACTION) == 10);
    m68k_write8(self + ACTION, 13);
    assert(!callback(ORDER, 2) && m68k_read8(self + ACTION) == 13);
    m68k_write8(self + ACTION, 0);
    m68k_write8(self + HOUSE, 3);
    m68k_write16(INFO + 0x28, 3);
    assert(!callback(DEFAULT_ORDER, 0) && m68k_read8(self + ACTION) == 11);
    m68k_write8(self + OBJECT_TYPE, HARVESTER);
    assert(!callback(ORDER, 4) && m68k_read8(self + ACTION) == 4);
    m68k_write16(self + OBJECT_LINK, BUILDING_TAG);
    assert(!callback(ORDER, 5) && m68k_read16(self + OBJECT_LINK) == BUILDING_TAG);
    m68k_write8(building + OBJECT_TYPE, 12);
    assert(!callback(ORDER, 5) && !m68k_read16(self + OBJECT_LINK));
    m68k_write32(SP + 4, 0);
    assert(!run(SET_ACTION));

    setup_script(0xffc1e0);
    m68k_write32(CURRENT_TEAM, TEAM);
    assert(!callback(0x2eb66, 3) && m68k_read16(TEAM + 12) == 3);
    assert(m68k_read32(TEAM + 0x1e) == CODE + 0x80);
    m68k_write32(TEAM + 0x1e, CODE + 0x82);
    assert(!callback(0x2eb66, 3) && m68k_read32(TEAM + 0x1e) == CODE + 0x82);
    m68k_write16(TEAM + TEAM_DEFAULT, 2);
    assert(!callback(0x2ebb2, 0) && m68k_read16(TEAM + TEAM_ORDER) == 2);
    assert(m68k_read32(TEAM + 0x1e) == CODE + 0x70);
    assert(!callback(0x2ebb2, 0));
}

static void speeds(void) {
    prepare();
    assert(!callback(RATE, -1) && !m68k_read8(self + REQUESTED_SPEED));
    assert(callback(RATE, 256) == 12 && m68k_read8(self + REQUESTED_SPEED) == 255);
    assert(m68k_read8(self + SPEED_FRACTION) == 255);
    m68k_write16(self + OBJECT_FLAGS, 0x203);
    assert(callback(RATE, 128) == 4 && m68k_read8(self + REQUESTED_SPEED) == 96);
    m68k_write8(self + OBJECT_TYPE, 2);
    assert(callback(RATE, 128) == 1 && m68k_read8(self + SPEED_FRACTION) == 32);
    m68k_write8(self + SPEED_PROGRESS, 90);
    assert(!callback(0x44358, 0) && !m68k_read32(self + SPEED_FRACTION));
    m68k_write32(SP + 4, self);
    m68k_write16(SP + 8, 256);
    run(0x47f44);
    assert(!m68k_read32(self + SPEED_FRACTION));
}

static void steering(void) {
    prepare();
    m68k_write8(self + BODY_DIRECTION, 132);
    assert(callback(BEARING, 0) == 132);
    uint16_t heading = callback(BEARING, OTHER);
    assert(!callback(STEER, 0) && !m68k_read32(self + DESTINATION));
    assert(!callback(STEER, OTHER) && m68k_read8(self + BODY_GOAL) == heading);
    assert(m68k_read32(self + DESTINATION) == m68k_read32(other + POSITION));
    m68k_write32(other + POSITION, 0x20000800);
    assert(!callback(STEER, OTHER) && m68k_read8(self + BODY_GOAL) == heading);
    m68k_write16(INFO + 0x38, 0x8000);
    assert(!callback(STEER, OTHER) && m68k_read32(self + DESTINATION) == 0x20000800);
}

static void approach_tests(void) {
    prepare();
    assert(!callback(APPROACH, 0) && !m68k_read32(CTX));
    const uint32_t start = 0x11800a80;
    static const struct {
        int x, y, step_x, step_y, wait;
    } cases[] = {
        {0, 0, 0, 0, 0}, {64, 0, 64, 0, 0}, {65, 0, 16, 0, 2},
        {0, 127, 0, 16, 2}, {-50, -50, -16, -16, 2}, {40, 65, 16, 16, 2},
        {128, 0, 0, 0, 1}, {0, 3072, 0, 0, 3}
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        prepare();
        m68k_write32(CTX, CODE);
        m68k_write16(self + MOVE_TARGET, OTHER);
        m68k_write8(self + BODY_DIRECTION, i & 1 ? 255 : 0);
        m68k_write32(other + POSITION, start + cases[i].y * 65536 + cases[i].x);
        assert(callback(APPROACH, 0) == (cases[i].wait == 0));
        assert(m68k_read16(CTX - 2) == cases[i].wait);
        assert(m68k_read32(CTX) == (cases[i].wait ? CODE - 2 : CODE));
        assert(m68k_read32(self + POSITION) == start + cases[i].step_y * 65536 + cases[i].step_x);
    }
    for (int i = 11; i <= 13; ++i) {
        prepare();
        m68k_write16(self + MOVE_TARGET, BUILDING_TAG);
        m68k_write8(building + OBJECT_TYPE, i);
        uint32_t position = words(0x2e256, BUILDING_TAG, 0);
        uint32_t offset = i == 11 ? 0x00e000e0 : i == 12 ? 0x00800100 : 0;
        m68k_write32(self + POSITION, position + offset - 1);
        assert(callback(APPROACH, 0) == 1 && m68k_read32(self + POSITION) == position + offset);
    }
}

void order_tests(void) {
    orders();
    speeds();
    steering();
    approach_tests();
}
