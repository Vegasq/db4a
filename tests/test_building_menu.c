#include "unit_fixture.h"

enum { MODE = 0xffc614, ACTIVE = 0xffc578, PRODUCT = 0x52, PENDING = 0xffbf2a };

static void grid(bool yard, bool enabled) {
    prepare();
    unsigned limit = yard ? 19 : 27, table = yard ? BUILDING_TYPES : UNIT_TYPES;
    m68k_write8(MODE, yard);
    m68k_write8(0xffbfb4, enabled);
    m68k_write8(0xffbfb5, enabled);
    uint8_t choices[18] = {255, 3, limit, 17, 1, 254, 5, 11, 2, 9, 12, 3, 8, 128, 137, 255, 255, 7};
    /* Stable insertion sort as an independent check. */
    int order[18];
    for (int i = 0; i < 18; ++i) {
        unsigned kind = choices[i];
        m68k_write8(CTX + i, kind);
        int key = kind > limit ? 9999 : kind == limit ? 127 :
            (int8_t)m68k_read8(m68k_read32(table + 4*kind) + 32);
        int j = i;
        while (j && order[j-1] > key) {
            order[j] = order[j-1];
            choices[j] = choices[j-1];
            --j;
        }
        order[j] = key;
        choices[j] = kind;
    }
    m68k_write32(SP + 4, CTX);
    run(0x28df6);
    assert(m68k_read8(CTX) == 255);
    assert(m68k_read8(CTX + 1) == (enabled ? 254 : 252));
    assert(m68k_read8(CTX + 2) == (enabled ? 253 : 251));
    for (int i = 0; i < 15; ++i)
        assert(m68k_read8(CTX + 3 + i) == (choices[i] > limit ? 128 : choices[i]));
}

static void setup(unsigned kind, unsigned flags, bool available) {
    prepare();
    init_sprites();
    run(0x9c2a);
    if (available) {
        run(0xb064);
        run(0x20608);
        m68k_write16(0xffbea2, 64);
        m68k_write32(0xffd4b4, building);
        m68k_write32(0xffde58, m68k_read32(UNIT_TABLE));
        m68k_write16(HOUSE_BASE + 8, 90);
    }
    m68k_write16(0xffc050, 7);
    m68k_write32(ACTIVE, building);
    m68k_write8(building + OBJECT_TYPE, kind);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write16(building + OBJECT_FLAGS2, flags);
    m68k_write16(building + HIT_POINTS, 100);
    m68k_write16(building + PRODUCT, 1);
    m68k_write16(PENDING, 0x4141);
}

/* Drive the choice at the two modal call sites. This also lets us
 * exercise refusal paths for commands hidden on a real panel. */
static void choose(int selection) {
    CPU.a[7] = SP;
    m68k_write32(SP, BACK);
    uint32_t pc = 0x28f38;
    unsigned calls = 0;
    for (int i = 0; pc != BACK; ++i) {
        assert(i < 50000);
        if (pc == 0x287d8 || pc == 0x28a14) {
            assert(++calls == 1);
            pc = m68k_read32(CPU.a[7]);
            CPU.a[7] += 4;
            CPU.d[0] = selection;
        } else pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP + 4 && !m68k_read16(PENDING));
}

static void factory(bool yard) {
    unsigned kind = yard ? 8 : 4, product = yard ? 9 : 15;
    setup(kind, 0x1000, true);
    choose(product);
    assert(last_sound == 13 && m68k_read16(building + PRODUCT) == product);
    assert((m68k_read16(building + OBJECT_FLAGS2) & 0x5000) == 0x4000);
    setup(kind, 0, false);
    choose(product);
    assert(last_sound == 47);
    setup(kind, 0, true);
    choose(yard ? 19 : 27);
    assert(last_sound == 12 && m68k_read8(building + 0x55) == 100);
    assert(m68k_read16(building + OBJECT_FLAGS2) & 2);
    setup(kind, 0x4000, true);
    choose(-3);
    assert(!(m68k_read16(building + OBJECT_FLAGS2) & 0x4000));
}

void building_menu_tests(void) {
    prepare();
    assert(!run(0x28f38));
    run(0x28d7a);
    assert(m68k_read32(0xffbf1a) == 0x00180018 && m68k_read32(0xffbf1e) == 0x012800c8);
    for (int i = 0; i < 2; ++i) {
        grid(i, false);
        grid(i, true);
        factory(i);
    }
    setup(8, 0x2000, false);
    m68k_write8(building + LINKED_UNIT, 1);
    choose(1);
    assert(m68k_read32(0xffe002) == 0x608e && !m68k_read32(0xffbf1a));
    setup(8, 2, true);
    choose(19);
    assert(!m68k_read8(building + 0x55));
    for (int i = 0; i < 4; ++i) {
        unsigned kind = (unsigned[]){2, 4, 8, 9}[i];
        setup(kind, 0, false);
        choose(-2);
        assert((m68k_read16(building + OBJECT_FLAGS) & 0x2000) && m68k_read16(building + 16));
        choose(-3);
        assert(!(m68k_read16(building + OBJECT_FLAGS) & 0x2000));
        m68k_write16(building + HIT_POINTS, 2000);
        choose(-2);
        assert(!(m68k_read16(building + OBJECT_FLAGS) & 0x2000));
    }
    setup(2, 0, false);
    m68k_write16(building + 0x4e, 1);
    choose(1);
    assert(!(m68k_read16(building + OBJECT_FLAGS2) & 128));
    m68k_write16(building + 0x4e, 0);
    choose(1);
    assert(m68k_read16(building + OBJECT_FLAGS2) & 128);
    setup(11, 0, false);
    choose(0);
    setup(1, 0, false);
    choose(0);
    m68k_write8(building + HOUSE, 1);
    run(0x28f38);
}
