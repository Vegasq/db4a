/* Firing, target and route scenarios. The differential checker executes
 * every native step, including the calls and their argument writes.
 * For the route consumer tests, inject specific pathfinder outputs,
 * including truncated and failed routes. test_world exercises the
 * actual search and its consumer together. */
#include "unit_fixture.h"
#include <string.h>

bool scripted_route;

enum {
    FIRE = 0x447e2, MOVE = 0x452c2, COST = 0x4526c, TARGET = 0x47bcc,
    SEARCH = 0xff7300, PATH = 0xff7400, OTHER = UNIT_TAG | 2,
    HOME = 17 * 64 + 10, GOAL = 20 * 64 + 14
};
static struct {
    uint16_t weapon, damage;
    uint16_t start, goal, length, launched, requested;
    uint32_t projectile, transport;
} world;

static void scene(void) {
    prepare();
    memset(&world, 0, sizeof world);
    last_sound = 0;
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write8(other + OBJECT_TYPE, 2);
    m68k_write16(self + ATTACK_TARGET, OTHER);
    m68k_write16(self + MOVE_TARGET, OTHER);
    m68k_write8(self + ROUTE, 0xff);
    m68k_write16(INFO + RANGE, 7);
    m68k_write16(INFO + DAMAGE, 101);
    m68k_write16(INFO + RELOAD, 11);
    m68k_write16(INFO + PROJECTILE, 23);
    m68k_write16(INFO + FIRE_SOUND, 17);
    m68k_write16(INFO + MAX_HIT_POINTS, 100);
    m68k_write16(self + HIT_POINTS, 51);
    world.projectile = m68k_read32(UNIT_TABLE + 12);
    m68k_write16(world.projectile + OBJECT_ID, 3);
    m68k_write16(world.projectile + OBJECT_FLAGS, 3);
    m68k_write8(PATH, 0xff);
    world.length = 1;
}

/* Assert outgoing service parameters before supplying a result. */
uint32_t action_callee(uint32_t pc) {
    uint32_t sp = CPU.a[7], arg = sp + 4;
    uint32_t back = m68k_read32(sp);
    if (back == 0x483da || back == 0x484d0) {
        assert(pc == 0x468b2 && m68k_read16(arg) == 0xffff);
        if (m68k_read32(SCRIPT_OBJECT) == building) return turret_callee(pc);
        assert(m68k_read16(arg + 4) == m68k_read8(self + HOUSE));
        world.weapon = m68k_read16(arg + 2);
        world.damage = CPU.d[6];
        world.launched++;
        CPU.a[0] = world.projectile;
        if (world.projectile) {
            m68k_write32(world.projectile + POSITION, m68k_read32(arg + 6));
            m68k_write8(world.projectile + OBJECT_TYPE, world.weapon);
        }
        CPU.a[7] += 4;
        return back;
    }
    if ((back >= 0x44602 && back <= 0x447d8) || (back >= 0x4583a && back <= 0x45874) ||
        back == 0x45ebc ||
        (back >= 0x43d80 && back <= 0x43fda) || back == 0x4865a ||
        (back >= 0xd1ea && back <= 0xd64c) || (back >= 0x43fe0 && back <= 0x44352) ||
        (back >= 0x4869c && back <= 0x48706))
        return world_callee(pc);
    switch (pc) {
    case 0xa934:
        assert(m68k_read32(arg + 2) == m68k_read32(self + POSITION));
        break;
    case 0x12aae:
        world.start = m68k_read16(arg);
        world.goal = m68k_read16(arg + 2);
        assert(m68k_read32(arg + 4) == 0xffde5c && m68k_read16(arg + 8) == 40);
        assert(m68k_read32(arg + 10) == COST && m68k_read16(arg + 14) == 255);
        CPU.a[0] = SEARCH;
        m68k_write16(SEARCH + 4, world.length);
        m68k_write32(SEARCH + 6, PATH);
        break;
    case 0x468b2:
        if (back != 0x487ca || m68k_read32(SCRIPT_OBJECT) == building) return world_callee(pc);
        assert(m68k_read16(arg) == 0xffff && !m68k_read16(arg + 2) && m68k_read16(arg + 4) == 2);
        assert(!m68k_read32(arg + 6) && m68k_read16(arg + 10) == 96 && m68k_read16(0xffc148) == 1);
        world.requested++;
        CPU.a[0] = world.transport;
        break;
    default:
        return world_callee(pc);
    }
    CPU.a[7] += 4;
    return back;
}

static void target(uint32_t unit, uint16_t ref) {
    m68k_write32(SP + 4, unit);
    m68k_write16(SP + 8, ref);
    run(TARGET);
}

static void tiles_and_targets(void) {
    scene();
    assert(words(0x2e1f6, 0, 0) == 0);
    assert((uint16_t)words(0x2e1f6, tile_ref(GOAL), 0) == GOAL);
    assert((uint16_t)words(0x2e1f6, OTHER, 0) == GOAL);
    assert((uint16_t)words(0x2e1f6, BUILDING_TAG, 0) == 32 * 64 + 18);
    assert((uint16_t)words(0x2e3b2, OTHER, 0) == 2);
    assert((uint16_t)words(0x2e3b2, 0xffff, 0) == 4095);
    assert((uint16_t)words(0x114ec, HOME, GOAL) == 5);
    assert((uint16_t)words(0x114ec, GOAL, HOME) == 5);
    assert((uint16_t)words(0x114ec, HOME, HOME + 65 * 2 + 64) == 4);
    assert(!words(0x5798, 0, 0) && !words(0x5798, 127, 0));
    assert(!words(0x5798, 1, 0) && !words(0x5798, 4033, 0));
    assert(words(0x5798, 65, 0) == 1 && words(0x5798, 4030, 0) == 1);
    for (int i = 0; i < 3; i++) {
        uint32_t lookup = i == 0 ? 0x1a8d8 : i == 1 ? 0x1a934 : 0x1a96e;
        words(lookup, 4096, 0);
        assert(!CPU.a[0]);
        occupy(GOAL, 0, 0);
        words(lookup, GOAL, 0);
        assert(!CPU.a[0]);
        occupy(GOAL, 0x30, 3);
        words(lookup, GOAL, 0);
        assert(CPU.a[0] == (i == 2 ? m68k_read32(BUILDING_TABLE + 8) : other));
    }
    occupy(GOAL, 0x20, 1);
    words(0x1a8d8, GOAL, 0);
    assert(CPU.a[0] == building);
    target(0, OTHER);
    target(self, 0);
    target(self, OTHER);
    m68k_write8(self + OBJECT_TYPE, 16);
    target(self, BUILDING_TAG);
    assert(m68k_read16(self + ATTACK_TARGET) == OTHER);
    m68k_write8(self + OBJECT_TYPE, 2);
    target(self, tile_ref(GOAL));
    assert(m68k_read16(self + ATTACK_TARGET) == BUILDING_TAG);
    occupy(GOAL, 0x10, 3);
    target(self, tile_ref(GOAL));
    assert(m68k_read16(self + ATTACK_TARGET) == OTHER);
    occupy(GOAL, 0, 0);
    target(self, tile_ref(GOAL));
    assert(m68k_read16(self + MOVE_TARGET) == tile_ref(GOAL));
    target(self, UNIT_TAG | 1);
    assert(m68k_read16(self + ATTACK_TARGET) == tile_ref(HOME));
    m68k_write8(other + OBJECT_TYPE, 0);
    target(self, OTHER);
    assert(m68k_read16(self + ATTACK_TARGET) == tile_ref(HOME));
    m68k_write8(self + OBJECT_TYPE, 3);
    target(self, OTHER);
    assert(m68k_read16(self + ATTACK_TARGET) == OTHER);
    m68k_write8(self + OBJECT_TYPE, 9);
    target(self, BUILDING_TAG);
    assert(m68k_read16(self + ATTACK_TARGET) == BUILDING_TAG);
    assert(m68k_read16(self + MOVE_TARGET) == OTHER);
    assert(callback(0x44c44, 80) == 0 && m68k_read8(self + BODY_GOAL) == 80);
}

static void aim(int offset, int turret) {
    m68k_write32(SP + 4, m68k_read32(self + POSITION));
    m68k_write32(SP + 8, m68k_read32(other + POSITION));
    uint8_t angle = run(0x115f4) + offset;
    m68k_write16(INFO + TYPE_FLAGS, turret ? TURRET_FLAG : 0);
    m68k_write8(self + (turret ? TURRET_DIRECTION : BODY_DIRECTION), angle);
    m68k_write8(self + (turret ? TURRET_GOAL : BODY_GOAL), angle);
}

static void aim_tests(void) {
    scene();
    m68k_write16(self + ATTACK_TARGET, 0);
    assert(!callback(FIRE, 0));
    m68k_write16(self + ATTACK_TARGET, 0x4066);
    assert(!callback(FIRE, 0));
    m68k_write16(self + ATTACK_TARGET, tile_ref(HOME));
    assert(!callback(FIRE, 0));
    m68k_write16(self + ATTACK_TARGET, tile_ref(GOAL));
    m68k_write8(self + FIRE_DELAY, 1);
    assert(!callback(FIRE, 0));
    occupy(GOAL, 0x10, 3);
    assert(!callback(FIRE, 0));
    for (int turret = 0; turret < 2; turret++) {
        scene();
        aim(0, turret);
        m68k_write8(self + (turret ? TURRET_GOAL : BODY_GOAL), 1);
        assert(!callback(FIRE, 0));
        aim(-8, turret);
        assert(!callback(FIRE, 0));
        aim(7, turret);
        m68k_write16(INFO + RANGE, 5);
        assert(!callback(FIRE, 0));
        m68k_write16(INFO + RANGE, 6);
        assert(callback(FIRE, 0) == 1);
    }
    scene();
    aim(30, 0);
    m68k_write16(INFO + MOVEMENT_CLASS, 4);
    assert(callback(FIRE, 0) == 1);
    scene();
    aim(30, 0);
    m68k_write8(other + OBJECT_TYPE, 0);
    assert(callback(FIRE, 0) == 1);
}

static uint32_t launch(unsigned weapon, unsigned damage, unsigned target) {
    m68k_write32(SP + 4, m68k_read32(self + POSITION));
    m68k_write16(SP + 8, weapon);
    m68k_write16(SP + 10, m68k_read8(self + HOUSE));
    m68k_write16(SP + 12, damage);
    m68k_write16(SP + 14, target);
    run(0x4834a);
    return CPU.a[0];
}

static void projectile_tests(void) {
    scene();
    assert(!launch(17, 20, OTHER) && !launch(25, 20, OTHER));
    assert(!launch(19, 20, 0) && !world.launched);
    world.projectile = 0;
    assert(!launch(19, 20, OTHER) && world.launched == 1);
    for (unsigned type = 18; type <= 24; ++type) {
        scene();
        uint32_t shot = world.projectile;
        unsigned damage = type == 24 ? 15 : 16;
        if (type == 19) m68k_write32(0xffe016, 2);
        if (type == 20) m68k_write8(other + OBJECT_TYPE, 0);
        m68k_write8(shot + VISIBILITY, 1);
        assert(launch(type, damage, OTHER) == shot && world.weapon == type);
        assert(m68k_read16(shot + HIT_POINTS) == damage);
        assert(m68k_read16(shot + ATTACK_TARGET) == (type < 23 ? OTHER : 0));
        if (type < 23) {
            assert(m68k_read32(shot + POSITION) == m68k_read32(self + POSITION));
            assert(last_sound == (type == 22 ? 64 : 42));
        } else {
            assert(m68k_read32(shot + POSITION) != m68k_read32(self + POSITION));
            assert(!!(m68k_read16(shot + OBJECT_FLAGS) & 64) == (damage > 15));
        }
        if (type == 20) assert(m68k_read8(shot + FIRE_DELAY) == 120);
        if (type == 24) assert(m68k_read8(shot + FIRE_DELAY) == 10);
        if (type != 19 && type != 21)
            assert(m68k_read32(shot + DESTINATION) == m68k_read32(other + POSITION));
    }
    scene();
    assert(launch(20, 30, tile_ref(GOAL)) == world.projectile);
    assert(m68k_read16(world.projectile + ATTACK_TARGET) == tile_ref(GOAL));
}

static void fire_tests(void) {
    for (int weapon = 18; weapon <= 26; weapon++) {
        if (weapon == 25) continue;
        scene();
        aim(0, 0);
        m68k_write16(INFO + PROJECTILE, weapon);
        if (weapon < 19 || weapon > 25) {
            assert(!callback(FIRE, 0) && !world.launched);
            continue;
        }
        assert(callback(FIRE, 0) == 1 && world.launched == 1);
        assert(world.weapon == weapon && world.damage == (weapon == 22 ? 76 : 101));
        assert(last_sound == 17 && m68k_read8(self + FIRE_DELAY) == 22);
        assert(m68k_read16(world.projectile + ORIGIN) == (UNIT_TAG | 1));
    }
    scene();
    aim(0, 0);
    world.projectile = 0;
    assert(!callback(FIRE, 0) && world.launched == 1 && !m68k_read8(self + FIRE_DELAY));
    for (int type = 9; type <= 11; type++) {
        scene();
        aim(0, type != 11);
        m68k_write8(self + OBJECT_TYPE, type);
        m68k_write8(self + 7, 0x20);
        assert(callback(FIRE, 0) == 1 && m68k_read8(self + ACTION) == 3);
        assert(m68k_read8(self + 7) == (type == 11 ? 0 : 0x40));
        assert(m68k_read8(world.projectile + LINKED_UNIT) == 9);
    }
    for (int type = 3; type <= 5; type += 2) {
        scene();
        aim(0, 0);
        m68k_write8(self + OBJECT_TYPE, type);
        m68k_write8(self + HOUSE, type);
        assert(callback(FIRE, 0) == 1);
        assert(last_sound == 42 && world.weapon == 22);
        assert(world.damage == (type == 3 ? 303 : 76));
    }
    scene();
    m68k_write32(other + POSITION, m68k_read32(self + POSITION) + 512);
    aim(0, 0);
    m68k_write8(self + OBJECT_TYPE, 3);
    m68k_write16(INFO + 0x38, 0x400);
    /* Real random draws from this seed have successive low bits 1,0,0. */
    m68k_write32(0xffe016, 2);
    assert(callback(FIRE, 0) == 1 && world.weapon == 23);
    assert(m68k_read8(self + FIRE_DELAY) == 6);
    m68k_write8(self + FIRE_DELAY, 0);
    assert(callback(FIRE, 0) == 1 && m68k_read8(self + FIRE_DELAY) == 22);
    m68k_write16(self + HIT_POINTS, 50);
    m68k_write8(self + FIRE_DELAY, 0);
    assert(callback(FIRE, 0) == 1 && m68k_read8(self + FIRE_DELAY) == 22);
    for (int i = 0; i < 3; i++) {
        scene();
        m68k_write8(self + OBJECT_TYPE, 25);
        m68k_write16(INFO + PROJECTILE, 25);
        m68k_write8(self + 0x5e, i + 1);
        if (!i) m68k_write32(SELECTED_UNIT, other);
        if (i == 2) m68k_write16(self + ATTACK_TARGET, tile_ref(GOAL));
        assert(callback(FIRE, 0) == 1);
        assert((m68k_read16(other + OBJECT_FLAGS) == 0) == (i != 2) && m68k_read16(CTX - 2) == 12);
        assert(m68k_read8(self + ACTION) == (i ? 0 : 10) && m68k_read8(self + AMOUNT) == i);
    }
}

static void path_tests(void) {
    scene();
    assert(!words(COST, GOAL, 3));
    /* A building entry costing -1 is converted to 256 by the path
     * callback. On empty sand, type 2 has speed 112 and cost 143. */
    m68k_write8(building + OBJECT_TYPE, 12);
    occupy(HOME, 0x20, 1);
    assert((uint16_t)words(COST, HOME, 3) == 256);
    occupy(HOME, 0, 0);
    m68k_write16(MAP_CELLS + HOME * 4, 127);
    assert((uint16_t)words(COST, HOME, 3) == 143);

    assert(callback(MOVE, 0) == 1);
    m68k_write32(self + DESTINATION, 1);
    assert(callback(MOVE, OTHER) == 1 && m68k_read8(self + ROUTE) == 0xff);
    m68k_write32(self + DESTINATION, 0);
    assert(!callback(MOVE, tile_ref(HOME)));
    assert(!callback(MOVE, tile_ref(0)));
    assert(!m68k_read16(self + MOVE_TARGET));

    for (int i = 0; i < 2; i++) {
        scene();
        m68k_write8(self + OBJECT_TYPE, 16);
        m68k_write8(building + OBJECT_TYPE, i ? 12 : 13);
        world.length = i ? 19 : 3;
        for (unsigned j = 0; j < world.length; j++) m68k_write8(PATH + j, 5);
        m68k_write8(PATH, 3);
        assert(callback(MOVE, BUILDING_TAG) == 1);
        assert(world.start == HOME && world.goal == 32 * 64 + 18 + (i ? 66 : 0));
        unsigned copied = i ? ROUTE_SIZE : 3;
        assert(m68k_read8(self + ROUTE + copied - 1) == 5);
        assert(m68k_read8(self + ROUTE + copied) == 0);
        assert(m68k_read8(self + BODY_GOAL) == 96 && m68k_read8(self + ROUTE) == 3);
    }
    int actions[] = {0, 3, 5, 7, 8, 9};
    for (unsigned i = 0; i < sizeof actions / sizeof *actions; i++) {
        scene();
        m68k_write8(self + OBJECT_TYPE, 16);
        m68k_write8(self + ROUTE, 3);
        if (i) occupy(GOAL, 0x10, 3);
        m68k_write8(other + ACTION, actions[i]);
        m68k_write8(PATH, 2);
        assert(callback(MOVE, tile_ref(GOAL)) == 1);
        bool cancel = actions[i] > 0 && actions[i] < 9;
        assert(m68k_read16(CTX + 20) == (cancel ? 0 : tile_ref(GOAL)));
        assert(m68k_read16(self + MOVE_TARGET) == (cancel ? 0 : OTHER));
    }

    scene();
    m68k_write8(self + ROUTE, 1);
    assert(callback(MOVE, OTHER) == 1);
    assert(m68k_read8(self + ROUTE + 5) == 0xff);
    assert(m68k_read8(self + BODY_GOAL) == 32);
    m68k_write32(other + POSITION, 0x11801a80);
    assert(callback(MOVE, OTHER) == 1);
    assert(m68k_read8(self + ROUTE + ROUTE_SIZE) == 0);
    m68k_write16(self + MOVE_TARGET, tile_ref(GOAL));
    m68k_write8(self + BODY_DIRECTION, 32);
    m68k_write16(MAP_CELLS + 4 * (HOME - 63), 34);
    assert(!callback(MOVE, OTHER) && m68k_read8(self + ROUTE) == 0xff);
    m68k_write16(MAP_CELLS + 4 * (HOME - 63), 127);
    m68k_write8(PATH, 1);
    m68k_write8(PATH + 1, 5);
    world.length = 2;
    assert(callback(MOVE, OTHER) == 1 && m68k_read8(self + ROUTE) == 5);
    assert(m68k_read8(self + ROUTE + 15) == 0xff);
}

static void failed_route_tests(void) {
    for (int attack = 0; attack < 2; attack++) {
        scene();
        m68k_write32(self + POSITION, 0x11800080);
        m68k_write8(self + OBJECT_TYPE, 25);
        if (!attack) m68k_write16(self + ATTACK_TARGET, 0);
        assert(callback(MOVE, OTHER) == 1);
        assert(m68k_read16(CTX - 2) == 720 && (m68k_read16(self + OBJECT_FLAGS) == 0) == attack);
        assert(!m68k_read16(self + MOVE_TARGET));
    }

    scene();
    m68k_write16(PLAYER_HOUSE, 2);
    assert(callback(MOVE, OTHER) == 1 && m68k_read8(self + ACTION) == 3);
    assert(!m68k_read16(self + ATTACK_TARGET));
    scene();
    m68k_write16(self + OBJECT_LINK, BUILDING_TAG);
    m68k_write8(building + OBJECT_TYPE, 12);
    m68k_write8(self + ACTION, 11);
    assert(callback(MOVE, OTHER) == 1 && m68k_read8(self + ACTION) == 11);
    assert(!m68k_read16(self + ATTACK_TARGET));
    scene();
    assert(callback(MOVE, OTHER) == 1 && m68k_read8(self + ACTION) == 4);

    /* Take both copies of the request sequence. The script object's
     * building link and the unit's existing transport can differ. */
    for (int via_building = 0; via_building < 2; via_building++) {
        for (int existing = 0; existing < 3; existing++) {
            scene();
            if (via_building) {
                m68k_write32(SCRIPT_OBJECT, other);
                m68k_write16(other + OBJECT_LINK, BUILDING_TAG);
                m68k_write8(building + OBJECT_TYPE, 13);
            } else if (existing == 0) {
                m68k_write8(self + OBJECT_TYPE, 16);
            } else {
                m68k_write16(self + ATTACK_TARGET, 0);
            }
            if (existing) m68k_write16(self + OBJECT_LINK, OTHER);
            if (existing == 2) m68k_write8(other + OBJECT_TYPE, 0);
            if (existing == 1) world.transport = world.projectile;
            assert(callback(MOVE, OTHER) == 1);
            assert(world.requested == (existing != 2));
            if (existing == 1) {
                assert(m68k_read16(self + OBJECT_LINK) == (UNIT_TAG | 3));
                assert(m68k_read16(world.transport + OBJECT_LINK) == (UNIT_TAG | 1));
                assert(m68k_read16(world.transport + MOVE_TARGET) == (UNIT_TAG | 1));
            } else {
                assert(m68k_read16(self + OBJECT_LINK) == (existing == 2 ? OTHER : 0));
            }
        }
    }
}

void action_tests(void) {
    tiles_and_targets();
    aim_tests();
    projectile_tests();
    fire_tests();
    scripted_route = true;
    path_tests();
    failed_route_tests();
    scripted_route = false;
}
