/* Verify calls from infrequent script branches. The replay invokes
 * the generated services. Here we vary their results independently. */
#include "unit_fixture.h"

enum { HOME = 17 * 64 + 10, DROP = 0x45b6a, SCORE = 0xffc05e };
static unsigned explosions;
static unsigned bursts, last_delay, spawned;
static bool deny_spawn;

uint32_t world_callee(uint32_t pc) {
    uint32_t sp = CPU.a[7], arg = sp + 4, back = m68k_read32(sp);
    switch (pc) {
    case 0x468b2:
        if (back == 0x458dc) {
            assert(m68k_read16(arg + 2) == 4 && m68k_read16(arg + 4) == 2);
            CPU.a[0] = deny_spawn ? 0 : other;
            break;
        }
        if (back == 0xd588) {
            assert(m68k_read16(arg) == 0xffff && m68k_read16(arg + 2) == 4);
            assert(m68k_read16(arg + 4) == m68k_read8(building + HOUSE));
            assert(m68k_read32(arg + 6) == 0x20801280);
            assert(m68k_read16(arg + 10) < 256);
            CPU.a[0] = deny_spawn ? 0 : self;
            if (!deny_spawn) {
                m68k_write32(self + POSITION, m68k_read32(arg + 6));
                m68k_write8(self + OBJECT_TYPE, 4);
                spawned++;
            }
            break;
        }
        assert(m68k_read16(arg) == 0xffff && !m68k_read16(arg + 2));
        assert(m68k_read16(arg + 4) == m68k_read8(building + HOUSE));
        CPU.a[0] = self;
        break;
    case 0xa934:
        if (back == 0x446f8 || back == 0x447b2) {
            assert(m68k_read16(arg) == (back == 0x446f8 ? 11 : 6));
            bursts++;
            break;
        }
        if (back == 0xd30a || back == 0xd48a) {
            assert(m68k_read16(arg) == 6 && !m68k_read16(arg + 8));
            /* A negative X is sign-extended into the packed offset,
             * so the Y word can fall one below a multiple of 16. */
            uint32_t pos = m68k_read32(arg + 2);
            assert(!(pos & 15) && (!(pos & 0xf0000) || (pos & 0xf0000) == 0xf0000));
            unsigned delay = m68k_read16(arg + 6);
            if (!bursts) assert(!delay);
            else assert(delay >= last_delay + 10 && delay <= last_delay + 25);
            bursts++;
            last_delay = delay;
            break;
        }
        assert(m68k_read16(arg) == 4 && m68k_read32(arg + 2) == m68k_read32(self + POSITION));
        assert(m68k_read16(arg + 6) == 500 && !m68k_read16(arg + 8));
        explosions++;
        break;
    default:
        fprintf(stderr, "unexpected world callee %06X from %06X\n", pc, back);
        assert(0);
    }
    CPU.a[7] += 4;
    return back;
}

static void effects(void) {
    prepare();
    m68k_write16(MAP_CELLS + 4*(HOME + 1), 192);
    assert(callback(0x112f2, 0) == tile_ref(HOME + 1));
    m68k_write16(MAP_CELLS + 4*(HOME + 1), 127);
    assert(!callback(0x112f2, 0) && m68k_read16(self + OBJECT_FLAGS2) == 32);
    m68k_write16(MAP_CELLS + 4*(HOME + 1), 192);
    assert(!callback(0x112f2, 0) && m68k_read8(0xffc653) == 32);
    init_sprites();
    run(0xb064);
    for (int i = 0; i < 4; i++) {
        m68k_write16(self + 0x24, i >> 1);
        m68k_write16(INFO + 0x4c, i & 1 ? 0 : 3);
        assert(callback(0x45808, 0) == 1);
        uint32_t node = sx16(m68k_read16(0xffd2fc));
        uint32_t frames = m68k_read32(0xc80a2 + (20 + i)*4);
        assert(node == 0xffffc8c8u + i*16 && m68k_read16(node + 8) == (uint16_t)(frames + 4));
        assert(m68k_read32(node) == m68k_read32(self + POSITION));
        assert(last_sound == (i >= 2 ? 35u : 30u));
    }

    prepare();
    m68k_write16(self + 0x10, 0xf500);
    m68k_write8(self + OBJECT_TYPE, 7);
    assert(!callback(0x445ee, 0) && m68k_read16(SCORE) == 4);
    assert(m68k_read8(0xfff507) == 128 && m68k_read16(0xffc098) == 1);
    m68k_write16(PLAYER_HOUSE, 2);
    m68k_write8(self + OBJECT_TYPE, 6);
    assert(!callback(0x445ee, 0) && m68k_read16(SCORE) == 3);
    assert(explosions == 1 && m68k_read16(0xffc096) == 1);
    m68k_write8(self + OBJECT_TYPE, 7);
    assert(!callback(0x445ee, 0) && m68k_read16(SCORE) == 0);
    m68k_write16(INFO + MOVEMENT_CLASS, 4);
    m68k_write16(self + 0x10, 0);
    assert(!callback(0x445ee, 0) && m68k_read16(0xffc096) == 2);
    assert(!m68k_read16(self + OBJECT_FLAGS));
}

static void placement(void) {
    prepare();
    uint16_t tile = tile_ref(HOME);
    m68k_write32(SP + 4, 0);
    assert(run(0x46f68) == 1);
    m68k_write8(self + LINKED_UNIT, 0xff);
    assert(callback(DROP, UNIT_TAG | 2) == 1);
    assert(callback(DROP, tile_ref(0)) == 1 && callback(DROP, tile) == 1);
    assert(callback(DROP, BUILDING_TAG) == 1);
    m68k_write8(building + HOUSE, 2);
    assert(!callback(DROP, BUILDING_TAG));
    m68k_write8(building + HOUSE, 1);
    m68k_write8(self + LINKED_UNIT, 2);
    m68k_write8(other + OBJECT_TYPE, 2);
    assert(!callback(DROP, BUILDING_TAG));
    m68k_write8(building + OBJECT_TYPE, 3);
    assert(callback(DROP, BUILDING_TAG) == 1);

    m68k_write16(MAP_CELLS + 4 * HOME, 34);
    assert(callback(DROP, tile) == 1 && m68k_read32(other + POSITION) == UINT32_MAX);
    m68k_write16(MAP_CELLS + 4 * HOME, 127);
    assert(!callback(DROP, tile) && m68k_read32(other + POSITION) == 0x11800a80);
    occupy(HOME, 0x20, 1);
    assert(callback(DROP, tile) == 1);
    m68k_write8(other + OBJECT_TYPE, 0);
    assert(!callback(DROP, tile));
    m68k_write8(other + OBJECT_TYPE, 25);
    assert(!callback(DROP, tile));
    m68k_write8(other + OBJECT_TYPE, 2);
    occupy(HOME, 0x10, 3);
    assert(!callback(DROP, tile));
    occupy(HOME, 0x10, 2);
    assert(callback(DROP, tile) == 1);
    m68k_write8(other + OBJECT_TYPE, 7);
    assert(callback(DROP, tile) == 1);
    m68k_write8(self + OBJECT_TYPE, 2);
    assert(!callback(DROP, tile));
    m68k_write8(self + HOUSE, 0);
    assert(callback(DROP, tile) == 1);
}

static void nearest_building(void) {
    prepare();
    assert(!callback(0x45d6e, 12));
    m68k_write8(self + OBJECT_TYPE, HARVESTER);
    m68k_write16(0xffd318, 6);
    for (unsigned i = 0; i < 6; ++i) {
        uint32_t site = m68k_read32(BUILDING_TABLE + 4 * i);
        m68k_write32(0xffd31c + 4 * i, site);
        m68k_write16(site + OBJECT_ID, i);
        m68k_write16(site + OBJECT_FLAGS, 1);
        m68k_write8(site + HOUSE, 2);
        m68k_write8(site + OBJECT_TYPE, 12);
        m68k_write8(site + LINKED_UNIT, i == 1 ? 1 : 0xff);
        m68k_write16(site + BUILDING_STATE, i == 0);
        m68k_write16(site + OBJECT_LINK, i == 2 ? UNIT_TAG | 2 : 0);
        m68k_write32(site + POSITION, i == 4 ? 0x11800c80 : 0x11801480);
    }
    assert(callback(0x45d6e, 12) == 1);
    assert(m68k_read8(self + ACTION) == 1);
    assert(m68k_read16(self + MOVE_TARGET) == (BUILDING_TAG | 4));
    assert(m68k_read16(self + OBJECT_LINK) == (BUILDING_TAG | 4));
}

enum { REQUEST = 0xc6c0, RELEASE = 0xc818, UNLOAD = 0x43d80 };

static void delivery_scene(void) {
    prepare();
    m68k_write32(CURRENT_BUILDING, building);
    m68k_write32(BUILDING_TYPE_INFO, INFO);
    m68k_write32(SCRIPT_OBJECT, building);
    m68k_write16(building + BUILDING_STATE, 2);
    m68k_write8(building + LINKED_UNIT, 2);
    m68k_write8(building + VISIBILITY, 8);
    m68k_write16(building + OBJECT_FLAGS2, 0x6000);
    m68k_write8(self + HOUSE, 0);
    m68k_write8(self + LINKED_UNIT, 0xff);
    m68k_write16(self + OBJECT_FLAGS2, 1);
    m68k_write8(other + OBJECT_TYPE, 2);
    m68k_write8(other + LINKED_UNIT, 0xff);
    m68k_write16(other + OBJECT_FLAGS2, 1);
    m68k_write16(other + OBJECT_FLAGS, 7);
    m68k_write16(MAP_CELLS + 4 * HOME, 127);
    last_sound = 0;
}

static void surround_building(void) {
    uint32_t pos = m68k_read32(building + POSITION);
    unsigned centre = (pos >> 24)*64 + ((pos >> 8) & 63);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
            m68k_write16(MAP_CELLS + 4*(centre + y*64 + x), 34);
}

static void exit_tests(void) {
    enum { EXIT = 0x108ce, SITE = 32*64 + 18 };
    delivery_scene();
    m68k_write32(SP + 4, 0);
    m68k_write16(SP + 8, 0);
    assert(!run(EXIT));
    m68k_write32(SP + 4, building);
    m68k_write8(building + LINKED_UNIT, 0xff);
    assert(!run(EXIT));
    m68k_write8(building + LINKED_UNIT, 2);
    m68k_write16(MAP_CELLS + 4*(SITE - 64), 100);
    assert((uint16_t)run(EXIT) == SITE - 64);
    m68k_write8(other + OBJECT_TYPE, HARVESTER);
    m68k_write32(0xffe016, 0);
    assert((uint16_t)run(EXIT) == SITE + 1);
    m68k_write16(MAP_CELLS + 4*(SITE - 64), 127);
    m68k_write16(MAP_CELLS + 4*(SITE + 4), 192);
    m68k_write16(SP + 8, 1);
    m68k_write16(other + OBJECT_FLAGS2, 33);
    m68k_write32(0xffe016, 0);
    assert((uint16_t)run(EXIT) == SITE + 1);
    assert(m68k_read16(other + OBJECT_FLAGS2) == 1);
}

static void request_tests(void) {
    delivery_scene();
    m68k_write16(building + BUILDING_STATE, 0);
    assert(!callback(REQUEST, 0));
    m68k_write16(building + BUILDING_STATE, 2);
    m68k_write8(building + LINKED_UNIT, 0xff);
    assert(!callback(REQUEST, 0));
    m68k_write8(building + LINKED_UNIT, 2);
    m68k_write8(other + OBJECT_TYPE, HARVESTER);
    assert(!callback(REQUEST, 0));
    m68k_write32(other + 0x60, 1);
    assert(!callback(REQUEST, 0));
    m68k_write32(other + 0x60, 0);
    surround_building();
    assert(!callback(REQUEST, 3));
    m68k_write32(0xffc578, building);
    assert(callback(REQUEST, 0) == (UNIT_TAG | 1));
    assert(m68k_read16(building + OBJECT_FLAGS2) == 0x8000);
    assert(m68k_read16(self + MOVE_TARGET) == BUILDING_TAG);
    assert(m68k_read16(self + OBJECT_LINK) == BUILDING_TAG);
    assert(m68k_read16(building + OBJECT_LINK) == (UNIT_TAG | 1));

    delivery_scene();
    m68k_write16(0xffdcbc, 3);
    m68k_write8(other + OBJECT_TYPE, 0);
    m68k_write8(other + LINKED_UNIT, 3);
    for (int i = 0; i < 3; ++i) {
        unsigned id = i == 0 ? 2 : i == 1 ? 3 : 1;
        uint32_t unit = m68k_read32(UNIT_TABLE + id * 4);
        m68k_write32(0xffdcc0 + i * 4, unit);
        if (id == 3) {
            m68k_write8(unit + LINKED_UNIT, 0xff);
            m68k_write16(unit + MOVE_TARGET, UNIT_TAG | 1);
        }
    }
    assert(callback(REQUEST, 0) == (UNIT_TAG | 1));
    assert(!m68k_read16(building + OBJECT_FLAGS2));
    delivery_scene();
    /* Only the checked script-object lookup receives the invalid id.
     * The exit routine indexes its current building's link directly. */
    uint32_t current = m68k_read32(BUILDING_TABLE + 4);
    m68k_write32(CURRENT_BUILDING, current);
    m68k_write16(current + BUILDING_STATE, 2);
    m68k_write8(current + LINKED_UNIT, 2);
    m68k_write32(current + POSITION, m68k_read32(building + POSITION));
    m68k_write8(building + LINKED_UNIT, 102);
    assert(!callback(REQUEST, 0));
}

static void release_tests(void) {
    delivery_scene();
    m68k_write8(building + LINKED_UNIT, 0xff);
    assert(!callback(RELEASE, 0));
    m68k_write8(building + LINKED_UNIT, 102);
    assert(!callback(RELEASE, 0) && m68k_read8(building + LINKED_UNIT) == 0xff);
    delivery_scene();
    m68k_write32(building + POSITION, 0x12800a80);
    surround_building();
    assert(!callback(RELEASE, 0));
    /* Class 12 passes the exit check, then fails actual placement. */
    m68k_write16(MAP_CELLS + 4*HOME, 46);
    m68k_write32(0xffe016, 0);
    assert(!callback(RELEASE, 0) && (m68k_read16(other + OBJECT_FLAGS) & 4));
    assert(m68k_read8(building + LINKED_UNIT) == 2);
    m68k_write16(MAP_CELLS + 4*HOME, 127);
    m68k_write32(0xffe016, 0);
    m68k_write8(other + LINKED_UNIT, 3);
    m68k_write16(other + 0x10, 0xf500);
    m68k_write8(0xfff507, 0x89);
    assert(callback(RELEASE, 0) == 1 && last_sound == 30);
    assert(m68k_read8(0xfff507) == 9);
    assert(m68k_read8(building + LINKED_UNIT) == 3 && m68k_read16(building + BUILDING_STATE) == 2);
    assert(m68k_read8(other + LINKED_UNIT) == 0xff && m68k_read8(other + VISIBILITY) == 0xff);
    assert(m68k_read32(other + POSITION) == 0x11800a80);
    assert(m68k_read8(other + BODY_DIRECTION) == m68k_read8(other + TURRET_DIRECTION));

    delivery_scene();
    m68k_write8(other + OBJECT_TYPE, 0);
    m68k_write16(MAP_CELLS + 4 * (32 * 64 + 18), 127);
    assert(callback(RELEASE, 0) == 1 && m68k_read8(building + LINKED_UNIT) == 0xff);
    assert(!m68k_read16(building + BUILDING_STATE));
    for (int i = 12; i <= 13; i++) {
        delivery_scene();
        m68k_write8(building + OBJECT_TYPE, i);
        m68k_write8(other + OBJECT_TYPE, HARVESTER);
        m68k_write16(MAP_CELLS + 4*(31*64 + 18), 127);
        m68k_write16(other + ORIGIN, BUILDING_TAG);
        m68k_write16(building + 0x4e, tile_ref(123));
        assert(callback(RELEASE, 0) == 1 && !m68k_read16(building + BUILDING_STATE));
        assert(last_sound == (i == 12 ? 68 : 0));
        assert(m68k_read16(other + ATTACK_TARGET) == (i == 13 ? tile_ref(123) : 0));
    }
}

static void carrier_scene(uint16_t target) {
    delivery_scene();
    m68k_write32(SCRIPT_OBJECT, self);
    m68k_write8(self + LINKED_UNIT, 2);
    m68k_write16(self + MOVE_TARGET, target);
    m68k_write8(self + BODY_DIRECTION, 73);
    m68k_write16(self + OBJECT_FLAGS, 0x103);
    m68k_write8(building + LINKED_UNIT, 0xff);
}

static void unload_tests(void) {
    delivery_scene();
    m68k_write32(SP + 4, 0);
    assert(!run(0x48534));
    assert(!callback(UNLOAD, 0));
    carrier_scene(UNIT_TAG | 2);
    m68k_write16(self + ATTACK_TARGET, UNIT_TAG | 2);
    assert(!callback(UNLOAD, 0) && !m68k_read16(self + ATTACK_TARGET));
    carrier_scene(BUILDING_TAG);
    m68k_write8(building + OBJECT_TYPE, 11);
    assert(callback(UNLOAD, 0) == 1 && m68k_read8(building + LINKED_UNIT) == 2);
    assert(m68k_read8(self + LINKED_UNIT) == 0xff && !m68k_read16(self + MOVE_TARGET));
    carrier_scene(BUILDING_TAG);
    assert(!callback(UNLOAD, 0) && !m68k_read16(self + MOVE_TARGET));
    carrier_scene(BUILDING_TAG);
    m68k_write8(building + OBJECT_TYPE, 12);
    assert(!callback(UNLOAD, 0));
    m68k_write16(self + MOVE_TARGET, BUILDING_TAG);
    m68k_write16(building + BUILDING_STATE, 1);
    m68k_write16(building + HIT_POINTS, 800);
    assert(callback(UNLOAD, 0) && m68k_read8(building + LINKED_UNIT) == 2);
    assert(m68k_read32(other + POSITION) == 0x21801480);
    carrier_scene(BUILDING_TAG);
    m68k_write16(building + BUILDING_STATE, 0);
    m68k_write8(building + LINKED_UNIT, 1);
    assert(!callback(UNLOAD, 0));

    carrier_scene(0);
    m68k_write32(self + POSITION, 0);
    assert(!callback(UNLOAD, 0));
    carrier_scene(tile_ref(HOME));
    occupy(HOME, 0x20, 1);
    assert(!callback(UNLOAD, 0) && m68k_read8(self + LINKED_UNIT) == 2);
    occupy(HOME, 8, 0);
    m68k_write16(other + OBJECT_FLAGS2, 0x201);
    assert(callback(UNLOAD, 0) == 1 && last_sound == 24);
    assert(m68k_read8(other + VISIBILITY) == 0xff && !m68k_read16(0xffc348));
    assert(m68k_read8(other + BODY_DIRECTION) == 73 && m68k_read8(other + TURRET_DIRECTION) == 73);
    assert(m68k_read8(self + LINKED_UNIT) == 0xff && !m68k_read16(self + MOVE_TARGET));
    carrier_scene(tile_ref(HOME));
    occupy(HOME, 8, 0);
    m68k_write8(other + HOUSE, 2);
    m68k_write8(other + LINKED_UNIT, 3);
    m68k_write16(other + OBJECT_FLAGS2, 0x201);
    m68k_write16(0xffc348, 2);
    assert(callback(UNLOAD, 0) == 1 && !last_sound);
    assert(m68k_read8(other + VISIBILITY) == 5 && m68k_read16(0xffc348) == 1);
    assert(m68k_read8(self + LINKED_UNIT) == 3);
}

static void building_loss(void) {
    for (unsigned i = 0; i < 4; i++) {
        delivery_scene();
        bursts = last_sound = 0;
        m68k_write16(INFO + FOOTPRINT, i);
        m68k_write8(building + OBJECT_TYPE, i == 3 ? 12 : 11);
        m68k_write8(building + LINKED_UNIT, i == 1 ? 0xff : (i == 2 ? 102 : 2));
        m68k_write16(building + 0x10, i == 0 ? 0xf500 : 0);
        m68k_write32(0xffc260, i == 1 ? 0 : self);
        m68k_write16(self + OBJECT_FLAGS2, i == 0 ? 0x201 : 1);
        m68k_write8(0xffe41b, i == 0 ? 32 : 0);
        m68k_write32(0xffe016, 0xabcdef + i);
        assert(!callback(0xd1ea, 0));
        assert(bursts == 2u * m68k_read16(FOOTPRINT_SIZES + 2 * i));
        assert((m68k_read16(self + OBJECT_FLAGS) == 0) == (i == 0));
        assert((m68k_read16(other + OBJECT_FLAGS) == 0) == (i == 0));
        assert(m68k_read16(0xffbea8) == (i ? 60 : 0) && last_sound == 51);
    }
    spawned = 0;
    for (unsigned i = 0; i < 4; i++) {
        delivery_scene();
        m68k_write16(INFO + 14, i ? 256 : 0);
        m68k_write16(PLAYER_HOUSE, i == 2);
        deny_spawn = i == 1;
        assert(!callback(0xd4c8, 0));
        if (i < 2) assert(!spawned);
        if (i == 2) assert(spawned == 1 && !m68k_read8(self + ACTION));
        if (i == 3) {
            assert(spawned == 2 && m68k_read8(self + ACTION) == 1);
            assert((m68k_read16(self + MOVE_TARGET) & TILE_TAG) == TILE_TAG);
        }
    }
    /* Zero radius, edge rejection, unrounded and centred destinations. */
    prepare();
    m68k_write32(SP + 4, 0x00200080);
    assert(run(0x11688) == 0x00200080);
    m68k_write16(SP + 8, 1);
    assert(run(0x11688) == 0x00200080);
    m68k_write32(SP + 4, 0x20001200);
    m68k_write16(SP + 8, 32);
    for (unsigned i = 0; i < 10; ++i)
        assert(!(run(0x11688) & 0x000f000f));
    m68k_write16(SP + 10, 1);
    assert((run(0x11688) & 0x00ff00ff) == 0x00800080);
}

static void pickup_scene(uint16_t target) {
    delivery_scene();
    m68k_write32(SCRIPT_OBJECT, self);
    m68k_write16(self + MOVE_TARGET, target);
    m68k_write16(other + OBJECT_FLAGS, 3);
}

static void pickup_tests(void) {
    enum { PICK = 0x43fe0, OTHER = UNIT_TAG | 2, NODES = 0xfff500 };
    pickup_scene(0);
    m68k_write32(SP + 4, 0);
    run(0x4869c);
    assert(!callback(PICK, 0));
    m68k_write8(self + LINKED_UNIT, 1);
    assert(!callback(PICK, 0));

    pickup_scene(BUILDING_TAG);
    m68k_write16(building + BUILDING_STATE, 0);
    assert(!callback(PICK, 0) && !m68k_read16(self + MOVE_TARGET));
    for (int i = 0; i < 6; ++i) {
        pickup_scene(BUILDING_TAG);
        if (i == 0) {
            m68k_write32(other + 0x60, 0x11800a80);
            m68k_write8(other + LINKED_UNIT, 3);
        }
        if (i >= 2) m68k_write8(other + OBJECT_TYPE, HARVESTER);
        if (i >= 3) m68k_write8(other + HOUSE, 2);
        if (i == 3) m68k_write16(self + OBJECT_FLAGS2, 33);
        if (i == 5) m68k_write16(MAP_CELLS + 4*(HOME + 1), 192);
        assert(callback(PICK, 0) == 1 && m68k_read8(self + LINKED_UNIT) == 2);
        assert(m68k_read8(building + LINKED_UNIT) == (i ? 0xff : 3));
        assert(m68k_read16(self + MOVE_TARGET) == (i == 0 ? tile_ref(HOME) : i == 5 ? tile_ref(HOME + 1) : 0));
        if (i == 4) assert(m68k_read16(self + OBJECT_FLAGS2) & 32);
    }

    pickup_scene(OTHER);
    m68k_write32(SELECTED_UNIT, other);
    m68k_write16(other + OBJECT_FLAGS, 1);
    assert(!callback(PICK, 0) && !m68k_read32(SELECTED_UNIT));
    m68k_write16(other + OBJECT_FLAGS, 3);
    m68k_write8(self + HOUSE, 1);
    assert(!callback(PICK, 0) && m68k_read8(self + LINKED_UNIT) == 0xff);

    for (int pass = 0; pass < 3; ++pass) {
        bool harvester = pass != 0;
        pickup_scene(OTHER);
        m68k_write32(0xffdbdc, NODES);
        m68k_write8(other + OBJECT_TYPE, harvester ? HARVESTER : 2);
        m68k_write32(other + 0x60, 0x11800a80);
        if (pass == 1) m68k_write16(other + ATTACK_TARGET, 0xf600);
        /* A picked-up unit at FFFFFFFF searches from masked (63,2). */
        if (pass == 2) m68k_write16(MAP_CELLS + 4*126, 192);
        for (unsigned i = 0; i < 6; ++i) {
            uint32_t node = NODES + i * 6, site = m68k_read32(BUILDING_TABLE + 4 * i);
            m68k_write16(node, i);
            m68k_write16(node + 4, i == 5 ? 0 : node + 6);
            m68k_write16(site + OBJECT_ID, i);
            m68k_write8(site + OBJECT_TYPE, i == 0 ? 0 : harvester ? 12 : 13);
            m68k_write16(site + OBJECT_FLAGS, 1);
            m68k_write16(site + BUILDING_STATE, i == 1);
            m68k_write16(site + OBJECT_LINK, i == 2 ? UNIT_TAG | 3 : 0);
            m68k_write8(site + LINKED_UNIT, 0xff);
            m68k_write32(site + POSITION, i == 4 ? 0x11800b80 : 0x11801480);
        }
        assert(!callback(PICK, 0));
        assert(m68k_read8(self + LINKED_UNIT) == 2);
        assert(m68k_read16(self + MOVE_TARGET) == (BUILDING_TAG | (harvester ? 3 : 4)));
        assert(m68k_read32(other + POSITION) == UINT32_MAX);
        assert(m68k_read32(other + 0x60) == (pass == 1 ? 0 : 0x11800a80));
    }

    /* Interrupt resumes: the first scan starts with D4 zero, and a
     * selected unit is normally cleared before checking the receiver. */
    prepare();
    CPU.d[4] = 10;
    CPU.d[3] = 11;
    assert(unit_test_step(0x4421e) == 0x44272);
    CPU.d[3] = 9;
    assert(unit_test_step(0x4421e) == 0x44222);
    CPU.a[5] = other;
    CPU.a[7] = SP;
    m68k_write32(SELECTED_UNIT, other);
    assert(unit_test_step(0x44278) == 0x44280);
    assert(unit_test_step(0x44280) == 0x4c58);
    assert(unit_test_step(0x4c58) == 0x4c86);
    assert(unit_test_step(0x4c86) == 0x44286);
    assert(unit_test_step(0x44286) == 0x4428e && !m68k_read32(SELECTED_UNIT));
}

static void support_tests(void) {
    prepare();
    assert(!callback(0x443f8, 7) && m68k_read8(self + 0x73) == 249);
    assert(!callback(0x45c48, 0) && (callback(0x45c48, tile_ref(HOME)) & TILE_TAG) == TILE_TAG);
    assert(!callback(0x4587c, 3));
    m68k_write16(INFO + 14, 256);
    deny_spawn = true;
    assert(!callback(0x4587c, 3) && !callback(0x45ec6, 0));
    deny_spawn = false;
    m68k_write8(self + 0x5f, 7);
    assert(callback(0x4587c, 3) == 1 && m68k_read8(other + 0x5f) == 7);
    assert(m68k_read8(other + ACTION) == 3);
    bursts = 0;
    assert(!callback(0x446c8, 0) && bursts == 8);
    assert(m68k_read16(0xffbea8) == 16);

    prepare();
    assert(!callback(0x45912, 0));
    m68k_write16(INFO + TYPE_FLAGS, 0x100);
    m68k_write8(self + 0x5f, 1);
    assert(!callback(0x45912, 0));
    m68k_write8(self + 0x5f, 0);
    assert(!callback(0x45912, 0));
    m68k_write16(0xffdcbc, 1);
    m68k_write32(0xffdcc0, other);
    m68k_write8(other + HOUSE, 2);
    m68k_write8(other + LINKED_UNIT, 0xff);
    assert(callback(0x45912, 0) == (UNIT_TAG | 2));
    assert(callback(0x45912, 3) == (UNIT_TAG | 2));
    assert(m68k_read16(other + MOVE_TARGET) == (UNIT_TAG | 1));

    prepare();
    m68k_write8(self + LINKED_UNIT, 0xff);
    assert(!callback(0x456b8, 13));
    m68k_write8(self + LINKED_UNIT, 2);
    assert(!callback(0x456b8, 13));
    m68k_write16(other + ORIGIN, BUILDING_TAG);
    m68k_write16(building + BUILDING_STATE, 1);
    assert(!callback(0x456b8, 13));
    m68k_write16(building + BUILDING_STATE, 0);
    assert(callback(0x456b8, 13) == BUILDING_TAG);
    assert(m68k_read16(self + MOVE_TARGET) == BUILDING_TAG);
    m68k_write16(0xffd318, 3);
    for (int i = 0; i < 3; ++i) {
        uint32_t site = m68k_read32(BUILDING_TABLE + 4 * i);
        m68k_write32(0xffd31c + 4 * i, site);
        m68k_write16(site + OBJECT_ID, i);
        m68k_write8(site + OBJECT_TYPE, 13);
        m68k_write8(site + HOUSE, 2);
        m68k_write16(site + OBJECT_FLAGS, 1);
        m68k_write16(site + BUILDING_STATE, i == 1);
    }
    assert(callback(0x456b8, 13) == (BUILDING_TAG | 2));
    assert(m68k_read16(self + MOVE_TARGET) == (BUILDING_TAG | 2));
}

static void visibility(uint32_t pc, uint32_t unit, unsigned observer) {
    m68k_write32(SP + 4, unit);
    m68k_write16(SP + 8, observer);
    run(pc);
}

static void visibility_tests(void) {
    enum { REVEAL = 0x23260, FORGET = 0x2344c, TEAM = 0xff7300, PRIVATE = 0xff7400 };
    prepare();
    visibility(REVEAL, 0, 0);
    visibility(FORGET, 0, 0);
    /* Interleaved iterators. The private cursor stops at count. */
    m68k_write32(SP + 4, PRIVATE);
    run(0x2295a);
    assert(CPU.a[0] == HOUSE_BASE);
    m68k_write32(SP + 4, 0);
    run(0x2295a);
    assert(CPU.a[0] == HOUSE_BASE);
    for (unsigned i = 1; i <= 5; ++i) {
        m68k_write32(SP + 4, PRIVATE);
        run(0x2297a);
        assert(CPU.a[0] == (i < 4 ? HOUSE_BASE + 70*i : 0));
    }
    assert(m68k_read16(PRIVATE + 4) == 4 && !m68k_read16(0xffdc04));

    uint32_t ally = HOUSE_BASE + 2*70;
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write8(self + ACTION, 8);
    m68k_write16(0xffc264, 1);
    m68k_write32(TEAM_TABLE, TEAM);
    m68k_write8(self + TEAM_NUMBER, 1);
    for (int i = 0; i < 3; ++i) {
        uint32_t b = m68k_read32(BUILDING_TABLE + 4*i);
        m68k_write8(b + HOUSE, 2);
        m68k_write8(b + OBJECT_TYPE, i == 1 ? 12 : 13);
    }
    last_sound = 0;
    visibility(REVEAL, self, 0);
    assert(m68k_read8(self + VISIBILITY) == 1 && m68k_read16(HOUSE_BASE + 10) == 1);
    assert(m68k_read16(HOUSE_BASE + OBJECT_FLAGS) == 9 && m68k_read16(ally + OBJECT_FLAGS) == 9);
    assert(last_sound == 1 && m68k_read16(HOUSE_BASE + 0x28) == 8);
    assert(m68k_read16(TEAM + 84 + 0x32) == 1 && m68k_read8(self + ACTION) == 11);
    assert(m68k_read16(building + 0x14) == 16);
    assert(!m68k_read16(m68k_read32(BUILDING_TABLE + 4) + 0x14));
    assert(m68k_read16(m68k_read32(BUILDING_TABLE + 8) + 0x14) == 32);
    last_sound = 0;
    visibility(REVEAL, self, 0);
    assert(!last_sound && m68k_read16(HOUSE_BASE + 10) == 1);
    visibility(REVEAL, self, 2);
    assert(m68k_read8(self + VISIBILITY) == 5 && m68k_read16(ally + 12) == 1);
    m68k_write32(SELECTED_UNIT, self);
    visibility(FORGET, self, 0);
    assert(!m68k_read32(SELECTED_UNIT) && !m68k_read8(self + VISIBILITY));
    assert(!m68k_read16(HOUSE_BASE + 10) && !m68k_read16(ally + 12));
    m68k_write8(self + TEAM_NUMBER, 0xff);
    visibility(REVEAL, self, 0);
    assert(!last_sound && m68k_read16(HOUSE_BASE + 10) == 1);

    prepare();
    m68k_write8(self + OBJECT_TYPE, 18);
    visibility(REVEAL, self, 1);
    assert(!m68k_read8(self + VISIBILITY));
    m68k_write8(self + OBJECT_TYPE, 25);
    visibility(REVEAL, self, 1);
    assert(m68k_read8(self + VISIBILITY) == 2);
    visibility(FORGET, self, 1);
    m68k_write8(self + OBJECT_TYPE, 2);
    visibility(REVEAL, self, 1);
    assert(m68k_read8(self + VISIBILITY) == 10);
    m68k_write16(PLAYER_HOUSE, 1);
    m68k_write8(other + HOUSE, 3);
    m68k_write8(other + OBJECT_TYPE, 2);
    visibility(REVEAL, other, 1);
    assert(m68k_read8(other + VISIBILITY) == 255);
    m68k_write8(self + HOUSE, 1);
    m68k_write32(SELECTED_UNIT, self);
    visibility(FORGET, self, 1);
    assert(m68k_read32(SELECTED_UNIT) == self);
}

void service_tests(void) {
    visibility_tests();
    building_loss();
    request_tests();
    exit_tests();
    release_tests();
    unload_tests();
    effects();
    placement();
    nearest_building();
    pickup_tests();
    support_tests();
}
