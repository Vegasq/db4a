#include "unit_fixture.h"

enum {
    FOCUS = 0xffc248, TITLE = 0xffc030, CELL = 32*64 + 18, ACTIVE = 0xffc578,
    PRODUCT = 0x52, TIME_LEFT = 0x56, LOCKED = 0xffc724, VISIBLE = 0x8000
};

static void home(unsigned kind, unsigned flags) {
    prepare();
    init_sprites();
    run(0x9c2a);
    occupy(CELL, 32, 1);
    m68k_write32(ACTIVE, building);
    m68k_write8(building + OBJECT_TYPE, kind);
    m68k_write16(building + OBJECT_FLAGS2, VISIBLE | flags);
    m68k_write16(building + HIT_POINTS, 100);
    m68k_write16(building + PRODUCT, 3);
    m68k_write8(building + LINKED_UNIT, 1);
    m68k_write16(FOCUS, CELL);
    m68k_write16(self + 0x5a, 70);
    m68k_write8(self + OBJECT_TYPE, 6);
}

static void status(unsigned expect) {
    assert((uint16_t)run(0x12144) == expect && m68k_read16(TITLE) == expect);
}

static void messages(void) {
    home(8, 0x4000);
    m68k_write16(FOCUS, CELL - 1);
    status(0);
    m68k_write16(FOCUS, CELL);
    status(38);
    assert(m68k_read16(building + OBJECT_FLAGS2) == 0xa000);
    m68k_write8(building + OBJECT_TYPE, 5);
    status(39);
    m68k_write16(building + TIME_LEFT, 0x0900);
    status(46);
    m68k_write16(building + OBJECT_FLAGS, 0x4001);
    status(40);
    m68k_write8(building + LINKED_UNIT, 255);
    status(41);
    m68k_write16(building + OBJECT_FLAGS2, 2);
    status(144);
    m68k_write8(building + OBJECT_TYPE, 2);
    status(41 + m68k_read16(0x6c764));
    m68k_write8(building + OBJECT_TYPE, 9);
    status(0);
}

static void factories(void) {
    for (int i = 0; i < 2; ++i) {
        home(i ? 8 : 5, 0x4000);
        m68k_write16(building + TIME_LEFT, 0x0301);
        m68k_write16(building + 0x4c, 1);
        m68k_write8(m68k_read32(BUILDING_TABLE + 4) + OBJECT_TYPE, 10);
        m68k_write16(FOCUS, 74);
        run(0x294be);
        assert(m68k_read16(building + PRODUCT) == (i ? 10 : 6));
        assert(m68k_read16(FOCUS) == 74 && m68k_read16(TITLE) == 46);
        home(5, 2 | i*256);
        m68k_write8(building + 0x55, 13);
        run(0x294be);
        home(5, 0);
        m68k_write16(0xffc728, i);
        m68k_write16(building + PRODUCT, -1);
        run(0x294be);
        assert(!!m68k_read16(LOCKED) == !i);
    }
    for (int i = 0; i < 3; i++) {
        home(8, 256);
        m68k_write16(building + PRODUCT, (unsigned[]){1, 14, 2}[i]);
        run(0x294be);
        assert(!!m68k_read16(LOCKED) == (i == 2));
    }
    home(9, 0);
    m68k_write16(building + 0x4c, 1);
    run(0x294be);
    assert(m68k_read8(building + LINKED_UNIT) == 255);
    run(0x294be);
    /* A yard cannot also be a starport. LSR.W #8 cannot yield a
     * negative timer. Check the spare branches from their own PCs. */
    assert(unit_test_step(0x29606) == 0x2963c);
    CPU.d[3] = 2;
    CPU.d[4] = 0xffff;
    CPU.a[1] = UNIT_TYPES;
    CPU.a[7] = SP;
    assert(unit_test_step(0x296f4) == 0x2971a);
    uint32_t pc = 0x2971a;
    for (int i = 0; pc != 0x299dc; ++i) {
        assert(i < 100);
        pc = unit_test_step(pc);
    }
}

static void properties(void) {
    for (int kind = 2; kind <= 18; ++kind) {
        home(kind, 0);
        m68k_write16(HOUSE_BASE + 48, -1);
        run(0x294be);
        m68k_write16(HOUSE_BASE + 26, 100);
        m68k_write16(HOUSE_BASE + 28, 170);
        m68k_write16(HOUSE_BASE + 46, 2);
        m68k_write16(HOUSE_BASE + 48, 3);
        m68k_write32(HOUSE_BASE + HOUSE_CREDITS, 100000);
        m68k_write32(HOUSE_BASE + HOUSE_STORAGE, 197649);
        m68k_write16(building + TIME_LEFT, 12);
        m68k_write8(building + LINKED_UNIT, 255);
        run(0x294be);
    }
    home(2, 0);
    m68k_write8(building + HOUSE, 1);
    run(0x294be);
    m68k_write16(PLAYER_HOUSE, 1);
    m68k_write16(building + 0x4e, 1);
    run(0x294be);
    assert(m68k_read16(LOCKED));
}

static void occupants(void) {
    home(2, 0);
    m68k_write16(building + OBJECT_FLAGS2, 0);
    run(0x294be);
    m68k_write32(SELECTED_UNIT, self);
    run(0x294be);
    m68k_write32(ACTIVE, 0);
    m68k_write16(self + OBJECT_FLAGS2, VISIBLE);
    run(0x294be);
    m68k_write16(self + HIT_POINTS, 40);
    m68k_write8(self + HOUSE, 3);
    for (int i = 0; i < 3; ++i) {
        m68k_write8(self + OBJECT_TYPE, (unsigned[]){3, 7, 25}[i]);
        run(0x294be);
    }
    m68k_write8(self + HOUSE, 0);
    m68k_write8(self + OBJECT_TYPE, 16);
    m68k_write8(self + 0x5e, 99);
    run(0x294be);
}

void hud_status_tests(void) {
    messages();
    factories();
    properties();
    occupants();
}
