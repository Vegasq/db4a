/* Area damage, house alerts and retaliation. */
#include "unit_fixture.h"

enum {
    HOME = 17 * 64 + 10, CELL = MAP_CELLS + 4 * HOME, TEAM = 0xff7300,
    UNIT_COUNT = 0xffdcbc, UNITS = 0xffdcc0, PLAYER_ALERT = 0x2365c
};

static void alerts(void) {
    prepare();
    m68k_write32(TEAM_TABLE, TEAM);
    m68k_write32(SP + 4, 0);
    run(0x43672);
    assert(!CPU.a[0]);
    m68k_write32(SP + 4, self);
    run(0x43672);
    assert(!CPU.a[0]);
    m68k_write8(self + TEAM_NUMBER, 2);
    run(0x43672);
    assert(CPU.a[0] == TEAM + 84);
    assert(!words(0x1b160, HOME, 0));
    m68k_write16(CELL, 34);
    m68k_write16(CELL + 2, 0x7722);
    m68k_write16(0xffc234, 0x202);
    assert(words(0x1b160, HOME, 0) == 1);
    assert(m68k_read32(CELL) == 0x00024000);
    prepare();
    m68k_write16(HOUSE_BASE + OBJECT_FLAGS, 3);
    last_sound = 0;
    assert(words(PLAYER_ALERT, 0, 0) == 1 && last_sound == 48);
    assert(m68k_read16(HOUSE_BASE + 0x2c) == 8);
    last_sound = 0;
    assert(words(PLAYER_ALERT, 0, 0) == 1 && !last_sound);
    m68k_write16(UNIT_COUNT, 1);
    m68k_write32(UNITS, self);
    assert(words(PLAYER_ALERT, 2, 0) == 1);
    assert(words(PLAYER_ALERT, 2, 0) == 0);
    /* The house iterator filters on type 0, which has no projectile.
     * Exercise the armed paths independently from the filter. */
    CPU.a[2] = self;
    CPU.a[3] = UNIT_TYPES;
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write8(self + ACTION, 3);
    assert(unit_test_step(0x236cc) == 0x236e0);
    assert(unit_test_step(0x236e0) == 0x236e8);
    assert(unit_test_step(0x236e8) == 0x236f0);
    assert(unit_test_step(0x236f0) == 0x23706);
    m68k_write8(self + ACTION, 4);
    uint32_t pc = 0x236f0;
    CPU.a[7] = SP;
    for (int i = 0; pc != 0x23706; ++i) {
        assert(i < 128);
        pc = unit_test_step(pc);
    }
    assert(CPU.a[7] == SP && m68k_read8(self + ACTION) == 11);
}

enum { SOURCE = UNIT_TAG | 2, CENTER = 0x11800a80, EFFECTS = 0xffd2fc };
static unsigned damage, hits;
bool capture_damage;

/* Capture the argument before applying damage so the target still
 * exists while testing the retaliation paths. */
uint32_t damage_callee(uint32_t pc) {
    uint32_t sp = CPU.a[7], back = m68k_read32(sp);
    assert(pc == 0x46ba6 && back == 0xaa18 && m68k_read32(sp + 4) == self);
    ++hits;
    damage = m68k_read16(sp + 8);
    assert(!m68k_read16(sp + 10));
    CPU.a[7] += 4;
    return back;
}

static void arrange(unsigned type) {
    prepare();
    init_sprites();
    run(0xb064);
    m68k_write32(TEAM_TABLE, TEAM);
    m68k_write8(self + OBJECT_TYPE, type);
    m68k_write8(other + OBJECT_TYPE, 2);
    m68k_write8(other + HOUSE, 0);
    m68k_write16(UNIT_COUNT, 1);
    m68k_write32(UNITS, self);
    hits = damage = last_sound = 0;
}

static void blast(unsigned kind, unsigned strength, unsigned source) {
    m68k_write16(SP + 4, kind);
    m68k_write32(SP + 6, CENTER);
    m68k_write16(SP + 10, strength);
    m68k_write16(SP + 12, source);
    run(0xa934);
}

static void effects(void) {
    static const unsigned sounds[] = {
        0, 41, 50, 49, 56, 0, 0, 0, 57, 0, 0, 0, 0, 63, 51, 0, 0, 0, 51, 57
    };
    for (unsigned i = 0; i < sizeof sounds / sizeof *sounds; ++i) {
        arrange(2);
        blast(i, 0, 0);
        assert(!hits && last_sound == sounds[i]);
    }
    arrange(2);
    blast(6, 250, SOURCE);
    /* The first insert returns a null handle. The delay override
     * only applies once the active list is non-empty. */
    assert(!hits && m68k_read16(sx16(m68k_read16(EFFECTS)) + 10) == 20);
    blast(6, 250, SOURCE);
    assert(!hits && m68k_read16(sx16(m68k_read16(EFFECTS)) + 10) == 250);
    m68k_write8(other + OBJECT_TYPE, 11);
    blast(6, 32, SOURCE);
    assert(hits == 1 && damage == 32);
    for (unsigned i = 0; i <= 8; ++i) {
        arrange(2);
        m68k_write32(self + POSITION, CENTER + 64 * i);
        blast(0, 0x8000, 0);
        assert(hits == (i < 4) && damage == (i < 4 ? 0x8000u >> i : 0));
        hits = damage = 0;
        blast(11, 0x8000, 0);
        assert(hits == (i < 8) && damage == (i < 8 ? 0x8000u >> i : 0));
    }
    arrange(25);
    blast(13, 20, SOURCE);
    assert(!hits);
    arrange(26);
    blast(0, 20, SOURCE);
    assert(!hits);
}

static void reactions(void) {
    arrange(HARVESTER);
    blast(1, 1, SOURCE);
    assert(m68k_read16(self + MOVE_TARGET) == SOURCE);
    arrange(2);
    m68k_write8(self + ACTION, 3);
    m68k_write16(self + OBJECT_FLAGS, 0x203);
    blast(1, 1, SOURCE);
    assert(m68k_read16(self + ATTACK_TARGET) == SOURCE);
    assert(m68k_read8(self + ACTION) == 11);
    blast(1, 1, SOURCE);
    arrange(2);
    m68k_write8(self + TEAM_NUMBER, 1);
    m68k_write16(TEAM + TEAM_ORDER, 1);
    m68k_write16(TEAM + TEAM_COUNT, 3);
    blast(0, 1, SOURCE);
    assert(!m68k_read8(self + TEAM_NUMBER) && m68k_read16(TEAM + TEAM_COUNT) == 2);
    arrange(2);
    m68k_write8(self + TEAM_NUMBER, 1);
    m68k_write16(TEAM + TEAM_TARGET, UNIT_TAG | 3);
    blast(0, 1, SOURCE);
    assert(m68k_read16(TEAM + TEAM_TARGET) == SOURCE);
}

static void structures(void) {
    arrange(2);
    occupy(HOME, 0x20, 1);
    m68k_write8(building + OBJECT_TYPE, 12);
    m68k_write16(building + HIT_POINTS, 20);
    blast(2, 5, 0);
    assert(m68k_read16(SP + 4) == 15 && m68k_read16(building + HIT_POINTS) == 15);
    for (unsigned i = 0; i < 4; ++i) {
        arrange(2);
        m68k_write16(CELL, 34);
        m68k_write16(self + ATTACK_TARGET, tile_ref(HOME));
        m68k_write16(self + MOVE_TARGET, tile_ref(HOME));
        m68k_write32(0xffe016, i == 2 ? 0 : 0xabcdef);
        blast(0, i == 3 ? 140 : i == 0 ? 0 : 100, 0);
        assert(m68k_read16(CELL) == (i < 2 ? 34 : 0));
        assert(m68k_read16(self + ATTACK_TARGET) == (i < 2 ? tile_ref(HOME) : 0));
        assert(m68k_read16(self + MOVE_TARGET) == m68k_read16(self + ATTACK_TARGET));
    }
}

static uint32_t building_hit(uint32_t address, int amount) {
    m68k_write32(SP + 4, address);
    m68k_write16(SP + 8, amount);
    return run(0xf8d6);
}

static void building_damage(void) {
    prepare();
    assert(!building_hit(0, 10));
    m68k_write16(building + HIT_POINTS, 100);
    assert(!building_hit(building, 0));
    m68k_write16(0xffc018, 1);
    assert(!building_hit(building, 10) && m68k_read16(building + HIT_POINTS) == 100);
    m68k_write16(0xffc018, 0);
    assert(!building_hit(building, 10) && m68k_read16(building + HIT_POINTS) == 90);
    for (unsigned owner = 0; owner < 4; ++owner) {
        prepare();
        m68k_write16(PLAYER_HOUSE, owner);
        m68k_write8(building + HOUSE, owner);
        m68k_write16(building + HIT_POINTS, 5);
        m68k_write8(building + LINKED_UNIT, 255);
        m68k_write8(building + OBJECT_TYPE, owner == 0 ? 9 : 14);
        m68k_write32(0xffc578, building);
        m68k_write16(0xffc05e, 2);
        assert(building_hit(building, 5));
        assert(m68k_read16(building + 0x22) == 1 && !m68k_read32(0xffc578));
        assert(m68k_read16(0xffc05e) == (owner ? 1 : 0) && m68k_read16(0xffc09a) == 1);
        assert(last_sound == (owner < 3 ? 22 + owner : 0xffff));
        assert(!building_hit(building, 1));
    }
    prepare();
    m68k_write16(0xffc050, 8);
    m68k_write8(building + HOUSE, 2);
    m68k_write8(building + LINKED_UNIT, 255);
    m68k_write8(building + OBJECT_TYPE, 12);
    m68k_write16(building + HIT_POINTS, 1);
    m68k_write32(HOUSE_BASE + 140 + HOUSE_CREDITS, 400);
    m68k_write32(HOUSE_BASE + 140 + HOUSE_STORAGE, 2000);
    assert(building_hit(building, 200));
    assert(last_sound == 21 && m68k_read16(0xffc09c) == 1 && m68k_read16(0xffc05e) == 4);
    assert(m68k_read32(HOUSE_BASE + 140 + HOUSE_CREDITS) >= 600);
}

static void building_cleanup(void) {
    prepare();
    m68k_write32(SP + 4, 0);
    run(0xf59e);
    run(0x10cdc);

    m68k_write16(UNIT_COUNT, 1);
    m68k_write32(UNITS, self);
    m68k_write16(self + OBJECT_LINK, BUILDING_TAG);
    m68k_write16(self + ATTACK_TARGET, BUILDING_TAG);
    m68k_write16(self + MOVE_TARGET, BUILDING_TAG);
    m68k_write32(TEAM_TABLE, TEAM);
    m68k_write16(0xffdc5c, 1);
    m68k_write32(0xffdc60, TEAM);
    m68k_write16(TEAM + TEAM_TARGET, BUILDING_TAG);
    m68k_write32(SP + 4, building);
    run(0x10cdc);
    assert(!m68k_read16(self + ATTACK_TARGET) && !m68k_read16(self + MOVE_TARGET));
    assert(m68k_read16(TEAM + TEAM_TARGET) == BUILDING_TAG);
    assert(m68k_read16(self + OBJECT_LINK) == BUILDING_TAG);

    /* Supply an untagged comparison operand at each branch to check
     * the cleanup bodies independently of the extension mismatch. */
    CPU.d[3] = 1;
    CPU.a[2] = TEAM;
    m68k_write16(TEAM + TEAM_TARGET, 1);
    assert(unit_test_step(0x10d70) == 0x10d80);
    assert(unit_test_step(0x10d80) == 0x10d86 && !m68k_read16(TEAM + TEAM_TARGET));
    CPU.d[0] = 1;
    CPU.a[2] = self;
    assert(unit_test_step(0x10d22) == 0x10d2e);
    assert(unit_test_step(0x10d2e) == 0x23e04);

    prepare();
    m68k_write32(SP + 4, building);
    uint32_t child = m68k_read32(BUILDING_TABLE + 4);
    m68k_write8(building + OBJECT_TYPE, 8);
    m68k_write8(building + LINKED_UNIT, 1);
    m68k_write8(child + LINKED_UNIT, 255);
    run(0xf59e);
    assert(m68k_read16(child + 0x22) == 1 && m68k_read8(building + LINKED_UNIT) == 255);

    prepare();
    m68k_write32(SP + 4, building);
    m68k_write8(building + LINKED_UNIT, 1);
    m68k_write8(self + LINKED_UNIT, 255);
    m68k_write16(UNIT_COUNT, 1);
    m68k_write32(UNITS, self);
    run(0xf59e);
    assert(!m68k_read16(self + OBJECT_FLAGS));
}

static unsigned hit_unit(unsigned amount, bool impact) {
    m68k_write32(SP + 4, self);
    m68k_write16(SP + 8, amount);
    m68k_write16(SP + 10, impact);
    return run(0x46ba6);
}

static void unit_damage(void) {
    arrange(4);
    m68k_write16(self + HIT_POINTS, 20);
    m68k_write16(PLAYER_HOUSE, 2);
    m68k_write16(0xffc018, 1);
    assert(!hit_unit(10, false) && m68k_read16(self + HIT_POINTS) == 20);
    m68k_write16(0xffc018, 0);
    blast(0, 8, 0);
    assert(m68k_read16(self + HIT_POINTS) == 12);
    assert(!hit_unit(0xffff, false) && m68k_read16(self + HIT_POINTS) == 13);

    /* Each movement class uses a distinct path for lethal damage. */
    const unsigned types[] = {4, 9, 16, 13, 1};
    for (unsigned i = 0; i < sizeof types / sizeof *types; ++i) {
        arrange(types[i]);
        m68k_write16(self + HIT_POINTS, 1);
        m68k_write8(self + AMOUNT, 96);
        assert(hit_unit(i + 1, false) == 1);
        assert(!m68k_read16(self + HIT_POINTS) && m68k_read8(self + ACTION) == 10);
    }

    arrange(9);
    m68k_write16(self + HIT_POINTS, 150);
    m68k_write8(self + ACTION, 8);
    assert(!hit_unit(24, true) && m68k_read8(self + ACTION) == 0);
    assert(!hit_unit(25, true) && last_sound == 41);
    assert(!(m68k_read16(self + OBJECT_FLAGS) & 8));
    assert(!hit_unit(2, false) && (m68k_read16(self + OBJECT_FLAGS) & 8));
    arrange(13);
    m68k_write16(self + HIT_POINTS, 30);
    assert(!hit_unit(1, false) && (m68k_read16(self + OBJECT_FLAGS) & 8));

    arrange(23);
    m68k_write16(self + HIT_POINTS, 2);
    assert(!hit_unit(1, true) && m68k_read16(self + HIT_POINTS) == 2);
    /* This ROM marks type 23 invulnerable. Exercise its continuation
     * separately, including the sign test on the link byte. */
    CPU.a[2] = self;
    m68k_write8(self + LINKED_UNIT, 255);
    assert(unit_test_step(0x46d54) == 0x46d64);
    m68k_write8(self + LINKED_UNIT, 1);
    assert(unit_test_step(0x46d54) == 0x46d5a);

    for (unsigned type = 2; type <= 3; ++type) {
        arrange(type);
        uint32_t counts = m68k_read32(0x4aa06 + 8);
        m68k_write8(counts + type, 1);
        m68k_write16(self + HIT_POINTS, 10);
        /* The next draw from this state is 13, below
         * house 2's transition threshold. */
        m68k_write32(0xffe016, 0x579b77);
        assert(!hit_unit(1, false));
        assert(m68k_read8(self + OBJECT_TYPE) == type + 2);
        assert(m68k_read16(self + HIT_POINTS) == (type == 2 ? 20 : 45));
        assert(!m68k_read8(counts + type) && m68k_read8(counts + type + 2) == 1);
        assert(m68k_read8(self + ACTION) == 2);
    }
    arrange(25);
    m68k_write16(self + HIT_POINTS, 1000);
    assert(!hit_unit(1, false) && !m68k_read16(self + ATTACK_TARGET));
    m68k_write32(0xffe016, 0xabcdef);
    m68k_write16(MAP_CELLS + 4 * (HOME + 4 * 64 + 5), 127);
    assert(!hit_unit(1, false));
    assert(m68k_read16(self + ATTACK_TARGET) == tile_ref(HOME + 4 * 64 + 5));
    assert(!hit_unit(500, false) && m68k_read8(self + ACTION) == 10);
}

static void power_and_storage(void) {
    prepare();
    uint32_t counts = m68k_read32(0x4a9f2);
    m68k_write8(counts + 12, 2);
    m68k_write8(counts + 17, 3);
    words(0x235de, 0, 0);
    assert(m68k_read32(HOUSE_BASE + HOUSE_STORAGE) == 5010);
    m68k_write8(counts + 12, 255);
    m68k_write8(counts + 17, 254);
    words(0x235de, 0, 0);
    assert(m68k_read32(HOUSE_BASE + HOUSE_STORAGE) == (uint32_t)-3005);
    m68k_write16(HOUSE_BASE + 70 + OBJECT_FLAGS, 0);
    words(0x1048c, 1, 0);
    m68k_write32(0xffc054, 42);
    words(0x1048c, 0, 0);
    assert(!m68k_read32(0xffc054));
    m68k_write16(0xffd318, 3);
    for (int i = 0; i < 3; ++i) {
        uint32_t b = m68k_read32(BUILDING_TABLE + 4*i);
        m68k_write32(0xffd31c + 4*i, b);
        m68k_write16(b, i);
        m68k_write8(b + OBJECT_TYPE, i == 0 ? 9 : i == 1 ? 12 : 17);
        m68k_write16(b + OBJECT_FLAGS, 1);
    }
    const uint16_t hp[] = {100, 200, 300, 399, 400};
    const uint16_t production[] = {50, 50, 75, 99, 100};
    for (unsigned i = 0; i < 5; ++i) {
        m68k_write16(building + HIT_POINTS, hp[i]);
        words(0x1048c, 0, 0);
        assert(m68k_read16(HOUSE_BASE + 0x1a) == production[i]);
        assert(m68k_read16(HOUSE_BASE + 0x1c) == 35);
        assert(m68k_read32(HOUSE_BASE + HOUSE_STORAGE) == 2005);
    }
}

static void remove_footprints(void) {
    prepare();
    m68k_write32(SP + 4, 0);
    run(0xf71a);
    const unsigned kinds[] = {9, 12, 17, 18, 11, 14};
    for (unsigned i = 0; i < sizeof kinds / sizeof *kinds; ++i) {
        prepare();
        run(0xb064);
        uint32_t another = m68k_read32(BUILDING_TABLE + 4);
        m68k_write16(0xffd318, 2);
        m68k_write32(0xffd31c, building);
        m68k_write32(0xffd320, another);
        m68k_write32(0xffc578, building);
        m68k_write32(0xffc57c, building);
        m68k_write32(building + POSITION, CENTER);
        m68k_write8(building + OBJECT_TYPE, kinds[i]);
        m68k_write8(building + LINKED_UNIT, 255);
        m68k_write16(HOUSE_BASE + 0x32, 4);
        uint32_t counts = m68k_read32(0x4a9f2);
        m68k_write8(counts + kinds[i], 1);
        uint32_t record = m68k_read32(BUILDING_TYPES + 4*kinds[i]);
        unsigned layout = m68k_read16(record + FOOTPRINT);
        unsigned size = m68k_read16(FOOTPRINT_SIZES + 2*layout);
        for (unsigned j = 0; j < size; ++j)
            occupy(HOME + m68k_read16(FOOTPRINT_CELLS + 18*layout + 2*j), 0x20, 1);
        m68k_write32(SP + 4, building);
        run(0xf71a);
        for (unsigned j = 0; j < size; ++j) {
            uint32_t cell = CELL + 4*m68k_read16(FOOTPRINT_CELLS + 18*layout + 2*j);
            assert(!(m68k_read16(cell + 2) & 0x20ff));
        }
        assert(!m68k_read32(0xffc578) && !m68k_read32(0xffc57c));
        assert(!m68k_read16(building + OBJECT_FLAGS) && !m68k_read8(counts + kinds[i]));
        assert(m68k_read16(0xffd318) == 1 && m68k_read32(0xffd31c) == another);
        assert(m68k_read16(HOUSE_BASE + 0x36) == kinds[i] && m68k_read16(HOUSE_BASE + 0x38) == HOME);
    }
    prepare();
    m68k_write16(building + OBJECT_FLAGS2, 16);
    m68k_write32(building + POSITION, CENTER);
    m68k_write16(0xffc224, 5);
    m68k_write32(SP + 4, building);
    m68k_write16(CELL, 0x0834);
    run(0xde04);
    assert(m68k_read16(CELL) == 0x34);
}

void blast_tests(void) {
    alerts();
    capture_damage = true;
    effects();
    reactions();
    structures();
    capture_damage = false;
    building_damage();
    building_cleanup();
    unit_damage();
    power_and_storage();
    remove_footprints();
}
