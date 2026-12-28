/* Interaction between the building and unit callbacks, using real
 * object and tile records along with a small synthetic house array. */
#include "unit_fixture.h"
#include "vdp.h"

enum {
    SELF = UNIT_TAG | 1, OTHER = UNIT_TAG | 2, HOUSES = 0xff7300,
    HOME = 17 * 64 + 10, SITE = 32 * 64 + 18, REFINE = 0xd068,
    ALLIED = 0xffc09e, ENEMY = 0xffc0a0, MIN_STORAGE = 0xffc054
};

static void site(void) {
    prepare();
    m68k_write32(SCRIPT_OBJECT, building);
    m68k_write32(CURRENT_BUILDING, building);
    m68k_write32(BUILDING_TYPE_INFO, INFO);
    m68k_write16(INFO + MAX_HIT_POINTS, 100);
    m68k_write16(building + HIT_POINTS, 100);
    m68k_write8(building + LINKED_UNIT, 1);
    m68k_write32(HOUSE_TABLE, HOUSES);
    m68k_write16(HOUSES + OBJECT_FLAGS, 1);
    m68k_write32(HOUSES + HOUSE_STORAGE, 200);
    m68k_write8(self + HOUSE, 0);
    m68k_write16(self + OBJECT_FLAGS, 0x103);
    m68k_write16(self + OBJECT_FLAGS2, 1);
    m68k_write8(self + AMOUNT, 10);
}

static void partners(void) {
    site();
    m68k_write16(self + OBJECT_LINK, BUILDING_TAG);
    m68k_write16(building + OBJECT_LINK, SELF);
    assert(callback(0xc65e, 0) == SELF);
    m68k_write16(self + OBJECT_LINK, OTHER);
    assert(!callback(0xc65e, 0));
    assert(!m68k_read16(building + OBJECT_LINK) && !m68k_read16(self + OBJECT_LINK));
    assert(!callback(0xc65e, 0));

    prepare();
    assert(!callback(0x459d8, 0));
    assert(!callback(0x45ef2, 0));
    m68k_write16(self + OBJECT_LINK, BUILDING_TAG);
    assert(!callback(0x459d8, 0) && m68k_read16(self + OBJECT_LINK) == BUILDING_TAG);
    assert(!callback(0x45ef2, 0) && !m68k_read16(self + OBJECT_LINK));
    m68k_write16(self + OBJECT_LINK, OTHER);
    m68k_write16(other + OBJECT_LINK, SELF);
    m68k_write8(other + OBJECT_TYPE, 2);
    m68k_write8(other + HOUSE, 2);
    m68k_write16(other + MOVE_TARGET, SELF);
    assert(callback(0x45ef2, 0) == 1);
    assert(!callback(0x459d8, 0) && m68k_read16(self + OBJECT_LINK) == OTHER);
    m68k_write8(other + HOUSE, 0);
    assert(!callback(0x45ef2, 0) && !m68k_read16(other + MOVE_TARGET));
    m68k_write8(other + OBJECT_TYPE, 0);
    m68k_write16(self + OBJECT_LINK, OTHER);
    m68k_write16(other + MOVE_TARGET, SELF);
    assert(!callback(0x459d8, 0) && !m68k_read16(self + OBJECT_LINK));
    assert(!m68k_read16(other + MOVE_TARGET));
}

static void building_state(void) {
    site();
    uint32_t cell = MAP_CELLS + 4 * SITE;
    m68k_write8(building + HOUSE, 2);
    m68k_write16(cell, (33 << 9) | 0x1ab);
    m68k_write8(cell + 2, 0x0f);
    assert(!callback(0xc7cc, 7) && m68k_read16(building + BUILDING_STATE) == 7);
    assert(m68k_read32(cell) == 0x01ab2a01);
    assert(m68k_read16(building + OBJECT_FLAGS) == 0x1001);
    m68k_write16(cell, 20 << 9);
    assert(!callback(0xc7cc, -2) && m68k_read16(building + BUILDING_STATE) == 2);
    assert(m68k_read16(cell) == 20 << 9);
    m68k_write16(building + 0x56, 1);
    assert(!callback(0xc7cc, -2) && m68k_read16(building + BUILDING_STATE) == 1);
    m68k_write8(building + LINKED_UNIT, 0xff);
    assert(!callback(0xc7cc, -2) && !m68k_read16(building + BUILDING_STATE));
    m68k_write16(building + OBJECT_FLAGS, 0);
    m68k_write32(SP + 4, building);
    run(0xef22);
    assert(!m68k_read16(building + OBJECT_FLAGS));
    m68k_write16(building + OBJECT_FLAGS, 5);
    run(0xef22);
    assert(m68k_read16(building + OBJECT_FLAGS) == 5);
    m68k_write32(SP + 4, 0);
    run(0xef22);
}

static void refinery(void) {
    site();
    words(0x2291e, 1, 0);
    assert(!CPU.a[0]);
    m68k_write16(HOUSES + 70 + OBJECT_FLAGS, 1);
    words(0x2291e, 1, 0);
    assert(CPU.a[0] == HOUSES + 70);
    m68k_write8(building + LINKED_UNIT, 0xff);
    m68k_write16(building + BUILDING_STATE, 2);
    assert(!callback(REFINE, 0) && !m68k_read16(building + BUILDING_STATE));
    m68k_write8(building + LINKED_UNIT, 1);
    assert(callback(REFINE, 0) == 1 && m68k_read8(self + AMOUNT) == 7);
    assert(m68k_read16(ALLIED) == 21 && m68k_read32(HOUSES + HOUSE_CREDITS) == 21);
    assert(m68k_read16(building + 0x14) == 6);

    m68k_write16(building + HIT_POINTS, 1);
    m68k_write16(ALLIED, 64999);
    m68k_write32(HOUSES + HOUSE_CREDITS, 198);
    assert(callback(REFINE, 0) == 1 && m68k_read8(self + AMOUNT) == 6);
    assert(m68k_read16(ALLIED) == 65000 && m68k_read32(HOUSES + HOUSE_CREDITS) == 200);
    m68k_write32(MIN_STORAGE, 300);
    m68k_write16(building + HIT_POINTS, 100);
    m68k_write8(self + AMOUNT, 2);
    m68k_write16(ALLIED, 65534);
    assert(callback(REFINE, 0) == 1 && !m68k_read8(self + AMOUNT));
    assert(m68k_read16(ALLIED) == 12 && m68k_read32(HOUSES + HOUSE_CREDITS) == 214);
    assert(m68k_read16(self + OBJECT_FLAGS) == 3);
    assert(!callback(REFINE, 0) && m68k_read16(building + BUILDING_STATE) == 2);

    /* Unit ownership controls the random price. Building ownership
     * independently chooses the statistic and recipient. */
    site();
    m68k_write16(PLAYER_HOUSE, 1);
    assert(callback(REFINE, 0) == 1);
    assert(m68k_read16(ENEMY) == 18 && !m68k_read16(ALLIED));
    m68k_write8(self + HOUSE, 1);
    m68k_write16(ENEMY, 64990);
    assert(callback(REFINE, 0) == 1 && m68k_read16(ENEMY) == 65000);
    assert(m68k_read32(HOUSES + HOUSE_CREDITS) == 39);
}

static int visible(unsigned tile) {
    return !!(m68k_read8(MAP_CELLS + tile * 4 + 2) & 8);
}

static void sight(void) {
    prepare();
    m68k_write32(SP + 4, 0);
    run(0x4870a);
    m68k_write8(self + OBJECT_TYPE, 2);
    assert(!callback(0x45a8a, 0) && !visible(HOME));
    m68k_write16(PLAYER_HOUSE, 2);
    m68k_write16(self + OBJECT_FLAGS, 7);
    assert(!callback(0x45a8a, 0) && !visible(HOME));
    m68k_write16(self + OBJECT_FLAGS, 3);
    m68k_write8(self + OBJECT_TYPE, 0);
    assert(!callback(0x45a8a, 0) && !visible(HOME));
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write16(MAP_CELLS + 4 * (HOME - 1), 20 << 9);
    assert(!callback(0x45a8a, 0) && visible(HOME) && visible(HOME + 1));
    /* $01AA3A marks the tile before the caller checks its overlay. */
    assert(visible(HOME - 1));
    assert(!callback(0x45a8a, 0) && visible(HOME));

    site();
    m68k_write16(INFO + SIGHT_RADIUS, 1);
    m68k_write16(PLAYER_HOUSE, 2);
    assert(!callback(0xd012, 0) && !visible(SITE));
    m68k_write16(PLAYER_HOUSE, 0);
    assert(!callback(0xd012, 0) && visible(SITE));

    /* Reject invalid centres and clip a radius-two scan at all edges. */
    for (int i = 0; i < 3; ++i) {
        prepare();
        m68k_write32(SP + 4, i == 0 ? 0 : (i == 1 ? 0x01000100 : 0x3e003e00));
        m68k_write16(SP + 8, 2);
        run(0x19ffe);
        if (!i) assert(!visible(0));
        else assert(visible(i == 1 ? 0 : 4095));
    }
}

enum { TARGET = 0x26, FIND = 0xca0c, TURN = 0xcb92, FIRE = 0xcdd0, CELL = MAP_CELLS + 4 * SITE };
static unsigned weapon;

uint32_t turret_callee(uint32_t pc) {
    uint32_t arg = CPU.a[7] + 4;
    switch (pc) {
    case 0x468b2:
        assert(!m68k_read16(arg + 4));
        weapon = m68k_read16(arg + 2);
        assert((uint16_t)CPU.d[6] == (weapon == 20 ? 30 : 20));
        m68k_write32(other + POSITION, m68k_read32(arg + 6));
        m68k_write8(other + OBJECT_TYPE, weapon);
        CPU.a[0] = other;
        break;
    default: assert(0);
    }
    CPU.a[7] += 4;
    return m68k_read32(arg - 4);
}

static void acquire(void) {
    site();
    assert(!callback(0xcd6e, 0) && !callback(0xcd6e, BUILDING_TAG));
    m68k_write16(self + MOVE_TARGET, OTHER);
    assert(!callback(0xcd6e, SELF) && !m68k_read16(self + MOVE_TARGET));
    assert(!callback(FIND, 1024));
    m68k_write32(0xffdbe4, 0xfff500);
    m68k_write16(0xfff500, 1);
    m68k_write32(self + POSITION, 0x20001400);
    assert(!callback(FIND, 1024));
    m68k_write8(self + VISIBILITY, 1);
    assert(!callback(FIND, 512));
    assert(callback(FIND, 513) == SELF && (m68k_read8(building + 7) & 128));
    m68k_write16(building + TARGET, SELF);
    m68k_write8(self + OBJECT_TYPE, 2);
    assert(callback(FIND, 513) == SELF);
    m68k_write8(self + OBJECT_TYPE, 1);
    m68k_write8(self + VISIBILITY, 0);
    assert(callback(FIND, 171) == SELF);
    m68k_write16(building + TARGET, 0);
    assert(!callback(FIND, 170));
    assert(callback(FIND, 171) == SELF);
}

static void turrets(void) {
    site();
    vdp_reset();
    m68k_write16(0xffe3ec, 18 * 32);
    m68k_write16(0xffe3ee, 32 * 32);
    m68k_write16(0xffe3c0, 32 * 32);
    m68k_write16(0xffe024, 0xe000);
    assert(!callback(TURN, 0));
    assert(callback(TURN, SELF) == 1 && !VDP.vram_writes);
    for (int type = 15; type <= 16; type++) {
        m68k_write8(building + OBJECT_TYPE, type);
        unsigned base = type == 15 ? 0x114 : 0x11c;
        for (unsigned dir = 0; dir < 8; ++dir) {
            m68k_write16(CELL, 0x8200 + base + dir);
            unsigned long count = VDP.vram_writes;
            assert(callback(TURN, tile_ref(SITE - 64)) == (dir != 0));
            assert(VDP.vram_writes == count + (dir ? 32 : 0));
            if (dir) {
                unsigned tile = m68k_read16(CELL) & 511;
                assert(VDP.vram[0xe000] == m68k_read8(0x4ade8 + 32 * tile));
            }
            assert(m68k_read16(CELL) == 0x8200 + base + (dir > 4 ? (dir + 1) % 8 : dir ? dir - 1 : 0));
        }
        m68k_write16(CELL, base);
        assert(callback(TURN, tile_ref(SITE - 65)) == 1);
        assert(m68k_read16(building + 0x4e) == 7);
    }
    site();
    assert(!callback(FIRE, 2048));
    m68k_write16(building + TARGET, tile_ref(0));
    assert(!callback(FIRE, 2048));
    m68k_write16(building + TARGET, SELF);
    assert(!callback(FIRE, 2048) && !m68k_read16(building + TARGET));
    run(0xb064);
    for (unsigned i = 0; i < 3; ++i) {
        m68k_write16(building + TARGET, SELF);
        m68k_write8(building + OBJECT_TYPE, i ? 16 : 15);
        m68k_write16(CELL, i ? 0x11c : 0x114);
        m68k_write8(self + HOUSE, 2);
        m68k_write32(self + POSITION, i == 2 ? 0x20001500 : 0x20001400);
        unsigned delay = callback(FIRE, 1024);
        uint32_t flash = sx16(m68k_read16(0xffd2fa));
        assert(flash && m68k_read16(flash + 4) == SITE);
        assert(m68k_read32(flash) == m68k_read32(0x6a9b4 + (i ? 35 : 27)*4) + 4);
        assert(m68k_read16(flash + 6) == (i ? 55 : 46));
        assert(weapon == (i == 2 ? 20u : 23u));
        assert(delay == m68k_read16(m68k_read32(UNIT_TYPES + (i == 2 ? 28 : 36)) + RELOAD) +
                        (i == 2 ? 30u : 0u));
        assert(m68k_read16(other + ORIGIN) == BUILDING_TAG && m68k_read8(other + LINKED_UNIT) == 9);
    }
    /* The ordinary selection paths only produce weapons 20 and 23. */
    CPU.d[0] = 0;
    assert(unit_test_step(0xcf70) == 0xcf76);
    assert(unit_test_step(0xcf76) == 0xcf96);
    assert(unit_test_step(0xcf96) == 0xcf98);
    assert(unit_test_step(0xcf98) == 0xcfda);
}

void building_tests(void) {
    acquire();
    turrets();
    partners();
    building_state();
    refinery();
    sight();
}
