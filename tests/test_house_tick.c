#include "unit_fixture.h"
#include "vdp.h"

enum {
    TICK = 0x2375c, NOW = 0xffc598, CURRENT = 0xffc204, FIRST = 0xffdc44,
    STOCK = 0xffc2a0, SCHEDULE = 0xffc0a2, STORAGE = 0xffc054,
    MONEY = HOUSE_BASE + HOUSE_CREDITS, TIMER = HOUSE_BASE + 46,
    SHIPMENT = HOUSE_BASE + 48, PORT = 0xffc17c, INCOMING = 0xffc260
};

static void setup(void) {
    prepare();
    vdp_reset();
    init_sprites();
    run(0x20608);
    run(0xb064);
    m68k_write16(0xffdc08, 1);
    m68k_write32(CURRENT, HOUSE_BASE);
    m68k_write32(0xffd4b4, building);
    m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
    m68k_write16(0xffc224, 111);
    m68k_write32(0xffe016, 0x123456);
    m68k_write8(0xa01b21, 0);
    m68k_write32(MONEY, 2000);
    m68k_write32(HOUSE_BASE + HOUSE_STORAGE, 3000);
    m68k_write16(SHIPMENT, -1);
    m68k_write16(0xffd318, 1);
    m68k_write32(0xffd31c, building);
    m68k_write16(building, 0);
    m68k_write8(building + OBJECT_TYPE, 11);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write8(building + HOUSE, 0);
    m68k_write16(building + HIT_POINTS, 100);
    m68k_write16(building + OBJECT_FLAGS, 3);
    for (int i = 0; i < 7; ++i) m68k_write32(FIRST - 4*i, 1000);
    for (int i = 0; i < 16; ++i) m68k_write16(SCHEDULE + 10*i, -1);
}

static void tick(unsigned time) {
    m68k_write32(NOW, time);
    run(TICK);
    assert(CPU.d[7] == 0xdead8887 && CPU.a[5] == 0xffb014 && !m68k_read16(0xffc148));
}

static void timeouts(void) {
    setup();
    m68k_write16(0xffc1a4, 2);
    m68k_write16(HOUSE_BASE + 2, 1);
    for (int i = 40; i <= 44; i += 2) m68k_write16(HOUSE_BASE + i, 2);
    tick(999);
    tick(1000);
    static const unsigned periods[] = {900, 0, 60, 600, 5, 60, 1800};
    for (int i = 0; i < 7; ++i) assert(m68k_read32(FIRST - 4*i) == 1000 + periods[i]);
    assert(!m68k_read16(HOUSE_BASE + 2) && m68k_read16(0xffc1a4) == 1);
    for (int i = 40; i <= 44; i += 2) assert(m68k_read16(HOUSE_BASE + i) == 1);
    tick(1001);
    assert(m68k_read32(FIRST - 4) == 11801);
    tick(1060);
    assert(!m68k_read16(0xffc1a4));
    setup();
    m68k_write16(0xffc02c, 1);
    tick(UINT32_MAX);
    assert(m68k_read32(FIRST) == 899 && m68k_read32(FIRST - 8) == 59);
    assert(m68k_read32(FIRST - 4) == 1000 && m68k_read32(FIRST - 12) == 1000);
    setup();
    m68k_write16(0xffdc08, 2);
    m68k_write32(CURRENT, HOUSE_BASE + 70);
    m68k_write32(MONEY + 70, 1200);
    m68k_write32(HOUSE_BASE + HOUSE_STORAGE + 70, 900);
    tick(0);
    assert(m68k_read32(MONEY + 70) == 900);
    for (int amount = 0; amount <= 1200; amount += 1200) {
        setup();
        m68k_write32(STORAGE, 1500);
        m68k_write32(HOUSE_BASE + HOUSE_STORAGE, 500);
        m68k_write32(MONEY, amount ? 1800 : 0);
        m68k_write32(FIRST - 4, 0);
        m68k_write16(HOUSE_BASE + 28, 64);
        tick(1);
        assert(m68k_read32(MONEY) == (amount ? 1497 : 0));
    }
}

static void limits(void) {
    setup();
    unsigned hp = m68k_read16(m68k_read32(BUILDING_TYPES + 4*11) + MAX_HIT_POINTS);
    m68k_write16(building + HIT_POINTS, hp);
    m68k_write16(HOUSE_BASE + 26, 10);
    m68k_write16(HOUSE_BASE + 28, 100);
    words(0x10594, 0, 0);
    assert(m68k_read16(building + 94) == hp / 2);
    assert(m68k_read16(building + HIT_POINTS) == hp - (hp - hp/2)/8 - 1);
    m68k_write16(HOUSE_BASE + 26, 100);
    words(0x10594, 0, 0);
    assert(m68k_read16(building + 94) == hp);
}

static void shipments(void) {
    for (int i = 0; i < 5; ++i) {
        setup();
        m68k_write16(PORT, i ? -1 : 0);
        m68k_write16(SHIPMENT, 42);
        m68k_write16(TIMER, 2);
        m68k_write32(FIRST - 8, 0);
        if (i == 2) m68k_write8(building + LINKED_UNIT, 3);
        if (i == 3) m68k_write32(0xffde58, 0);
        if (i == 4) m68k_write8(building + OBJECT_TYPE, 10);
        tick(0);
        assert(m68k_read16(TIMER) == 1);
        tick(1);
        tick(60);
        if (i <= 1) {
            assert(m68k_read16(SHIPMENT) == 65535);
            assert(m68k_read8(m68k_read32(INCOMING) + LINKED_UNIT) == 42);
            assert(m68k_read16(TIMER) == m68k_read16(0x6c760));
        } else assert(m68k_read16(TIMER) == 1 && m68k_read16(SHIPMENT) == 42);
    }
}

static void scheduled(void) {
    for (int i = 0; i < 4; ++i) {
        setup();
        m68k_write16(SCHEDULE, 1);
        m68k_write16(SCHEDULE + 4, 2);
        m68k_write16(SCHEDULE + 6, 7);
        m68k_write16(SCHEDULE + 8, i == 1);
        m68k_write32(FIRST - 12, 0);
        m68k_write8(self + HOUSE, i == 3 ? 4 : 0);
        m68k_write8(self + OBJECT_TYPE, 3);
        if (i == 3) m68k_write8(m68k_read32(0x4aa16) + 3, 10);
        if (i == 2) m68k_write32(0xffde58, 0);
        m68k_write32(0xffdbdc, 0xffd720);
        tick(0);
        assert(m68k_read16(SCHEDULE + 4) == 1);
        tick(600);
        if (i == 0) assert(m68k_read16(SCHEDULE) == 65535);
        if (i == 1) assert(m68k_read16(SCHEDULE + 4) == 7);
        if (i == 2) assert(m68k_read16(SCHEDULE + 4) == 1);
        if (i == 3) assert(m68k_read16(SCHEDULE + 4) == 10);
    }
    /* $23942 fixes D4 at seven, so enter the ground path with
     * a prepared map cell and an explicit ground strategy. */
    setup();
    CPU.a[7] = SP;
    CPU.a[4] = self;
    CPU.d[4] = 0;
    CPU.d[3] = 16*64 + 24;
    m68k_write8(self + OBJECT_TYPE, 3);
    m68k_write16(MAP_CELLS + 4*CPU.d[3], 127);
    uint32_t pc = 0x23968;
    for (unsigned n = 0; pc != 0x239fa; ++n) {
        assert(n < 20000);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP);
}

void house_tick_tests(void) {
    timeouts();
    limits();
    shipments();
    scheduled();
}
