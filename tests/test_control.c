/* Team and target lists during selection, removal and changes of owner. */
#include "unit_fixture.h"
#include "objects.h"

enum {
    TEAM = 0xff7300, SELF = UNIT_TAG | 1, OTHER = UNIT_TAG | 2,
    NODE = 0xffd720, FREE = 0xffdbd0, ENEMY = 0xffdbe4, ALLY = 0xffdbe8,
    ADD = 0x2058a, REMOVE = 0x207dc, CLEAR = 0x4900e, RELEASE = 0x49136,
    DECREASE = 0x47a5a, DEVIATION = 0x5f, ORIGINAL = 0x74, COUNTS = 0x4aa06
};

static uint32_t invoke(uint32_t pc, uint32_t unit, unsigned arg) {
    m68k_write32(SP + 4, unit);
    m68k_write16(SP + 8, arg);
    return run(pc);
}

static void target_list_tests(void) {
    prepare();
    run(0x20608);
    assert(m68k_read32(FREE) == NODE && !m68k_read16(NODE + 2));
    assert(!m68k_read16(NODE + 6*199 + 4));
    for (int i = 1; i < 200; ++i) {
        uint32_t addr = NODE + i*6;
        assert(sx16(m68k_read16(addr - 2)) == (addr | 0xff000000));
        assert(m68k_read16(addr + 2) == (uint16_t)(addr - 6));
    }
    m68k_write8(self + OBJECT_TYPE, 18);
    assert(!invoke(ADD, self, 0) && m68k_read32(FREE) == NODE);
    m68k_write8(self + OBJECT_TYPE, 2);
    uint16_t first = invoke(ADD, self, 0);
    assert(first == (uint16_t)NODE && m68k_read32(ENEMY) == NODE);
    uint32_t third = m68k_read32(UNIT_TABLE + 12);
    m68k_write16(third + OBJECT_ID, 3);
    m68k_write8(third + HOUSE, 2);
    m68k_write8(other + HOUSE, 2);
    uint16_t second = invoke(ADD, other, 0);
    uint16_t last = invoke(ADD, third, 0);
    assert(m68k_read16(sx16(second) + 2) == last && m68k_read16(sx16(second) + 4) == first);
    words(REMOVE, second, 0);
    assert(m68k_read32(FREE) == sx16(second));
    assert(m68k_read16(sx16(first) + 2) == last && m68k_read16(sx16(last) + 4) == first);
    words(REMOVE, last, 0);
    assert(m68k_read32(ENEMY) == sx16(first) && !m68k_read16(NODE + 2));
    words(REMOVE, first, 0);
    assert(!m68k_read32(ENEMY) && m68k_read32(FREE) == sx16(first));
    words(REMOVE, 0, 0);
    assert(m68k_read32(FREE) == sx16(first));
    m68k_write8(self + HOUSE, 0);
    m68k_write8(other + HOUSE, 0);
    first = invoke(ADD, self, 0);
    second = invoke(ADD, other, 0);
    assert(m68k_read32(ALLY) == sx16(second));
    words(REMOVE, first, 0);
    assert(!m68k_read16(sx16(second) + 4));
    words(REMOVE, second, 0);
    assert(!m68k_read32(ALLY));
}

static void building_candidates(void) {
    enum { ADD_BUILDING = 0x204e4, RELEASE_NODE = 0x20736, BUILDING_MASK = 0xfa28 };
    prepare();
    run(0x20608);
    m68k_write16(0xffbea2, 64);
    assert(invoke(ADD_BUILDING, building, 0) == 0);
    uint16_t ids[4];
    for (unsigned i = 0; i < 4; ++i) {
        uint32_t b = m68k_read32(BUILDING_TABLE + 4*i);
        m68k_write16(b, i);
        m68k_write16(b + OBJECT_FLAGS, i == 2 ? 5 : 1);
        m68k_write8(b + OBJECT_TYPE, i + 2);
        m68k_write8(b + HOUSE, 2);
        ids[i] = invoke(ADD_BUILDING, b, 0);
        assert(ids[i] == (uint16_t)(NODE + 6*i));
    }
    assert(m68k_read16(0xffbea2) == 60 && m68k_read32(0xffdbd8) == sx16(ids[3]));
    assert(words(BUILDING_MASK, 2, 0) == ((1 << 2) | (1 << 3) | (1 << 5)));
    words(RELEASE_NODE, ids[1], 0);
    words(RELEASE_NODE, ids[3], 0);
    words(RELEASE_NODE, ids[2], 0);
    words(RELEASE_NODE, ids[0], 0);
    assert(!m68k_read32(0xffdbd8) && m68k_read16(0xffbea2) == 64);
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t b = m68k_read32(BUILDING_TABLE + 4*i);
        m68k_write8(b + HOUSE, 0);
        m68k_write8(b + OBJECT_TYPE, 4);
        ids[i] = invoke(ADD_BUILDING, b, 0);
    }
    assert(m68k_read32(0xffdbdc) == sx16(ids[1]));
    assert(words(BUILDING_MASK, 0, 0) == 24);
    words(RELEASE_NODE, ids[0], 0);
    words(RELEASE_NODE, ids[1], 0);
    words(RELEASE_NODE, 0, 0);
    assert(!m68k_read32(0xffdbdc) && m68k_read16(0xffbea2) == 64);
}

static void reference_tests(void) {
    prepare();
    invoke(CLEAR, 0, 0);
    m68k_write32(TEAM_TABLE, TEAM);
    m68k_write16(0xffdc5c, 2);
    m68k_write32(0xffdc60, TEAM);
    m68k_write32(0xffdc64, TEAM + 84);
    m68k_write16(TEAM + 84 + TEAM_HOUSE, 2);
    invoke(0x2de7a, 0, 2);
    assert(CPU.a[0] == TEAM + 84 && m68k_read16(0xffdc58) == 1);
    invoke(0x2de9e, 0, 0);
    assert(!CPU.a[0] && m68k_read16(0xffdc58) == 2);
    invoke(0x2de9e, 0, 0);
    assert(!CPU.a[0] && m68k_read16(0xffdc58) == 2);

    m68k_write16(TEAM + TEAM_TARGET, SELF);
    m68k_write16(TEAM + 84 + TEAM_TARGET, OTHER);
    m68k_write16(TEAM + TEAM_COUNT, 1);
    m68k_write8(self + TEAM_NUMBER, 1);
    m68k_write16(0xffdcbc, 3);
    m68k_write32(0xffdcc0, self);
    m68k_write32(0xffdcc4, other);
    uint32_t harvester = m68k_read32(UNIT_TABLE + 12);
    m68k_write32(0xffdcc8, harvester);
    m68k_write16(harvester + OBJECT_ID, 3);
    m68k_write8(harvester + OBJECT_TYPE, HARVESTER);
    m68k_write16(harvester + ATTACK_TARGET, SELF);
    m68k_write16(harvester + MOVE_TARGET, OTHER);
    m68k_write16(other + ATTACK_TARGET, SELF);
    m68k_write16(other + MOVE_TARGET, SELF);
    m68k_write16(other + OBJECT_LINK, SELF);
    m68k_write16(0xffd318, 3);
    for (int i = 0; i < 3; ++i) {
        uint32_t b = m68k_read32(BUILDING_TABLE + 4*i);
        m68k_write32(0xffd31c + 4*i, b);
        m68k_write8(b + OBJECT_TYPE, 14 + i);
        m68k_write16(b + 0x26, i == 2 ? OTHER : SELF);
    }
    invoke(CLEAR, self, 0);
    assert(!m68k_read16(other + ATTACK_TARGET) && !m68k_read16(other + MOVE_TARGET));
    assert(!m68k_read16(other + OBJECT_LINK) && m68k_read16(harvester + MOVE_TARGET) == OTHER);
    assert(m68k_read16(harvester + ATTACK_TARGET) == SELF);
    assert(m68k_read16(building + 0x26) == SELF);
    assert(!m68k_read16(m68k_read32(BUILDING_TABLE + 4) + 0x26));
    assert(m68k_read16(m68k_read32(BUILDING_TABLE + 8) + 0x26) == OTHER);
    assert(!m68k_read8(self + TEAM_NUMBER) && !m68k_read16(TEAM + TEAM_COUNT));
    assert(!m68k_read16(TEAM + TEAM_TARGET) && m68k_read16(TEAM + 84 + TEAM_TARGET) == OTHER);
    assert(m68k_read16(0xffdc58) == 2);
}

static void release_tests(void) {
    prepare();
    assert(!invoke(RELEASE, 0, 0) && !invoke(RELEASE, self, 0));
    assert(invoke(RELEASE, other, 0) && !invoke(RELEASE, other, 0));
    m68k_write32(SELECTED_UNIT, other);
    for (int i = 0; i < 2; ++i) {
        m68k_write16(other + OBJECT_FLAGS, 3);
        m68k_write16(0xffc264, i);
        m68k_write32(0xffc18c, other);
        assert(invoke(RELEASE, other, 0));
        assert(m68k_read16(other + OBJECT_FLAGS) == 1);
        assert(m68k_read32(0xffc18c) == (i ? 0 : other));
        assert(m68k_read16(0xffc190) == (i ? 0xffff : 0));
    }
}

static void deviation_tests(void) {
    prepare();
    assert(!invoke(DECREASE, 0, 0) && !invoke(DECREASE, self, 10));
    m68k_write8(self + DEVIATION, 100);
    m68k_write8(self + OBJECT_TYPE, 18);
    assert(!invoke(DECREASE, self, 5) && m68k_read8(self + DEVIATION) == 100);
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write8(self + HOUSE, 1);
    assert(!invoke(DECREASE, self, 0) && m68k_read8(self + DEVIATION) == 23);
    for (int i = 0; i < 2; ++i) {
        prepare();
        run(0x20608);
        unsigned type = i ? HARVESTER : 2;
        m68k_write8(self + OBJECT_TYPE, type);
        m68k_write8(self + ORIGINAL, i);
        m68k_write8(self + DEVIATION, i ? 0xff : 10);
        m68k_write16(self + 0x10, 0xf500);
        m68k_write16(0xfff506, 0xffff);
        m68k_write16(self + ATTACK_TARGET, OTHER);
        m68k_write16(self + MOVE_TARGET, OTHER);
        uint32_t from = m68k_read32(COUNTS + 8), to = m68k_read32(COUNTS + 4*i);
        m68k_write8(from + type, 4);
        uint16_t node = invoke(ADD, self, 0);
        m68k_write16(self + 0x4c, node);
        assert(invoke(DECREASE, self, 10) == 1);
        assert(!m68k_read8(self + DEVIATION) && m68k_read8(self + HOUSE) == i);
        assert(m68k_read8(from + type) == 3 && m68k_read8(to + type) == 1);
        assert(m68k_read16(self + 0x4c) == node && m68k_read32(i ? ENEMY : ALLY) == sx16(node));
        assert(m68k_read16(0xfff506) == (i ? 0xbfff : 0x9fff));
        assert(m68k_read8(self + VISIBILITY) == (i ? 2 : 255));
        assert(!m68k_read16(self + MOVE_TARGET));
        assert(m68k_read16(self + ATTACK_TARGET) == (i ? OTHER : 0));
    }
}

enum { COUNT = 0xffdcbc, LIST = 0xffdcc0, CAP = HOUSE_BASE + 8, POSITION_A = 0x11800a80 };

static uint32_t record(unsigned id) {
    return m68k_read32(UNIT_TABLE + id*4);
}

static void pool_scene(void) {
    prepare();
    run(0x20608);
    m68k_write32(0xffde58, record(0));
    m68k_write16(MAP_CELLS + 4*(17*64 + 10), 127);
    init_sprites();
}

static uint32_t allocate(unsigned id, unsigned type, unsigned house) {
    m68k_write16(SP + 8, house);
    words(0x43326, id, type);
    return CPU.a[0];
}

static uint32_t create(unsigned type, unsigned house, uint32_t position) {
    m68k_write16(SP + 8, house);
    m68k_write32(SP + 10, position);
    m68k_write16(SP + 14, 64);
    words(0x468b2, 0xffff, type);
    return CPU.a[0];
}

static void allocation_tests(void) {
    prepare();
    assert(!allocate(1, 2, 0));
    pool_scene();
    assert(!allocate(1, -1, 0) && !allocate(1, 2, -1));
    assert(!allocate(-1, 2, 0));
    uint32_t shot = allocate(-1, 23, 0);
    uint32_t air = allocate(-1, 0, 0);
    uint32_t worm = allocate(-1, 25, 0);
    assert(shot == record(12) && air == record(0) && worm == record(22));
    assert(m68k_read16(HOUSE_BASE + 6) == 1 && m68k_read8(worm + AMOUNT) == 3);
    assert(m68k_read16(0xffc728) == 1);
    m68k_write16(0xffc148, 1);
    assert(!allocate(1, 2, 0));
    assert(allocate(30, 2, 0) == record(30));
    m68k_write16(CAP, 50);
    m68k_write16(0xffc148, 0);
    m68k_write16(0xffc650 + 50, 0xaabb);
    uint32_t ground = allocate(-1, 2, 0);
    assert(ground == record(25) && !m68k_read16(0xffc650 + 50));
    assert(m68k_read8(ground + ROUTE) == 255 && m68k_read16(ground + OBJECT_FLAGS) == 3);
    assert(m68k_read16(COUNT) == 5 && m68k_read32(LIST + 16) == ground);
    assert(m68k_read16(HOUSE_BASE + 6) == 3);
    assert(m68k_read8(m68k_read32(COUNTS) + 2) == 2);
    invoke(0x434fc, 0, 0);
    m68k_write32(0xffc260, air);
    invoke(0x434fc, air, 0);
    assert(!m68k_read32(0xffc260) && m68k_read16(COUNT) == 4);
    assert(m68k_read32(LIST + 4) == worm && m68k_read32(LIST + 12) == ground);
    invoke(0x434fc, shot, 0);
    invoke(0x434fc, ground, 0);
    assert(m68k_read16(COUNT) == 2 && m68k_read16(HOUSE_BASE + 6) == 2);
    assert(m68k_read8(m68k_read32(COUNTS) + 2) == 1);

    pool_scene();
    for (int i = 0; i < 10; ++i) m68k_write16(record(i) + OBJECT_FLAGS, 1);
    assert(allocate(-1, 1, 0) == record(10) && !m68k_read16(0xffc728));
    assert(!allocate(-1, 1, 0));
    m68k_write16(CAP, 2);
    for (int i = 25; i < 101; ++i) m68k_write16(record(i) + OBJECT_FLAGS, 1);
    assert(allocate(-1, 2, 0) == record(101) && m68k_read16(0xffc72c));
    assert(!allocate(-1, 2, 0));
}

static void creation_tests(void) {
    pool_scene();
    assert(!create(2, 0, POSITION_A));
    m68k_write16(CAP, 5);
    m68k_write16(MAP_CELLS + 4*(17*64 + 10), 34);
    assert(!create(2, 0, POSITION_A));
    assert(!m68k_read16(COUNT) && !m68k_read16(HOUSE_BASE + 6) && !m68k_read16(0xfff3ac));
    pool_scene();
    m68k_write16(CAP, 5);
    uint32_t unit = create(HARVESTER, 0, UINT32_MAX);
    assert(unit == record(25) && (m68k_read16(unit + OBJECT_FLAGS) & 4));
    assert(m68k_read16(unit + ATTACK_TARGET) == 0xe6a8 && m68k_read16(unit + 0x10) == 0xe6b8);
    assert((m68k_read8(0xffe6af) & 128) && (m68k_read8(0xffe6bf) & 128));
    invoke(0x434fc, unit, 0);
    assert(!m68k_read16(0xfff3ac) && !m68k_read16(COUNT));
    assert(create(2, 0, UINT32_MAX) == unit);

    pool_scene();
    m68k_write16(CAP + 70, 10);
    unit = create(HARVESTER, 1, POSITION_A);
    assert(unit == record(25) && m68k_read16(0xfff3aa) == 0xe6c8 && m68k_read32(unit + POSITION) == POSITION_A);
    assert((m68k_read8(0xffe6af) & 128) && !(m68k_read8(0xffe6bf) & 128));
    assert(m68k_read8(unit + HOUSE) == 1 && m68k_read8(unit + ORIGINAL) == 1);
    assert(m68k_read8(unit + BODY_DIRECTION) == 64 && m68k_read8(unit + TURRET_DIRECTION) == 64);
    assert(m68k_read16(unit + HIT_POINTS) == m68k_read16(m68k_read32(UNIT_TYPES + 64) + MAX_HIT_POINTS));

    pool_scene();
    m68k_write16(CAP, 5);
    m68k_write32(0xffe016, 1);
    unit = create(7, 0, POSITION_A);
    assert(unit && (m68k_read16(unit + OBJECT_FLAGS) & 0x400));
    m68k_write16(MAP_CELLS, 127);
    unit = create(2, 0, 0x800080);
    assert(unit && CPU.a[1] == 0x554e4954);
    for (int i = 0; i < 3; ++i) assert(CPU.d[i] == m68k_read32(unit + i*4));
    assert(words(0x47f2, 0, 0) == 0);

    /* Launch through the actual creation routine. */
    pool_scene();
    m68k_write32(SP + 4, POSITION_A);
    m68k_write16(SP + 8, 23);
    m68k_write16(SP + 10, 0);
    m68k_write16(SP + 12, 45);
    m68k_write16(SP + 14, OTHER);
    run(0x4834a);
    assert(CPU.a[0] == record(12) && m68k_read16(COUNT) == 1 && m68k_read16(0xfff3aa) == 0xe6b8);
    assert(m68k_read16(CPU.a[0] + HIT_POINTS) == 45);
    assert(m68k_read32(CPU.a[0] + DESTINATION) == m68k_read32(other + POSITION));
}

static void removal_tests(void) {
    pool_scene();
    invoke(0x4706a, 0, 0);
    m68k_write16(CAP, 2);
    uint32_t unit = create(4, 0, POSITION_A);
    assert(unit == record(25) && (m68k_read8(0xffe6af) & 4));
    m68k_write32(SELECTED_UNIT, unit);
    invoke(0x4706a, unit, 0);
    assert(!m68k_read32(SELECTED_UNIT) && !m68k_read16(unit + OBJECT_FLAGS));
    assert(!m68k_read16(COUNT) && !m68k_read16(HOUSE_BASE + 6));

    /* Check the skipped neighbor body at an interrupt boundary.
     * D5 = FFFF wraps to zero and ends the scan after one tile. */
    enum { HOME = 17*64 + 10 };
    CPU.a[2] = self;
    CPU.a[3] = 0x6b834;
    CPU.a[1] = 8;
    CPU.d[1] = 4;
    CPU.d[3] = HOME;
    CPU.d[5] = 0xffff;
    occupy(HOME - 64, 0x18, 2);
    assert(unit_test_step(0x47114) == 0x470c0);
    assert(unit_test_step(0x470c0) == 0x470d6);
    assert(unit_test_step(0x470d6) == 0x470ee);
    assert(unit_test_step(0x470ee) == 0x47110);
    assert(unit_test_step(0x47110) == 0x47114);
    assert(unit_test_step(0x47114) == 0x47118);
    assert(m68k_read16(MAP_CELLS + 4*(HOME - 64) + 2) == 0x800);
}

static void sprite_tests(void) {
    static const uint16_t ids[] = {2, 0, 7, 27, 174, 180, 218};
    for (unsigned i = 0; i < sizeof ids / sizeof *ids; ++i) {
        pool_scene();
        uint32_t desc = m68k_read32(0x60e84 + ids[i]*8 + 4);
        m68k_write16(SP + 10, 2);
        invoke(0x950c, self + POSITION, ids[i]);
        uint16_t handle = m68k_read16(self + 0x10);
        assert(handle == (ids[i] == 2 ? 0 : 0xe6a8));
        words(0x9660, handle, 0);
        assert(!m68k_read16(self + 0x10) && !m68k_read16(0xfff3ac));

        m68k_write16(0xfff506, 0x80aa);
        m68k_write16(SP + 8, 3);
        m68k_write16(SP + 10, 2);
        words(0x9594, 0xf500, ids[i]);
        if (desc && !(desc >> 31)) {
            uint16_t palette = (desc >> 24) == 11 ? 0 : m68k_read16(0x9588);
            assert(m68k_read16(0xfff506) == (0x98aa | palette));
            assert(m68k_read32(0xfff508) == desc);
        } else assert(m68k_read16(0xfff506) == 0x80aa);
    }
    words(0x9594, 0, 7);
    m68k_write16(SP + 8, 1);
    CPU.z = 1;
    words(0x9678, 0xf500, 32);
    assert(m68k_read8(0xfff507) & 128);
    CPU.z = 0;
    words(0x9678, 0xf500, 32);
    assert(!(m68k_read8(0xfff507) & 128));
    assert(m68k_read32(0xfff508) == m68k_read32(0x641e6 + 36));
}

static void frame_tests(void) {
    enum { SELECT = 0x1220c, MAIN = 0xfff500, SECOND = 0xfff510, HOME = 17*64 + 10 };
    pool_scene();
    invoke(SELECT, 0, 0);
    invoke(SELECT, self, 0);
    m68k_write16(self + 0x10, MAIN & 0xffff);
    m68k_write8(self + 0x73, 0xff);
    invoke(SELECT, self, 0);
    assert(!m68k_read32(MAIN + 8));
    m68k_write16(self + ATTACK_TARGET, SECOND & 0xffff);
    for (int type = 0; type <= 26; ++type) {
        m68k_write8(self + OBJECT_TYPE, type);
        for (int angle = 0; angle < 256; angle += 7) {
            /* Each case represents a new frame after queue consumption. */
            m68k_write16(0xffe2aa, m68k_read16(0xffe2ac));
            m68k_write8(self + BODY_DIRECTION, angle);
            m68k_write8(self + TURRET_DIRECTION, 255 - angle);
            m68k_write8(self + 0x73, angle & 3);
            m68k_write8(self + LINKED_UNIT, angle ? 0xff : 2);
            m68k_write16(self + OBJECT_FLAGS2, angle & 1 ? 0x240 : 0);
            m68k_write32(MAIN + 8, 0);
            unsigned long writes = hal_sr_writes;
            invoke(SELECT, self, 0);
            assert(hal_sr_writes == writes + (type == 1 ? 2 : 0) && CPU.imask == 3);
            if (type == 9 || type == 10) {
                uint32_t table = type == 9 ? 0x2ec72 : 0x2f2f2;
                unsigned body = ((angle + 16) & 255) / 32;
                unsigned turret = ((255 - angle + 16) & 255) / 32;
                uint32_t desc = table + (body*8 + turret)*26;
                assert(m68k_read32(MAIN + 8) == (angle & 1 ? 0 : desc));
            }
            if (type == 25) assert(!m68k_read32(MAIN + 8));
        }
    }

    m68k_write8(self + OBJECT_TYPE, HARVESTER);
    m68k_write8(self + ACTION, 5);
    for (int i = 0; i < 3; i++) {
        m68k_write16(MAP_CELLS + 4*HOME, i == 0 ? 127 : i == 1 ? 176 : 192);
        m68k_write8(SECOND + 7, 128);
        invoke(SELECT, self, 0);
        assert(m68k_read8(SECOND + 7) == (i ? 0 : 128));
    }
    m68k_write16(self + OBJECT_FLAGS, 7);
    invoke(SELECT, self, 0);

    /* No standard unit type uses an invalid frame mode. */
    CPU.a[3] = INFO;
    m68k_write16(INFO + 0x4c, 6);
    assert(unit_test_step(0x122d6) == 0x122e0);
    assert(unit_test_step(0x122e0) == 0x124b6);
    assert(unit_test_step(0x124b6) == 0x124b8 && !CPU.d[5]);
    m68k_write16(INFO + 0x4c, 0xffff);
    assert(unit_test_step(0x122d6) == 0x124b6);
    words(0xa704, 0, 0);
    words(0xa6ae, 0, 0);
    for (int i = 0; i < 2; i++) {
        m68k_write16(SP + 8, 193);
        m68k_write16(SP + 10, 2);
        words(i ? 0x2ec6c : 0x2ec66, MAIN & 0xffff, 33);
        assert(m68k_read32(MAIN + 8) == (i ? 0x2fff2u : 0x2f972u) + 14*26);
    }
}

static void unit_bar_tests(void) {
    enum { BODY = 0xffe6a8 };
    prepare();
    m68k_write16(PLAYER_HOUSE, 2);
    m68k_write8(self + OBJECT_TYPE, HARVESTER);
    m68k_write16(self + HIT_POINTS, 75);
    m68k_write8(self + AMOUNT, 42);
    m68k_write32(self + POSITION, 0x02800300); /* x=96, y=80 */
    m68k_write16(self + UNIT_SPRITE, (uint16_t)BODY);
    m68k_write16(0xfff3ac, (uint16_t)BODY);
    m68k_write32(BODY, self + POSITION);
    m68k_write16(BODY+6, 0x6002);
    m68k_write32(BODY+8, 0x08063f20);
    struct obj_piece drawn = {208, 192, 15, 0x65d0};
    struct unit_bar bar;
    assert(objects_bars(&bar, 1, &drawn, 1) == 1);
    assert(bar.x == 96 && bar.top == 64 && bar.cargo == 42);
    assert(bar.health == 75 && bar.maximum == 150);
    assert(!objects_bars(&bar, 1, &drawn, 0));
    drawn.x += 3;
    assert(!objects_bars(&bar, 1, &drawn, 1));
    drawn.x -= 3;
    m68k_write16(PLAYER_HOUSE, 1);
    assert(!objects_bars(&bar, 1, &drawn, 1));
    m68k_write16(PLAYER_HOUSE, 2);
    for (unsigned flags = 0x20; flags <= 0x80; flags *= 2) {
        m68k_write8(BODY+7, flags == 0x20 ? 0x30 : flags);
        assert(!objects_bars(&bar, 1, &drawn, 1));
    }
    m68k_write8(BODY+7, 2);
    m68k_write16(self + UNIT_SPRITE, 0);
    assert(!objects_bars(&bar, 1, &drawn, 1));
}

void control_tests(void) {
    unit_bar_tests();
    allocation_tests();
    creation_tests();
    removal_tests();
    sprite_tests();
    frame_tests();
    target_list_tests();
    building_candidates();
    reference_tests();
    release_tests();
    deviation_tests();
}
