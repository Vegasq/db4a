#include "unit_fixture.h"

enum { HERE = 17*64 + 10, THERE = 20*64 + 14, CELL = 0xffc240, BUTTON = 0xffbf2b,
       ACTIVE = 0xffc578, LAST = 0xffc57c, ARMED = 0xffdc4c, ORDER = 0xffc190,
       MODE = 0xffc264, PRODUCT = 0x52, SELECTED = 0x8000, READY = 0x2000 };

static void scene(void) {
    prepare();
    init_sprites();
    run(0xb064);
    run(0x20608);
    run(0x9c2a);
    m68k_write16(0xffbea2, 64);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write32(0xffd4b4, building);
    m68k_write16(HOUSE_BASE + 8, 90);
    m68k_write16(0xffc224, 111);
    m68k_write16(0xffc230, 126);
    m68k_write16(0xffc234, 33);
    m68k_write16(0xffbf18, 0x8300);
    m68k_write16(0xffbf60, 0x8310);
    m68k_write16(self + 16, 0x8320);
    m68k_write16(other + 16, 0x8330);
    m68k_write8(self + HOUSE, 0);
    m68k_write8(other + HOUSE, 1);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write16(building + HIT_POINTS, 100);
    m68k_write16(CELL, HERE);
    m68k_write16(MODE, 4);
    for (int y = -1; y <= 4; ++y)
        for (int x = -1; x <= 5; ++x) m68k_write16(MAP_CELLS + 4*(HERE + y*64+x), 126);
}

static void select_unit(unsigned type, unsigned flags) {
    m68k_write32(SELECTED_UNIT, self);
    m68k_write8(self + OBJECT_TYPE, type);
    m68k_write16(self + OBJECT_FLAGS2, SELECTED | flags);
}

static void activate(unsigned type, unsigned flags) {
    m68k_write32(ACTIVE, building);
    m68k_write8(building + OBJECT_TYPE, type);
    m68k_write16(building + OBJECT_FLAGS2, SELECTED | flags);
}

static uint16_t button(unsigned key) {
    m68k_write8(BUTTON, key);
    return run(0x27b4c);
}

static void idle(void) {
    scene();
    assert(!button(0));
    for (int i = 0; i < 3; ++i) {
        select_unit(i ? 7 : 6, 0);
        m68k_write8(self + HOUSE, i == 2);
        assert(!button(0) && m68k_read32(0xffbf5a) == m68k_read32(self + POSITION));
    }
    m68k_write32(SELECTED_UNIT, 0);
    activate(2, 128);
    m68k_write16(ARMED, 1);
    assert(!button(0) && m68k_read16(0xffbf62) == 5);
    m68k_write8(building + HOUSE, 1);
    assert(!button(0));
    m68k_write8(building + HOUSE, 0);
    activate(8, READY);
    m68k_write16(building + PRODUCT, 9);
    button(0);
    m68k_write16(building + PRODUCT, 1);
    button(0);
    assert(m68k_read32(0xffe002) == 0x608e);
}

static void cancel(void) {
    scene();
    activate(8, READY);
    assert(!button('B') && !m68k_read32(ACTIVE));
    activate(4, READY);
    assert(!button('B') && m68k_read32(ACTIVE) == building);
    activate(8, 0);
    m68k_write16(building + PRODUCT, 9);
    m68k_write16(0xffc724, 1);
    assert(!button('B') && last_sound == 47);
    m68k_write16(0xffc724, 0);
    assert(!button('B') && last_sound == 13);
    assert(m68k_read16(building + OBJECT_FLAGS2) & 0x4000);
    scene();
    activate(4, 0);
    m68k_write32(0xffde58, 0);
    m68k_write16(building + PRODUCT, 15);
    assert(!button('B') && last_sound == 47);
    activate(2, 128);
    m68k_write16(ARMED, 1);
    assert(!button('B') && !m68k_read16(ARMED));
    uint32_t yard = m68k_read32(BUILDING_TABLE + 4);
    m68k_write32(LAST, yard);
    m68k_write8(building + HOUSE, 1);
    button('B');
    assert(m68k_read32(ACTIVE) == yard && m68k_read16(yard + OBJECT_FLAGS2) == SELECTED);
    activate(9, 0);
    select_unit(11, 128);
    button('B');
    select_unit(7, 0);
    assert(!button('B') && !m68k_read32(SELECTED_UNIT) && m68k_read32(ACTIVE) == yard);
}

static void buildings(void) {
    for (unsigned i = 0; i < 2; ++i) {
        scene();
        unsigned kind = i ? 2 : 11;
        m68k_write8(m68k_read32(0x4a9f2) + kind, 1);
        m68k_write8(building + OBJECT_TYPE, 8);
        m68k_write16(building + PRODUCT, kind);
        occupy(HERE, 32, 1);
        m68k_write32(ACTIVE, m68k_read32(BUILDING_TABLE + 4));
        select_unit(7, 0);
        m68k_write8(self + HOUSE, 2);
        assert(!button('A') && !m68k_read32(SELECTED_UNIT));
        assert(m68k_read32(ACTIVE) == building && m68k_read32(LAST) == building);
        assert(m68k_read16(building + PRODUCT) == 1);
        m68k_write16(building + OBJECT_FLAGS2, 0);
        assert(!button('A') && m68k_read16(building + OBJECT_FLAGS2) == SELECTED);
        m68k_write8(building + HOUSE, 1);
        assert(!button('A'));
    }
    scene();
    activate(2, 128);
    occupy(HERE, 32, 1);
    assert(!button('A') && m68k_read16(ARMED));
    occupy(HERE, 32, 2);
    m68k_write16(HOUSE_BASE + OBJECT_FLAGS, 3);
    m68k_write32(CURRENT_BUILDING, building);
    button('A');
    assert(!m68k_read16(ARMED) && !m68k_read16(0xffc1a8));
    scene();
    activate(8, READY);
    occupy(HERE, 32, 2);
    m68k_write16(building + PRODUCT, 9);
    assert(!button('A') && last_sound == 47);
    for (unsigned i = 0; i < 3; ++i) {
        scene();
        activate(8, READY);
        unsigned kind = (unsigned[]){9, 2, 11}[i];
        uint32_t next = m68k_read32(BUILDING_TABLE + 4);
        m68k_write8(building + LINKED_UNIT, 1);
        m68k_write16(building + PRODUCT, kind);
        m68k_write8(next + OBJECT_TYPE, kind);
        m68k_write16(next, 1);
        assert(button('A') && m68k_read32(0xffc174) == next);
        assert(m68k_read16(building + PRODUCT) == (i ? 1 : 9));
    }
}

static void targets(void) {
    scene();
    activate(9, 0);
    assert(!button('A') && m68k_read32(ACTIVE) == building);
    m68k_write16(building + OBJECT_FLAGS2, 0);
    m68k_write32(SELECTED_UNIT, self);
    occupy(HERE, 32, 1);
    assert(!button('A') && m68k_read16(building + OBJECT_FLAGS2) == SELECTED);
    for (int i = 0; i < 2; ++i) {
        scene();
        unsigned kind = i ? 2 : 7;
        m68k_write8(self + OBJECT_TYPE, kind);
        occupy(HERE, 16, 2);
        assert(!button('A') && m68k_read32(SELECTED_UNIT) == self);
        assert(m68k_read16(self + OBJECT_FLAGS2) & 0x2000);
        m68k_write16(CELL, THERE);
        occupy(THERE, 16, 3);
        if (i) m68k_write8(other + HOUSE, 0);
        assert(button('A') && m68k_read16(ORDER) == i);
    }
    scene();
    select_unit(7, 0);
    m68k_write8(self + HOUSE, 1);
    m68k_write8(other + HOUSE, 0);
    occupy(HERE, 16, 3);
    button('A');
    assert(m68k_read32(SELECTED_UNIT) == other && m68k_read16(other + OBJECT_FLAGS2) == 0xa000);
    scene();
    select_unit(6, 0);
    m68k_write8(MAP_CELLS + 4*HERE, 192);
    button('A');
    assert(!m68k_read32(SELECTED_UNIT));
    occupy(HERE, 16, 2);
    button('A');
    assert(!m68k_read32(SELECTED_UNIT));
    scene();
    activate(9, 0);
    m68k_write16(building + OBJECT_FLAGS2, 0);
    occupy(HERE, 16, 2);
    button('A');
    assert(m68k_read32(SELECTED_UNIT) == self);
    activate(9, 0);
    m68k_write8(building + HOUSE, 1);
    m68k_write32(LAST, m68k_read32(BUILDING_TABLE + 4));
    occupy(HERE, 0, 0);
    button('A');
    assert(m68k_read32(ACTIVE) == m68k_read32(LAST));
}

static void orders(void) {
    for (unsigned i = 0; i < 3; ++i) {
        scene();
        select_unit(16, 0);
        m68k_write16(MAP_CELLS + 4*HERE, (unsigned[]){64, 68, 127}[i]);
        if (!i) m68k_write16(MAP_CELLS + 4*(HERE+1), 68);
        assert(button('A') && m68k_read16(ORDER) == (i == 2 ? 1 : 5));
    }
    for (int i = 0; i < 3; ++i) {
        scene();
        select_unit(17, 0);
        occupy(HERE, 16, 2);
        if (i == 1) m68k_write16(MAP_CELLS + 4*HERE, 127);
        if (i == 2) m68k_write16(CELL, THERE);
        button('A');
        assert(m68k_read16(ORDER) == (i == 2 ? 1 : 7));
        assert(m68k_read8(MAP_CELLS + 4*HERE + 3) == 2);
        assert(!!(m68k_read16(self + OBJECT_FLAGS2) & 128) == !i);
    }
    for (unsigned i = 0; i < 4; ++i) {
        scene();
        select_unit(11, i == 1 ? 128 : 0);
        if (i < 2) occupy(HERE, 16, 2);
        else m68k_write16(MAP_CELLS + 4*HERE, i == 2 ? 208 : 34);
        assert(button('A') && m68k_read16(ORDER) == (i < 2 ? 3 : 0));
    }
    for (int i = 0; i < 3; ++i) {
        scene();
        select_unit(7, 0);
        occupy(HERE, 32, 1);
        m68k_write8(building + OBJECT_TYPE, 13);
        if (i) m68k_write8(building + LINKED_UNIT, 1);
        if (i == 2) m68k_write8(building + HOUSE, 1);
        button('A');
    }
}

/* The earlier friendly-unit filter clears A3 at $27F58. Exercise
 * the retained follow/target branch with a direct continuation. */
static void follow(unsigned move) {
    scene();
    select_unit(7, 0);
    m68k_write8(other + HOUSE, 0);
    m68k_write8(other + ACTION, move);
    m68k_write16(other + MOVE_TARGET, tile_ref(THERE));
    CPU.a[2] = self;
    CPU.a[3] = other;
    CPU.d[4] = 0;
    CPU.a[7] = SP;
    uint32_t pc = 0x2807c;
    for (unsigned i = 0; pc != 0x287ce; ++i) {
        assert(i < 20000);
        pc = unit_test_step(pc);
    }
    assert(!m68k_read32(SELECTED_UNIT));
    assert(CPU.a[7] == SP);
}

/* Repeat Start after dismissing the secondary screen. */
static void pause_menu(void) {
    scene();
    m68k_write8(BUTTON, 'S');
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    uint32_t pc = 0x27b4c;
    unsigned visits = 0;
    for (int i = 0; pc != BACK; ++i) {
        assert(i < 100);
        if (pc == 0x20da2 || pc == 0x215bc) {
            CPU.d[0] = pc == 0x20da2 ? 3 : visits++;
            pc = m68k_read32(CPU.a[7]);
            CPU.a[7] += 4;
        } else pc = unit_test_step(pc);
    }
    assert(visits == 2 && m68k_read16(0xffc14c) == 1 && CPU.a[7] == SP + 4);
}

void mission_command_tests(void) {
    idle();
    cancel();
    buildings();
    targets();
    orders();
    follow(0);
    follow(1);
    pause_menu();

    /* From the staged pad byte through $E260 and the order queue,
     * then transfer the next button and refresh both panel rows. */
    scene();
    select_unit(7, 0);
    m68k_write16(CELL, THERE);
    m68k_write16(BUTTON - 1, 0x4241);
    m68k_write8(0xffbe9c, 0);
    run(0x4c88);
    assert(m68k_read16(self + MOVE_TARGET) == tile_ref(THERE));
    assert(m68k_read16(BUTTON - 1) == 'B' && m68k_read16(ORDER) == 65535);
    assert(!m68k_read32(SELECTED_UNIT));
}
