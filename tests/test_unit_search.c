/* Delay, aim and candidate selection. The lists below are real guest
 * nodes. Each candidate is processed through the cartridge ABI, with
 * the original code run independently by the shadow checker. */
#include "unit_fixture.h"

enum {
    SEED = 0xffe016, AIM = 0x44e04, FIND = 0x43d60, SCORE_UNIT = 0x47166,
    SCORE_BUILDING = 0x10688, SCAN_UNIT = 0x4730c, SCAN_BUILDING = 0x1072c,
    UNIT_HEAD = 0xffdbe8, BUILDING_HEAD = 0xffdbdc,
    HOME = 17 * 64 + 10, GOAL = 20 * 64 + 14, OTHER = UNIT_TAG | 2
};

static void random_tests(void) {
    /* Fixed sequence, including both outcomes of each carry. The
     * byte at offset zero of the RAM word must remain untouched. */
    const uint32_t states[] = {
        0x579b77, 0xaf363b, 0x5f6d1d, 0xbeda8e, 0x7db5c7,
        0xfb6a63, 0xf7d531, 0xeeab98, 0xdc574c
    };
    const uint8_t draws[] = {0xec, 0x0d, 0x70, 0x54, 0x72, 9, 0xe4, 0x33, 0x1b};
    prepare();
    m68k_write32(SEED, 0x12abcdef);
    for (unsigned i = 0; i < sizeof draws; i++) {
        assert(run(i & 1 ? 0x4396 : 0xe42) == draws[i]);
        assert(m68k_read32(SEED) == (0x12000000 | states[i]));
    }
    for (unsigned i = 0; i < 256; i++) {
        m68k_write32(SEED, (i << 16) | ((255 - i) << 8) | i);
        CPU.a[2] = i & 1 ? 0 : 0x80000000;
        uint16_t value = i * 257;
        uint16_t scaled = callback(0x110a6, value);
        uint8_t draw = m68k_read8(SEED + 2) ^ m68k_read8(SEED + 3);
        uint32_t product = (value * (uint32_t)draw + 80) >> 8;
        assert(scaled == product / 5 && (CPU.d[0] >> 16) == product % 5);
        assert(m68k_read16(CTX - 2) == scaled);
        assert(CPU.a[2] == (i & 1 ? 0 : 0x80000000));
    }
    assert(words(0x199d8, 65535, 65535) == 65535);
    assert(words(0x199d8, 1, 175) == 0 && words(0x199d8, 1, 176) == 1);
    m68k_write32(SEED, 0xabcdef);
    assert(words(0x437e, 0, 255) == 0);  /* span wraps to zero */
    assert(m68k_read32(SEED) == states[0]);
    assert(words(0x437e, 5, 5) == 5);
    m68k_write32(SEED, 0xabcdef);
    m68k_write16(CTX + 22, 21);
    assert(callback(0x110d8, 11) == 15); /* 236 masked to 4, then add 11 */
    assert(m68k_read32(SEED) == states[0]);
}

static void aim_tests(void) {
    prepare();
    m68k_write8(self + OBJECT_TYPE, 16);
    m68k_write16(self + ATTACK_TARGET, BUILDING_TAG);
    assert(!callback(AIM, OTHER) && m68k_read16(self + ATTACK_TARGET) == BUILDING_TAG);
    m68k_write8(self + OBJECT_TYPE, 25);
    m68k_write16(self + MOVE_TARGET, tile_ref(GOAL));
    m68k_write16(self + ATTACK_TARGET, tile_ref(GOAL));
    assert(callback(AIM, OTHER) == tile_ref(GOAL));
    m68k_write32(self + POSITION, 0x14810e80);
    assert(callback(AIM, OTHER) == tile_ref(GOAL) && (CPU.d[0] >> 16) == 1);
    m68k_write32(self + POSITION, 0x14800e80);
    assert(!callback(AIM, 0));
    assert(!m68k_read16(self + ATTACK_TARGET));
    m68k_write16(self + ATTACK_TARGET, tile_ref(HOME));
    assert(!callback(AIM, 0x4066));
    assert(!m68k_read16(self + ATTACK_TARGET));
    m68k_write16(self + ATTACK_TARGET, OTHER);
    assert(!callback(AIM, 0));
    for (int turret = 0; turret < 2; turret++) {
        prepare();
        m68k_write16(INFO + TYPE_FLAGS, turret ? TURRET_FLAG : 0);
        m68k_write32(SP + 4, m68k_read32(self + POSITION));
        m68k_write32(SP + 8, m68k_read32(other + POSITION));
        uint8_t bearing = run(0x115f4);
        assert(bearing && callback(AIM, OTHER) == OTHER);
        assert(m68k_read16(self + ATTACK_TARGET) == OTHER);
        assert(m68k_read16(self + MOVE_TARGET) == (turret ? 0 : OTHER));
        assert(m68k_read8(self + BODY_GOAL) == (turret ? 0 : bearing));
        assert(m68k_read8(self + TURRET_GOAL) == bearing);
    }
}

static uint32_t score(uint32_t pc, uint32_t attacker, uint32_t candidate) {
    m68k_write32(SP + 4, attacker);
    m68k_write32(SP + 8, candidate);
    return run(pc);
}

static void scene(void) {
    prepare();
    m68k_write8(self + OBJECT_TYPE, 3);
    m68k_write8(other + OBJECT_TYPE, 2);
    m68k_write8(other + VISIBILITY, 4);
    m68k_write8(building + VISIBILITY, 4);
    m68k_write8(building + OBJECT_TYPE, 2);
    m68k_write16(PLAYER_HOUSE, 0);
}

static void filter_tests(void) {
    scene();
    assert(!words(0x23720, -1, 2) && !words(0x23720, 2, -1));
    assert(words(0x23720, 0, 0) && words(0x23720, 1, 3));
    assert(!words(0x23720, 2, 3));
    assert(!words(0x23720, 0, 2) && !words(0x23720, 2, 0));
    assert(words(0x23720, 2, 4));
    uint32_t cell = m68k_read32(TILE_MAP) + GOAL * 4;
    m68k_write16(0xffc224, 31);
    assert(!words(0x1afe6, GOAL, 0));
    m68k_write8(cell + 2, 8);
    for (unsigned overlay = 15; overlay <= 32; overlay++) {
        m68k_write16(cell, overlay << 9);
        assert(words(0x1afe6, GOAL, 0) == (unsigned)(overlay < 16 || overlay > 31));
    }
    assert(!score(SCORE_BUILDING, 0, building) && !score(SCORE_BUILDING, self, 0));
    assert(!score(SCORE_UNIT, 0, other) && !score(SCORE_UNIT, self, 0));
    m68k_write8(self + VISIBILITY, 4);
    assert(!score(SCORE_UNIT, self, self));
    m68k_write16(other + OBJECT_FLAGS, 1);
    assert(!score(SCORE_UNIT, self, other));
    m68k_write16(other + OBJECT_FLAGS, 3);
    for (int unit = 0; unit < 2; unit++) {
        uint32_t obj = unit ? other : building;
        uint32_t pc = unit ? SCORE_UNIT : SCORE_BUILDING;
        m68k_write8(obj + VISIBILITY, 0);
        assert(!score(pc, self, obj));
        m68k_write8(obj + VISIBILITY, 4);
        m68k_write8(obj + HOUSE, 2);
        assert(!score(pc, self, obj));
        m68k_write8(obj + HOUSE, 0);
        m68k_write32(obj + POSITION, m68k_read32(self + POSITION));
        assert(score(pc, self, obj) == (unit ? 40u : 400u));
        m68k_write32(obj + POSITION, m68k_read32(self + POSITION) + 512);
        assert(score(pc, self, obj) == (unit ? 21u : 200u));
    }
    m68k_write8(other + OBJECT_TYPE, 18);
    assert(!score(SCORE_UNIT, self, other));
    m68k_write8(other + OBJECT_TYPE, 0);
    m68k_write8(self + OBJECT_TYPE, 2);
    assert(!score(SCORE_UNIT, self, other));
    m68k_write8(self + OBJECT_TYPE, 3);
    assert(!score(SCORE_UNIT, self, other));
    m68k_write8(other + HOUSE, 1);
    m68k_write8(self + HOUSE, 0);
    m68k_write8(other + VISIBILITY, 1);
    assert(score(SCORE_UNIT, self, other));
    m68k_write32(other + POSITION, 0);
    assert(!score(SCORE_UNIT, self, other));
    m68k_write32(other + POSITION, 0x14800e80);
    m68k_write32(self + POSITION, 0);
    assert(!score(SCORE_UNIT, self, other));
}

/* Set up real, two-node candidate lists. The short links address the
 * signed high half of guest RAM. A head is a full 32-bit pointer. */
static void link_candidates(bool units, uint32_t first, uint32_t second) {
    uint32_t node = units ? 0xffef00 : 0xffef20;
    uint32_t field = units ? 0x4c : 0x60;
    uint32_t head = units ? UNIT_HEAD : BUILDING_HEAD;
    m68k_write32(head, first ? node : 0);
    if (!first) return;
    m68k_write16(node, m68k_read16(first + OBJECT_ID));
    m68k_write16(first + field, node);
    m68k_write16(node + 4, second ? node + 8 : 0);
    if (second) {
        m68k_write16(node + 8, m68k_read16(second + OBJECT_ID));
        m68k_write16(second + field, node + 8);
        m68k_write16(node + 12, 0);
    }
}

static uint32_t scan(uint32_t pc, uint32_t unit, uint16_t mode) {
    m68k_write32(SP + 4, unit);
    m68k_write16(SP + 8, mode);
    run(pc);
    return CPU.a[0];
}

static void scan_tests(void) {
    enum { TEAM = 0xff7300, CHOOSE = 0x2e906 };
    scene();
    m68k_write32(CURRENT_TEAM, TEAM);
    m68k_write16(TEAM + TEAM_HOUSE, 2);
    m68k_write16(0xffdcbc, 2);
    m68k_write32(0xffdcc0, other);
    m68k_write32(0xffdcc4, self);
    m68k_write8(other + HOUSE, 2);
    m68k_write8(self + TEAM_NUMBER, 1);
    assert(!callback(CHOOSE, 0));
    m68k_write8(other + HOUSE, 0);
    link_candidates(true, other, 0);
    assert(callback(CHOOSE, 0) == OTHER && m68k_read16(TEAM + TEAM_TARGET) == OTHER);
    m68k_write16(TEAM + TEAM_ORDER, 3);
    m68k_write16(TEAM + TEAM_STATE, 51);
    assert(callback(CHOOSE, 0) == OTHER && m68k_read16(TEAM + TEAM_STATE) == 51);
    scene();
    assert(!scan(SCAN_BUILDING, 0, 0) && !scan(SCAN_UNIT, 0, 0));
    scan(0x48f00, 0, 0);
    assert(!CPU.d[0]);
    assert((uint16_t)words(0x20688, 0, 0) == 0);
    assert(!callback(FIND, 4) && !callback(FIND, 0));
    assert(m68k_read16(self + ORIGIN) == tile_ref(HOME));
    link_candidates(true, other, 0);
    assert(callback(FIND, 4) == OTHER && callback(FIND, 0) == OTHER);
    assert(!callback(FIND, 1));  /* distance 5.5, range 3 */
    assert(callback(FIND, 2) == OTHER);
    m68k_write16(self + ORIGIN, tile_ref(65));
    assert(!callback(FIND, 2));
    m68k_write32(other + POSITION, m68k_read32(self + POSITION) + 3 * 256);
    assert(callback(FIND, 1) == OTHER);
    /* At two tiles, the candidate can also reach us. $0474E8 now
     * receives 1 instead of 0 for its map bounds check. */
    m68k_write32(other + POSITION, m68k_read32(self + POSITION) + 2 * 256);
    assert(callback(FIND, 1) == OTHER);
    m68k_write32(other + POSITION, m68k_read32(self + POSITION));
    assert(!callback(FIND, 0));
    m68k_write32(other + POSITION, 0);
    assert(!callback(FIND, 0));
    m68k_write32(other + POSITION, 0x14800e80);
    m68k_write16(other + OBJECT_FLAGS, 1);
    assert(!callback(FIND, 0));
    m68k_write16(other + OBJECT_FLAGS, 3);
    m68k_write8(other + VISIBILITY, 0);
    assert(!callback(FIND, 0));
    m68k_write8(other + VISIBILITY, 4);
    m68k_write8(other + OBJECT_TYPE, 0);
    m68k_write8(self + OBJECT_TYPE, 2);
    assert(!callback(FIND, 0));
    m68k_write8(self + OBJECT_TYPE, 3);
    assert(callback(FIND, 0) == OTHER);

    scene();
    link_candidates(false, building, 0);
    assert(callback(FIND, 0) == BUILDING_TAG);
    assert(!callback(FIND, 1) && !callback(FIND, 2));
    assert(!callback(FIND, 3));
    assert(callback(FIND, 4) == BUILDING_TAG);
    m68k_write32(building + POSITION, m68k_read32(self + POSITION));
    assert(callback(FIND, 1) == BUILDING_TAG && callback(FIND, 2) == BUILDING_TAG);
    link_candidates(true, other, 0);
    assert(callback(FIND, 0) == BUILDING_TAG && callback(FIND, 4) == BUILDING_TAG);
    m68k_write8(building + OBJECT_TYPE, 0);
    assert(callback(FIND, 0) == OTHER);
    m68k_write8(self + OBJECT_TYPE, 8);
    assert(callback(FIND, 0) == OTHER && callback(FIND, 4) == BUILDING_TAG);
    assert(!callback(FIND, 3));

    /* Building score 5 and unit score 40 / 10 + 1 are equal. */
    m68k_write8(self + OBJECT_TYPE, 3);
    m68k_write32(other + POSITION, m68k_read32(self + POSITION) + 10 * 256);
    assert(callback(FIND, 0) == BUILDING_TAG);

    uint32_t third = m68k_read32(UNIT_TABLE + 12);
    uint32_t next = m68k_read32(BUILDING_TABLE + 4);
    m68k_write16(third + OBJECT_ID, 3);
    m68k_write16(third + OBJECT_FLAGS, 3);
    m68k_write8(third + OBJECT_TYPE, 2);
    m68k_write8(third + VISIBILITY, 4);
    m68k_write32(third + POSITION, m68k_read32(other + POSITION));
    m68k_write16(next + OBJECT_ID, 1);
    m68k_write8(next + VISIBILITY, 4);
    m68k_write32(next + POSITION, m68k_read32(building + POSITION));
    link_candidates(true, other, third);
    link_candidates(false, building, next);
    assert(scan(SCAN_UNIT, self, 0) == other);
    assert(scan(SCAN_BUILDING, self, 0) == next);
    link_candidates(true, third, other);
    link_candidates(false, next, building);
    assert(scan(SCAN_UNIT, self, 0) == third);
    assert(scan(SCAN_BUILDING, self, 0) == building);
    m68k_write8(next + OBJECT_TYPE, 2);
    assert(scan(SCAN_BUILDING, self, 0) == next);
}

/* The available type tables never reach the score cap. Exercise the
 * cap and alternate rank calculation at their own boundaries. */
static void isolated_scores(void) {
    prepare();
    CPU.a[7] = SP;
    CPU.d[3] = 32001;
    assert(unit_test_step(0x10716) == 0x1071c);
    assert(unit_test_step(0x1071c) == 0x10726 && (uint16_t)CPU.d[0] == 32000);
    assert(unit_test_step(0x472f6) == 0x472fc);
    assert(unit_test_step(0x472fc) == 0x47306 && (uint16_t)CPU.d[0] == 32000);

    /* Both 0 and 1 are out of bounds at $474E8 in the replay. Supply
     * a positive result to the continuation and use a RAM type record. */
    int values[] = {32001, 400, -101};
    int expected[] = {32000, 101, -24};
    for (unsigned i = 0; i < 3; i++) {
        CPU.d[0] = 1;
        CPU.a[5] = INFO;
        m68k_write16(INFO + 0x2e, values[i]);
        m68k_write16(SP + 10, i ? 4 : 1);
        uint32_t pc = 0x474f0;
        for (int guard = 0; pc != 0x47522; guard++) {
            assert(guard < 12);
            pc = unit_test_step(pc);
        }
        assert((int16_t)CPU.d[4] == expected[i] && CPU.a[7] == SP);
    }
}

static int16_t worm_value(uint32_t source, uint32_t target) {
    m68k_write32(SP + 4, source);
    m68k_write32(SP + 8, target);
    return run(0x4754e);
}

static void worm_tests(void) {
    prepare();
    enum { TILE = HOME + 1, LIST = 0xffdcc0 };
    m68k_write8(self + OBJECT_TYPE, 25);
    m68k_write16(0xffc224, 111);
    m68k_write32(other + POSITION, 0x11800b80);
    m68k_write8(other + OBJECT_TYPE, 2);
    assert(!worm_value(0, other) && !worm_value(self, 0) && !worm_value(self, other));
    occupy(TILE, 8, 0);
    m68k_write16(MAP_CELLS + 4*TILE, 124);
    assert(!worm_value(self, other));
    m68k_write16(MAP_CELLS + 4*TILE, 127);
    assert(worm_value(self, other) == 200);
    m68k_write8(other + SPEED, 1);
    assert(worm_value(self, other) == 800);
    m68k_write8(other + SPEED, 0);
    m68k_write8(other + FIRE_DELAY, 1);
    m68k_write8(other + OBJECT_TYPE, 7);
    assert(worm_value(self, other) == 8000);
    m68k_write8(other + OBJECT_TYPE, 16);
    assert(worm_value(self, other) == 8000);
    m68k_write8(other + OBJECT_TYPE, 13);
    assert(worm_value(self, other) == (int16_t)40000);
    m68k_write8(other + FIRE_DELAY, 0);
    m68k_write32(other + POSITION, m68k_read32(self + POSITION));
    occupy(HOME, 8, 0);
    m68k_write16(MAP_CELLS + 4*HOME, 127);
    assert(worm_value(self, other) == 10000);
    m68k_write32(other + POSITION, 0x11800d80);
    occupy(HOME + 3, 8, 0);
    m68k_write16(MAP_CELLS + 4*(HOME + 3), 127);
    assert(worm_value(self, other) == 1666);
    assert(!worm_value(self, self));
    m68k_write16(0xffdcbc, 2);
    m68k_write32(LIST, other);
    m68k_write32(LIST + 4, self);
    assert(callback(0x45ec6, 0) == OTHER);
    uint32_t third = m68k_read32(UNIT_TABLE + 12);
    m68k_write32(LIST + 4, third);
    m68k_write16(third, 3);
    m68k_write8(third + OBJECT_TYPE, 13);
    m68k_write16(third + OBJECT_FLAGS, 3);
    m68k_write32(third + POSITION, m68k_read32(other + POSITION));
    assert(callback(0x45ec6, 0) == (UNIT_TAG | 3));
    m68k_write16(MAP_CELLS + 4*(HOME + 3), (111 << 9) | 127);
    assert(!callback(0x45ec6, 0));
}

void search_tests(void) {
    random_tests();
    aim_tests();
    filter_tests();
    scan_tests();
    isolated_scores();
    worm_tests();
}
