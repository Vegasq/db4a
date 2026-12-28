/* $D656. Isolate the building visual and status pass from its list walker. */
#include "unit_fixture.h"
#include "vdp.h"

enum {
    UPDATE = 0xd656, PULSE = 0xffd4b8, FLAG_TIME = 0xffd54c, FRAME = 15,
    HOME = 3*64 + 4, COUNT = 0xffdbee, OTHER = 0xffdbec, LATCH = 0xffc868
};

static void scene(unsigned type) {
    prepare();
    init_sprites();
    vdp_reset();
    m68k_write32(CURRENT_BUILDING, building);
    m68k_write32(BUILDING_TYPE_INFO, INFO);
    m68k_write8(building + OBJECT_TYPE, type);
    m68k_write16(building + HIT_POINTS, 100);
    m68k_write32(building + POSITION, 0x03000400);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write16(0xfffffe, 1);
    m68k_write16(0xffe00a, 320);
    /* The redraw returns the split VDP control word in D0. A plane in
     * the upper half of VRAM leaves a nonzero low word. */
    m68k_write16(0xffe024, 0xc000);
    m68k_write16(0xffe022, 0xe000);
    m68k_write16(0xffc224, 111);
    m68k_write8(FLAG_TIME, 5);
}

static void rotate(void) {
    for (unsigned type = 15; type <= 16; ++type) {
        scene(type);
        uint32_t icons = m68k_read32(0x4aa24);
        unsigned base = m68k_read16(icons + 4 + 2*m68k_read16(icons + (type == 15 ? 46 : 48)));
        m68k_write16(MAP_CELLS + HOME * 4, 0x6400 | ((base + 4) & 511));
        m68k_write16(building + OBJECT_FLAGS2, 128);
        run(UPDATE);
        assert(!VDP.vram_writes);
        m68k_write16(building + OBJECT_FLAGS2, 0);
        m68k_write8(building + FRAME, 2);
        run(UPDATE);
        assert(!VDP.vram_writes && m68k_read8(building + FRAME) == 1);
        run(UPDATE);
        assert(VDP.vram_writes == 32);
        uint16_t tile = m68k_read16(MAP_CELLS + 4*HOME);
        assert((tile & 0xfe00) == 0x6400 && ((tile - base - 3) & 511) <= 2);
        unsigned delay = m68k_read8(building + FRAME);
        assert(delay >= 100 && delay <= 125 && !m68k_read16(COUNT));
    }
}

static void cycles(void) {
    for (unsigned type = 11; type <= 12; type++) {
        const uint16_t offsets[2][4] = {{65,66,129,130}, {2,66}};
        unsigned cells = type == 11 ? 4 : 2;
        /* A radius-one reveal can clear the next cell's overlay. Put
         * partial fog on each cell in isolation as well. */
        for (unsigned fog = 0; fog < 3 + cells; ++fog) {
            scene(type);
            m68k_write16(building + BUILDING_STATE, 1);
            m68k_write8(PULSE, 1);
            for (unsigned i = 0; i < cells; i++)
                m68k_write16(MAP_CELLS + 4*(HOME + offsets[type-11][i]),
                             fog == 2 ? 0xe000 : fog == 1 || fog == i+3 ? 512 : 0);
            run(UPDATE);
            assert(m68k_read16(PULSE) == 0x1401 && m68k_read16(COUNT) == 1);
            for (unsigned i = 0; i < cells; ++i) {
                uint16_t tile = m68k_read16(MAP_CELLS + 4*(HOME + offsets[type-11][i]));
                assert((tile & 511) == (type == 11 ? 0x12c : 0x138) + i);
            }
            assert(VDP.vram_writes >= 32*cells);
            m68k_write16(building + BUILDING_STATE, 0);
            run(UPDATE);
            assert(m68k_read16(PULSE) == 0x1301);
        }
        scene(type);
        m68k_write8(building + FRAME, 255);
        run(UPDATE);
        assert(m68k_read8(PULSE) >= 72 && m68k_read8(PULSE) <= 84);
        assert(m68k_read8(FLAG_TIME) >= 66 && m68k_read8(FLAG_TIME) <= 80);
        assert(m68k_read8(building + FRAME) == 1);
    }
}

static void flags(void) {
    for (unsigned i = 0; i < 4; ++i) {
        scene(6);
        m68k_write8(building + HOUSE, i != 0);
        m68k_write8(FLAG_TIME, 1);
        m68k_write16(MAP_CELLS + 4*HOME, i == 3 ? 0xe000 : i << 9);
        run(UPDATE);
        assert(m68k_read8(FLAG_TIME) == 7);
        assert(m68k_read16(COUNT) == (i == 0) && m68k_read16(OTHER) == (i != 0));
        assert(m68k_read8(building + FRAME) == (i != 3));
        assert((m68k_read8(building + 7) & 16) == (i == 3 ? 0 : 16));
    }
    scene(11);
    m68k_write16(building, 73);
    m68k_write16(building + HIT_POINTS, 0);
    run(UPDATE);
    assert(m68k_read16(OTHER) == 1 && m68k_read8(FLAG_TIME) == 5);
}

static void status(void) {
    for (unsigned type = 2; type < 19; ++type) {
        for (unsigned i = 0; i < 4; ++i) {
            scene(type);
            if (i == 1) {
                m68k_write16(building + OBJECT_FLAGS, 0x2001);
                m68k_write16(building + OBJECT_FLAGS2, 0x8000);
                m68k_write16(building + 0x56, 1);
                m68k_write16(0xffc728, 1);
            } else if (i == 2) {
                m68k_write8(building + HOUSE, 1);
                m68k_write16(PLAYER_HOUSE, 1);
                m68k_write16(0xffc72c, 1);
                m68k_write16(0xffdc4c, 1);
                m68k_write16(building + OBJECT_FLAGS, 3);
                m68k_write16(HOUSE_BASE + 28, 200);
            } else if (i == 3) {
                m68k_write16(0xffbea2, 1);
                m68k_write16(building + OBJECT_FLAGS2, 0x2100);
                m68k_write8(building + LINKED_UNIT, 1);
                m68k_write32(HOUSE_BASE + 14, UINT32_MAX);
                m68k_write16(HOUSE_BASE + 8, 1);
            }
            run(UPDATE);
            unsigned icon = m68k_read8(LATCH);
            if (type == 8) assert(icon == (i == 1 ? 4 : i == 3 ? 2 : 0));
            if (type == 2) assert(icon == (i == 1 ? 4 : i == 2 ? 0 : 2));
            if (type == 9) assert(icon == (i == 2 ? 1 : 0));
            if (type == 5) assert(!!(m68k_read16(building + OBJECT_FLAGS2) & 256) == (i != 1));
        }
    }
    scene(255);
    run(UPDATE);
    assert(m68k_read16(COUNT) == 1);
}

void building_update_tests(void) {
    rotate();
    cycles();
    flags();
    status();
}
