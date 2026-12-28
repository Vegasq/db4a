/* Exercise the per-unit scheduler through actual guest call boundaries. */
#include "unit_fixture.h"

enum {
    TICK = 0x43784, NOW = 0xffc598, DUE = 0xffde98, LIST = 0xffdcc0, COUNT = 0xffdcbc,
    BUDGET = 0xffc200, IP = 0x16, DELAY = 0x14, PROGRAM = 0xff7300,
    FRAME = 0x73, FRAME_DELAY = 0x76, HOME = 17*64 + 10, STEP = 0xfffffe
};

static void scene(unsigned type) {
    prepare();
    init_sprites();
    run(0xb064);
    run(0x20608);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write16(COUNT, 1);
    m68k_write32(LIST, self);
    m68k_write32(LIST + 4, other);
    m68k_write8(self + OBJECT_TYPE, type);
    m68k_write8(other + OBJECT_TYPE, 2);
    m68k_write16(self + HIT_POINTS, 25);
    m68k_write16(self + OBJECT_FLAGS2, 1);
    m68k_write16(other + OBJECT_FLAGS2, 1);
    m68k_write8(self + PENDING_ACTION, 255);
    m68k_write8(other + PENDING_ACTION, 255);
    m68k_write16(MAP_CELLS + 4*HOME, 127);
    m68k_write16(0xffc224, 111);
}

static void tick(uint32_t time) {
    m68k_write32(NOW, time);
    assert(!run(TICK));
    assert(CPU.d[7] == 0xdead8887 && CPU.a[6] == 0xffb018);
}

static void timers(void) {
    static const unsigned interval[] = {3, 2, 20, 5, 5, 60};
    prepare();
    tick(100);
    tick(101);
    for (unsigned i = 0; i < 6; ++i)
        assert(m68k_read32(DUE - 4*i) == 100 + interval[i]);
    tick(102);
    assert(m68k_read32(DUE - 4) == 104);
    tick(UINT32_MAX);
    for (unsigned i = 0; i < 6; ++i)
        assert(m68k_read32(DUE - 4*i) == (i < 3 ? interval[i] - 1 : 100 + interval[i]));
    for (unsigned i = 0; i < 6; ++i) m68k_write32(DUE - 4*i, UINT32_MAX);
    tick(0);
    for (unsigned i = 0; i < 6; ++i)
        assert(m68k_read32(DUE - 4*i) == (i < 3 ? UINT32_MAX : interval[i]));
}

static void program(unsigned type, unsigned ip) {
    scene(type);
    m68k_write32(self + IP, ip);
    m68k_write32(self + IP + 4, INFO);
    m68k_write32(INFO + 4, PROGRAM);
    m68k_write32(INFO + 16, 0xfed20);
    m68k_write8(self + IP + 11, 15);
    m68k_write16(self + IP + 22 + 30, 40);
}

static void scripts(void) {
    /* PC $04E1F8 is an actual UNIT[16] instruction. The callback
     * stores the delay before the budget and delay are tested again. */
    program(7, 0x4e1f8);
    tick(0);
    assert(m68k_read16(self + DELAY) == 8 && m68k_read16(BUDGET) == 14);
    assert(m68k_read16(self + IP + 8) == 8);
    tick(1);
    assert(m68k_read16(self + DELAY) == 8);
    tick(5);
    assert(m68k_read16(self + DELAY) == 7);
    for (int mode = 0; mode < 3; ++mode) {
        program(mode == 2 ? 6 : 7, PROGRAM);
        if (mode == 1) m68k_write16(0xffe3c0, 17*32);
        /* A sequence of jump instructions, each targeting the next word. */
        for (int i = 0; i < 50; ++i) m68k_write16(PROGRAM + 2*i, 0x8001 + i);
        tick(0);
        assert(m68k_read16(BUDGET) == 0xfffe);
        assert(m68k_read32(self + IP) == PROGRAM + (mode ? 98 : 34));
    }
    program(7, PROGRAM);
    m68k_write16(PROGRAM, 0x5200);
    tick(0);
    assert(!m68k_read32(self + IP) && m68k_read16(BUDGET) == 15);
}

static void traversal(void) {
    for (unsigned n = 0; n < 3; ++n) {
        scene(26);
        m68k_write16(self + OBJECT_FLAGS2, 0x201);
        m68k_write16(0xffc348, !!n);
        m68k_write16(COUNT, n == 2 ? 2 : 1);
        m68k_write32(SCRIPT_OBJECT, 0);
        tick(1);
        assert(m68k_read32(SCRIPT_OBJECT) == (n == 0 ? self : n == 1 ? 0 : other));
        assert(m68k_read16(self + OBJECT_FLAGS2) == (n ? 0x201 : 1));
    }
    scene(2);
    m68k_write16(0xffc148, 1);
    m68k_write16(self + OBJECT_FLAGS, 7);
    m68k_write16(COUNT, 2);
    m68k_write16(0xffc02c, 1);
    m68k_write32(SCRIPT_OBJECT, 0);
    tick(1);
    assert(m68k_read32(CURRENT_UNIT) == self && !m68k_read32(SCRIPT_OBJECT));
    for (unsigned type = 3; type <= 5; type += 2) {
        scene(type);
        m68k_write8(self + HOUSE, 3);
        tick(0);
        assert(m68k_read8(self + ACTION) == 11);
    }
}

static void target(void) {
    for (int i = 0; i < 3; ++i) {
        scene(i ? 23 : 9);
        m68k_write8(self + FIRE_DELAY, 2);
        m68k_write16(self + ATTACK_TARGET, UNIT_TAG | 2);
        m68k_write8(other + OBJECT_TYPE, i == 1 ? 1 : 7);
        m68k_write32(self + DESTINATION, 0x11800c80);
        m68k_write16(self + OBJECT_FLAGS2, 0x41);
        tick(0);
        assert(m68k_read8(self + FIRE_DELAY) == 1);
        assert(!(m68k_read16(self + OBJECT_FLAGS2) & 64));
    }
}

static void frames(void) {
    scene(2);
    m68k_write8(self + SPEED, 1);
    m68k_write8(self + FRAME, 63);
    tick(0);
    assert(m68k_read8(self + FRAME) == 64);
    uint16_t delay = m68k_read16(self + FRAME_DELAY);
    assert(delay == m68k_read16(m68k_read32(UNIT_TYPES + 8) + 64) / 5);
    tick(5);
    assert(m68k_read16(self + FRAME_DELAY) == delay - 1);
    for (unsigned n = 0; n < 4; ++n) {
        scene(HARVESTER);
        m68k_write8(self + ACTION, n == 3 ? 1 : 5);
        m68k_write16(self + ATTACK_TARGET, 0xf500);
        m68k_write8(self + FRAME, n ? 2 : 0);
        m68k_write16(MAP_CELLS + 4*HOME, n == 0 ? 64 : n == 1 ? 68 : 127);
        tick(0);
        assert(m68k_read16(self + FRAME_DELAY) == (n < 2));
        assert(m68k_read8(self + FRAME) == (n == 0 ? 1 : n == 1 ? 0 : 2));
    }
}
static void delayed_actions(void) {
    for (unsigned i = 0; i <= 2; ++i) {
        scene(i == 0 ? 2 : i == 1 ? 17 : 11);
        m68k_write16(self + OBJECT_FLAGS2, i ? 0x81 : 0x801);
        m68k_write16(self + 0x10, 0xf500);
        m68k_write8(self + 15, 1);
        m68k_write16(STEP, 1);
        tick(0);
        assert(!(m68k_read16(self + OBJECT_FLAGS2) & 0x880));
        if (i == 1) assert(last_sound == 47);
        if (i == 2) assert(m68k_read8(self + ACTION) == 10);
    }
    scene(2);
    m68k_write8(self + PENDING_ACTION, 3);
    tick(0);
    assert(m68k_read8(self + PENDING_ACTION) == 255 && m68k_read8(self + ACTION) == 3);
}

void unit_tick_tests(void) {
    timers();
    scripts();
    traversal();
    target();
    frames();
    delayed_actions();
}
