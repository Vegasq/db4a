/* Differential tests for shared cartridge services called by the
 * script implementations and by the rest of the game. */
#include "unit_fixture.h"

static void divide(uint32_t dividend, uint32_t divisor) {
    const uint32_t entry[] = { 0x49b18, 0x49b42, 0x49bfc, 0x49c1c };
    int64_t numerator = (int32_t)dividend, denominator = (int32_t)divisor;
    const uint32_t wanted[] = { dividend / divisor, (uint32_t)(numerator / denominator),
                                dividend % divisor, (uint32_t)(numerator % denominator) };
    for (unsigned i = 0; i < 4; ++i) {
        CPU.d[0] = divisor;
        CPU.d[1] = dividend;
        CPU.d[2] = 0xfacecafe;
        CPU.x = dividend & 1;
        uint32_t a2 = CPU.a[2], d7 = CPU.d[7];
        run(entry[i]);
        if (CPU.d[1] != wanted[i])
            fprintf(stderr, "%06X: %08X / %08X gave %08X expected %08X\n",
                    entry[i], dividend, divisor, CPU.d[1], wanted[i]);
        assert(CPU.d[1] == wanted[i] && CPU.a[2] == a2 && CPU.d[7] == d7);
    }
}

static void division_tests(void) {
    /* Exercise each shift boundary, both signs, both continuation
     * conventions and quotient correction with and without a carry. */
    static const uint32_t values[] = {
        0, 1, 2, 3, 0x7fff, 0x8000, 0xffff, 0x10000, 0x10001,
        0xfffff, 0x100000, 0xffffff, 0x1000000, 0xfffffff, 0x10000000,
        0x7fffffff, 0x80000000, 0x80000001, 0xfffffffd, UINT32_MAX
    };
    prepare();
    for (unsigned i = 0; i < sizeof values / sizeof *values; i++) {
        for (unsigned j = 1; j < sizeof values / sizeof *values; j++)
            divide(values[i], values[j]);
    }
    /* Trial 65535 times 65538 crosses the 32-bit boundary, so the
     * unsigned caller must correct a wrapped product via $049B24. */
    divide(UINT32_MAX, 0x10002);
    /* The generated zero-divisor hook logs a trap without changing
     * registers. Verify its exit before any subsequent quotient step. */
    CPU.d[0] = 0;
    CPU.d[1] = 0x456789ab;
    flags_logic16(0);
    assert(unit_test_step(0x49b56) == 0x49b5a && CPU.d[1] == 0x456789ab);
    assert(unit_test_step(0x49c46) == 0x49c56 && CPU.d[1] == 0x456789ab);
}

enum { HOME = 17 * 64 + 10, CELL = MAP_CELLS + HOME * 4 };

static int step_price(unsigned type, uint16_t tile, uint16_t direction) {
    m68k_write8(self + OBJECT_TYPE, type);
    m68k_write32(SP + 4, self);
    m68k_write16(SP + 8, tile);
    m68k_write16(SP + 10, direction);
    return (int16_t)run(0x5624);
}

static void terrain_tests(void) {
    static const uint16_t icons[] = {127, 60, 83, 80, 124, 131, 100, 160, 64, 68, 126, 34, 46, 33, 208};
    static const uint8_t types[] = {2, 7, 16, 13, 0, 25};
    prepare();
    m68k_write32(SP + 4, 0);
    assert(!run(0x5624));
    m68k_write16(MAP_CELLS, 127);
    assert(step_price(7, 0, 0) == 256 && step_price(0, 0, 0) == 0);
    for (unsigned t = 0; t < sizeof icons / sizeof *icons; ++t) {
        m68k_write16(CELL, icons[t]);
        for (unsigned m = 0; m < sizeof types; ++m) {
            unsigned speed = m68k_read8(TERRAIN_INFO + t * 28 + m);
            int cost = speed ? 255 - speed : 256;
            assert(step_price(types[m], HOME, 0) == cost);
            if (speed) cost -= cost / 4 + cost / 8;
            assert(step_price(types[m], HOME, 1) == cost);
        }
    }
    m68k_write16(CELL, 34);
    assert(step_price(6, HOME, 0) == 0);
    m68k_write8(CELL + 2, 2);
    assert(step_price(6, HOME, 0) == 256);
    m68k_write16(CELL, 127);
    assert(step_price(6, HOME, 0) == 143);

    occupy(HOME, 0x10, 2);
    assert(step_price(2, HOME, 0) == 143);
    occupy(HOME, 0x10, 3);
    assert(step_price(25, HOME, 0) == 63);
    assert(step_price(6, HOME, 0) == 256);
    m68k_write16(self + MOVE_TARGET, UNIT_TAG | 2);
    assert(!step_price(6, HOME, 0));
    m68k_write8(other + OBJECT_TYPE, 2);
    assert(step_price(7, HOME, 0) == 143);
    assert(step_price(16, HOME, 0) == 143);
    assert(step_price(13, HOME, 0) == 256);
    m68k_write8(self + 0x5f, 1);
    m68k_write8(other + 0x5f, 1);
    assert(step_price(7, HOME, 0) == 256);

    occupy(HOME, 0x20, 1);
    m68k_write8(building + OBJECT_TYPE, 12);
    assert(step_price(2, HOME, 0) == -1);
    m68k_write16(self + MOVE_TARGET, BUILDING_TAG);
    assert(step_price(2, HOME, 0) == -2);
    assert(step_price(7, HOME, 0) == 256);
}

static void transfer(uint32_t pc, uint32_t dest, uint32_t source, uint32_t length) {
    m68k_write32(SP + 4, dest);
    m68k_write32(SP + 8, source);
    m68k_write32(SP + 12, length);
    run(pc);
    assert(CPU.a[0] == dest);
}

static void memory_tests(void) {
    enum { SRC = 0xff6300, DST = 0xff6500 };
    prepare();
    for (unsigned i = 0; i < 128; i++) m68k_write8(SRC + i, i ^ 0x55);
    for (unsigned n = 0; n <= 67; n++) {
        for (unsigned offset = 0; offset < 4; offset++) {
            uint32_t dest = DST + offset;
            m68k_write8(dest - 1, 42);
            m68k_write8(dest + n, 99);
            transfer(0x49cd4, dest, 0x123456a9, n);
            for (unsigned i = 0; i < n; i++) assert(m68k_read8(dest + i) == 0xa9);
            for (unsigned parity = 0; parity < 2; parity++) {
                transfer(0x49db0, dest, SRC + parity, n);
                for (unsigned i = 0; i < n; i++)
                    assert(m68k_read8(dest + i) == ((i + parity) ^ 0x55));
            }
            assert(m68k_read8(dest - 1) == 42 && m68k_read8(dest + n) == 99);
        }
    }
    m68k_write8(DST, 77);
    transfer(0x49db0, DST, SRC, UINT32_MAX);
    assert(m68k_read8(DST) == 77);
    for (int shift = -5; shift <= 5; shift++) {
        for (unsigned i = 0; i < 64; i++) m68k_write8(DST + i, i);
        transfer(0x49ee0, DST + 8 + shift, DST + 8, 32);
        for (unsigned i = 0; i < 32; i++) assert(m68k_read8(DST + 8 + shift + i) == i + 8);
    }
    /* Cross DBRA's 16-bit boundary without moving 64 KiB through
     * the caller's frame. */
    CPU.d[0] = 0x10000;
    assert(unit_test_step(0x49efe) == 0x49f02 && CPU.d[0] == 0x1ffff);
    assert(unit_test_step(0x49f02) == 0x49efc && CPU.d[0] == 0xffff);
}

static uint32_t offset(uint32_t pc, uint32_t pos, uint16_t bearing, uint16_t distance) {
    m68k_write32(SP + 4, pos);
    m68k_write16(SP + 8, bearing);
    m68k_write16(SP + 10, distance);
    return run(pc);
}

static void position_tests(void) {
    const uint32_t pos = 0x11800a80;
    prepare();
    assert(offset(0x1179a, 0x3f00fffe, 3, 0x103) == 0x00030001 && CPU.x);
    assert(offset(0x1179a, 0x00010002, -4, -2) == 0x3fff3ffe && !CPU.x);
    assert(offset(0x19ad8, 0x3f003f00, 96, 0) == 0x40004000);
    assert(offset(0x19ad8, 0x3f003f01, 96, 0) == 0x3f003f01);
    assert(offset(0x19ad8, 0x00801000, 0, 0) == 0x00801000);
    assert(offset(0x1162e, pos, 0, 0) == pos);
    assert(!offset(0x11720, pos, 0, 0) && !offset(0x1175e, pos, 0, 0));
    for (unsigned heading = 0; heading < 256; ++heading) {
        static const int dx[] = {0, 1, 1, 1, 0, -1, -1, -1};
        static const int dy[] = {-1, -1, 0, 1, 1, 1, 0, -1};
        unsigned octant = ((heading + 16) >> 5) & 7;
        assert(offset(0x19ad8, pos, heading, 0) ==
               pos + dx[octant] * 256 + dy[octant] * 0x1000000);
        unsigned distance = heading + 1;
        uint32_t x = offset(0x1175e, pos, heading, distance);
        uint32_t y = offset(0x11720, pos, heading, distance);
        uint32_t combined = offset(0x1162e, pos, heading, distance);
        if (distance <= 255) assert(combined == pos + x + (y << 16));
        else assert((uint16_t)CPU.d[1] == 511);
    }
}

static unsigned advance(unsigned type, unsigned heading, unsigned icon, unsigned hp) {
    prepare();
    m68k_write8(self + OBJECT_TYPE, type);
    m68k_write8(self + BODY_DIRECTION, heading);
    m68k_write16(self + HIT_POINTS, hp);
    for (unsigned i = 0; i < 9; ++i)
        m68k_write16(MAP_CELLS + (HOME - 65 + (i / 3) * 64 + i % 3) * 4, icon);
    m68k_write32(SP + 4, self);
    return run(0x476ae);
}

static void step_tests(void) {
    prepare();
    m68k_write32(SP + 4, 0);
    assert(!run(0x476ae));
    assert(!advance(2, 0, 34, 50));
    assert(!m68k_read32(self + DESTINATION) && m68k_read16(self + 0x58) == 0x7fff);
    for (unsigned i = 0; i < 8; ++i) {
        assert(advance(2, 32 * i + 3, 127, i ? 25 : 24) == 1);
        assert(m68k_read8(self + BODY_DIRECTION) == 32 * i);
        assert(m68k_read8(self + REQUESTED_SPEED) == (i ? 112 : 84));
        assert(!m68k_read32(MAP_POSITION_OVERRIDE));
        if (!i) {
            assert(m68k_read32(self + DESTINATION) == 0x10800a80);
            assert(!m68k_read16(self + STEP_X) && (int16_t)m68k_read16(self + STEP_Y) == -32);
        }
    }
    assert(advance(0, 0, 46, 0) && m68k_read8(self + REQUESTED_SPEED) == 255);
    assert(advance(6, 64, 34, 40) && m68k_read8(self + REQUESTED_SPEED) == 255);
    assert(advance(6, 64, 60, 40) && (m68k_read16(self + OBJECT_FLAGS) & 128));
    assert(advance(25, 64, 127, 1000) && m68k_read8(self + REQUESTED_SPEED) == 192);
}

static void map_update(unsigned mode, uint32_t unit) {
    m68k_write16(SP + 4, mode);
    m68k_write32(SP + 6, unit);
    run(0x19b48);
}

static void footprint(unsigned radius, uint32_t pos) {
    m68k_write16(SP + 4, radius);
    m68k_write32(SP + 6, pos);
    m68k_write32(SP + 10, self);
    m68k_write32(SP + 14, 0x19e0a);
    run(0x19e0c);
}

static void map_tests(void) {
    prepare();
    for (unsigned mode = 0; mode < 5; ++mode) words(0x19a8c, HOME, mode);
    occupy(HOME, 0x20, 1);
    words(0x19a8c, HOME, 1);
    occupy(HOME, 0x28, 1);
    words(0x19a8c, HOME, 1);
    occupy(HOME, 0, 0);
    m68k_write8(self + OBJECT_TYPE, 2);
    map_update(1, 0);
    m68k_write16(self + OBJECT_FLAGS, 7);
    map_update(1, self);
    m68k_write16(self + OBJECT_FLAGS, 0);
    map_update(1, self);
    assert(!m68k_read16(0xffc21c));
    m68k_write16(self + OBJECT_FLAGS, 3);
    map_update(1, self);
    assert(m68k_read8(CELL + 3) == 2 && (m68k_read8(CELL + 2) & 16));
    assert(m68k_read16(0xffc21c) == 1 && m68k_read16(0xffc214));
    m68k_write32(self + DESTINATION, m68k_read32(self + POSITION));
    map_update(0, self);
    assert(m68k_read8(CELL + 3) == 2);
    m68k_write16(self + OBJECT_FLAGS, 0x43);
    map_update(0, self);
    assert(!m68k_read8(CELL + 3) && !(m68k_read8(CELL + 2) & 16));
    occupy(HOME, 16, 3);
    map_update(0, self);
    assert(m68k_read8(CELL + 3) == 3);
    m68k_write32(MAP_POSITION_OVERRIDE, 0x11800b80);
    map_update(1, self);
    assert(m68k_read8(CELL + 7) == 2 && m68k_read8(CELL + 3) == 3);

    prepare();
    footprint(0, 0x11800a80);
    footprint(10, 0);
    assert(!m68k_read16(0xffc214));
    footprint(32, 0x11800a80);
    assert(m68k_read16(0xffc214) == 9);
    footprint(3, 0x00100010);
    /* A radius above 32 selects a separate clipped 5x5 square. */
    static const unsigned centres[] = {HOME, 0, 63, 4032, 4095};
    for (unsigned i = 0; i < sizeof centres / sizeof *centres; ++i) {
        int x = centres[i] % 64, y = centres[i] / 64;
        for (unsigned t = 0; t < 4096; ++t) occupy(t, 0x18, 14);
        footprint(33, 0x800080u + (x << 8) + (y << 24));
        for (unsigned t = 0; t < 4096; ++t) {
            int dx = (int)(t % 64) - x, dy = (int)(t / 64) - y;
            bool cleared = dx >= -2 && dx <= 2 && dy >= -2 && dy <= 2 && t != centres[i];
            assert(m68k_read16(MAP_CELLS + 4*t + 2) == (cleared ? 0x0800 : 0x180e));
        }
    }
    /* A direct resume checks the two continuations excluded by the
     * preceding signed size comparisons on the normal path. */
    CPU.d[3] = 0xfff0;
    assert(unit_test_step(0x19e7c) == 0x19e80 && (uint16_t)CPU.d[3] == 0xffff);
    CPU.d[3] = 33;
    assert(unit_test_step(0x19f46) == 0x19f4c);
    assert(unit_test_step(0x19f4c) == 0x19f54 && CPU.d[0] == 32);
}

enum { SEARCH = 0xffd6e8, PATH = 0xff7300, PRICE_FN = 0x4526c };
static const int offsets[] = {-64, -63, 1, 65, 64, 63, -1, -65};

static void open_field(void) {
    prepare();
    m68k_write8(self + OBJECT_TYPE, 2);
    m68k_write8(self + ROUTE, 0xff);
    for (unsigned i = 0; i < 4096; ++i) m68k_write16(MAP_CELLS + 4*i, 127);
}

static unsigned find_path(unsigned goal, unsigned size) {
    m68k_write16(SP + 4, HOME);
    m68k_write16(SP + 6, goal);
    m68k_write32(SP + 8, PATH);
    m68k_write16(SP + 12, size);
    m68k_write32(SP + 14, PRICE_FN);
    m68k_write16(SP + 18, 255);
    m68k_write8(PATH + size - 1, 0xaa);
    run(0x12aae);
    assert(CPU.a[0] == SEARCH && m68k_read16(SEARCH) == HOME);
    assert(m68k_read32(SEARCH + 6) == PATH && m68k_read8(PATH + size - 1) == 0xaa);
    unsigned n = m68k_read16(SEARCH + 4);
    assert(n < size);
    if (n < size - 1) assert(n && m68k_read8(PATH + n - 1) == 0xff);
    return n;
}

static uint16_t compact(unsigned length, const uint8_t directions[]) {
    m68k_write16(SEARCH, HOME);
    m68k_write16(SEARCH + 4, length);
    m68k_write32(SEARCH + 6, PATH);
    for (unsigned i = 0; i < length; ++i) m68k_write8(PATH + i, directions[i]);
    m68k_write32(SP + 4, SEARCH);
    m68k_write32(SP + 8, PRICE_FN);
    m68k_write16(SP + 12, 255);
    uint16_t n = run(0x12e62);
    assert(m68k_read16(SEARCH + 4) == n && m68k_read8(PATH + n - 1) == 0xff);
    assert(m68k_read16(SEARCH + 2) == (n - 1) * 143);
    return n;
}

static void compact_tests(void) {
    open_field();
    m68k_write32(SP + 4, 0);
    assert(!run(0x12e62));
    m68k_write32(SP + 4, SEARCH);
    assert(!run(0x12e62));
    m68k_write32(SEARCH + 6, PATH);
    m68k_write32(SP + 8, 0);
    assert(!run(0x12e62));
    assert(compact(0, NULL) == 1);
    assert(compact(2, (uint8_t[]){0, 4}) == 1);
    assert(compact(2, (uint8_t[]){0, 2}) == 2 && m68k_read8(PATH) == 1);
    assert(compact(2, (uint8_t[]){1, 3}) == 3 && m68k_read16(PATH) == 0x0202);
    assert(compact(2, (uint8_t[]){1, 7}) == 3 && m68k_read16(PATH) == 0);
    assert(compact(3, (uint8_t[]){2, 6, 0}) == 2 && m68k_read8(PATH) == 0);
    assert(compact(4, (uint8_t[]){0, 0, 4, 2}) == 2 && m68k_read8(PATH) == 1);
    assert(compact(4, (uint8_t[]){2, 2, 2, 4}) == 4 && m68k_read8(PATH + 2) == 3);
    assert(compact(3, (uint8_t[]){2, 6, 4}) == 2 && m68k_read8(PATH) == 4);
    assert(compact(3, (uint8_t[]){1, 4, 2}) > 1);
}

static void pathfinder_tests(void) {
    open_field();
    for (int dir = 0; dir < 8; ++dir) {
        unsigned goal = HOME + offsets[dir];
        assert((uint16_t)words(0x12a8c, HOME, dir) == goal);
        assert(words(0x1152a, HOME, goal) == (unsigned)dir * 32);
        assert(find_path(goal, 40) == 2 && m68k_read8(PATH) == dir);
        assert(m68k_read16(SEARCH + 2) == 143);
    }
    assert(words(0x1152a, HOME, HOME + 66) == 96);
    assert(words(0x1152a, HOME, HOME + 67) == 64);
    assert(find_path(HOME, 40) == 1 && !m68k_read16(SEARCH + 2));
    assert(find_path(HOME + 5, 3) == 2 && m68k_read8(PATH + 1) == 2);
    assert(m68k_read16(SEARCH + 2) == 286);
    m68k_write16(self + MOVE_TARGET, tile_ref(HOME + 5));
    assert(find_path(HOME + 5, 40) == 6 && m68k_read16(SEARCH + 2) == 4*143);
    assert(callback(0x452c2, tile_ref(HOME + 5)) == 1);
    assert(m68k_read8(self + ROUTE) == 2 && m68k_read8(self + BODY_GOAL) == 64);

    open_field();
    m68k_write16(CELL + 4, 34);
    assert(find_path(HOME + 1, 40) == 1);
    assert(find_path(HOME + 5, 40) == 6);
    assert(m68k_read8(PATH) == 3 && m68k_read8(PATH + 1) == 1);
    assert(find_path(HOME + 5, 2) == 1 && m68k_read8(PATH) == 3);
    m68k_write16(CELL + 4*65, 34);
    assert(find_path(HOME + 5, 40) == 6 && m68k_read8(PATH) == 1);
    for (int i = 0; i < 8; ++i) m68k_write16(CELL + 4*offsets[i], 34);
    assert(find_path(HOME + 5, 40) == 1);
    m68k_write16(CELL - 4*64, 127);
    for (int i = 0; i < 8; ++i)
        if (offsets[i] != 64) m68k_write16(CELL + 4*(offsets[i] - 64), 34);
    assert(find_path(HOME + 5, 40) == 1);

    open_field();
    m68k_write16(CELL + 4*65, 34);
    m68k_write16(CELL + 4*130, 34);
    assert(find_path(HOME + 5*65, 40) > 5);

    m68k_write32(SP + 6, 0);
    assert(!run(0x12d5a));
    m68k_write32(SP + 6, SEARCH);
    m68k_write32(SP + 14, 0);
    assert(!run(0x12d5a));

    m68k_write32(SP + 8, 0);
    run(0x12aae);
    assert(!CPU.a[0]);
    m68k_write32(SP + 8, PATH);
    m68k_write32(SP + 14, 0);
    run(0x12aae);
    assert(!CPU.a[0]);
    /* Twice an absolute six-bit delta cannot be negative. Check the
     * spare NEG.W continuation in isolation with a signed word. */
    CPU.d[5] = 0xfffd;
    assert(unit_test_step(0x11586) == 0x11588 && (uint16_t)CPU.d[5] == 3);
}

static void fog_tests(void) {
    enum { FOG = 0x1aadc, REVEAL = 0x1a9a8, LIMIT = 0xffc224 };
    prepare();
    assert(!words(REVEAL, HOME, 1));
    m68k_write16(LIMIT, 123);
    m68k_write16(CELL, 127);
    occupy(HOME, 8, 0);
    assert(!words(REVEAL, HOME, 0));
    m68k_write16(CELL, (124 << 9) | 127);
    assert(!words(REVEAL, HOME, 0));
    m68k_write16(CELL, (107 << 9) | 127);
    /* Reveal accepts overlay limit-16. The shape builder skips it. */
    assert(words(REVEAL, HOME, 0) && m68k_read16(CELL) == ((107 << 9) | 127));
    m68k_write16(0xffc148, 1);
    for (int mask = 0; mask < 16; ++mask) {
        for (int i = 0; i < 4; ++i)
            occupy(HOME + offsets[2*i], (mask & (1 << i)) ? 0 : 8, 0);
        words(FOG, HOME, 0);
        unsigned overlay = mask ? 108 + mask : 0;
        assert(m68k_read16(CELL) == (overlay << 9 | 127));
    }
    m68k_write16(PLAYER_HOUSE, 1);
    occupy(HOME, 0x20, 1);
    assert(words(REVEAL, HOME, 1) == 1);
    assert(m68k_read8(building + VISIBILITY) == 10 && (m68k_read8(CELL + 2) & 8));
    m68k_write8(self + OBJECT_TYPE, 2);
    occupy(HOME, 0x10, 2);
    assert(words(REVEAL, HOME, 1) == 1 && m68k_read8(self + VISIBILITY) == 10);

    /* An initially clear overlay outside the fog range also reaches
     * the caller's independent visibility-bit write at $01A124. */
    prepare();
    m68k_write16(LIMIT, 123);
    m68k_write32(SP + 4, m68k_read32(self + POSITION));
    m68k_write16(SP + 8, 2);
    run(0x19ffe);
    assert(m68k_read8(CELL + 2) & 8);
    /* At a fresh entry both indices are already masked to six bits. */
    CPU.d[5] = 64;
    assert(unit_test_step(0x1aa2e) == 0x1aa34);
    assert(unit_test_step(0x1aa34) == 0x1aad6 && !CPU.d[0]);
    CPU.d[6] = 64;
    assert(unit_test_step(0x1ab76) == 0x1ab7c && unit_test_step(0x1ab7c) == 0x1ab98);
}

static void spice_tests(void) {
    enum { CHANGE = 0x1a518, SHAPE = 0x1a6ee, CACHE = 0xff6c98 + HOME, FOG = 111 << 9 };
    prepare();
    m68k_write16(CELL, 34);
    words(CHANGE, HOME, 1);
    assert(m68k_read16(CELL) == 34);
    m68k_write16(CELL, FOG | 127);
    words(CHANGE, HOME, 0);
    words(CHANGE, HOME, -1);
    assert(m68k_read16(CELL) == (FOG | 127) && !m68k_read8(CACHE));
    words(CHANGE, HOME, 7);
    assert(m68k_read16(CELL) == (FOG | 176) && m68k_read8(CACHE) == 176);
    words(CHANGE, HOME, 1);
    words(CHANGE, HOME, 1);
    assert(m68k_read16(CELL) == (FOG | 192) && m68k_read8(CACHE) == 192);
    words(CHANGE, HOME, -7);
    assert(m68k_read16(CELL) == (FOG | 191) && m68k_read8(CACHE) == 176);
    words(CHANGE, HOME, -1);
    assert(m68k_read16(CELL) == (FOG | 127) && m68k_read8(CACHE) == 127);
    for (int mask = 0; mask < 16; ++mask) {
        for (int i = 0; i < 4; ++i)
            m68k_write16(CELL + 4*offsets[2*i], mask & (1 << i) ? 192 : 176);
        m68k_write16(CELL, FOG | 176);
        words(SHAPE, HOME, 0);
        assert(m68k_read16(CELL) == (FOG | 191) && m68k_read8(CACHE) == 191);
        m68k_write16(CELL, FOG | 192);
        words(SHAPE, HOME, 0);
        assert(m68k_read16(CELL) == (FOG | (192 + mask)) && m68k_read8(CACHE) == 192 + mask);
    }
    /* Check the boundary continuations directly, as both coordinates
     * computed by $01A71E are masked into 0..63. */
    CPU.a[4] = 65;
    CPU.d[6] = 9;
    assert(unit_test_step(0x1a746) == 0x1a74e && unit_test_step(0x1a74e) == 0x1a754);
    assert(unit_test_step(0x1a754) == 0x1a75a && unit_test_step(0x1a75a) == 0x1a782);
}

static uint16_t search(unsigned tile, unsigned range, unsigned id) {
    m68k_write16(SP + 8, id);
    return words(0x1a146, tile, range);
}

static void resource_tests(void) {
    enum { STATE = 0xffc650 };
    /* Top, left and right edges have separate candidate code. A
     * normal patch can redirect to thick spice outside the radius. */
    const int edges[] = {-64, -1, 1};
    for (unsigned i = 0; i < 3; ++i) {
        prepare();
        int delta = edges[i];
        unsigned tile = HOME + delta;
        uint32_t cell = MAP_CELLS + tile*4;
        m68k_write16(cell, 191);
        assert(!search(HOME, 2, i));
        m68k_write16(cell, 207);
        assert(!search(HOME, 2, i));
        m68k_write16(cell, 192);
        occupy(tile, 0, 1);
        assert(!search(HOME, 2, i));
        occupy(tile, 0, 0);
        assert(search(HOME, 2, i) == tile);
        m68k_write16(cell, 176);
        assert(search(HOME, 2, i) == tile && m68k_read16(STATE + 2*i) == 1);
        m68k_write16(cell + delta*4, 207);
        m68k_write16(cell + delta*8, 192);
        assert(search(HOME, 2, i) == tile + 2*delta);
        occupy(tile + 2*delta, 16, 2);
        assert(search(HOME, 2, i) == tile);
    }
    prepare();
    m68k_write16(CELL, 192);
    m68k_write16(STATE + 4, 0x0201);
    assert(!search(HOME, 2, 2) && m68k_read16(STATE + 4) == 2);
    assert(search(HOME, 2, 2) == HOME && !m68k_read16(STATE + 4));
    assert(!search(HOME, 0, 2) && !search(HOME, 128, 2));
    assert(!search(63*65, 4, 1));
    m68k_write16(MAP_CELLS + 4*65, 176);
    assert(search(0, 3, 1) == 65);
    m68k_write16(0xffc068, 1);
    assert(!search(0, 3, 1));
}

static void ground_hit(unsigned ground, unsigned overlay, unsigned flags) {
    m68k_write16(CELL, overlay << 9 | ground);
    m68k_write8(CELL + 2, flags);
    m68k_write32(SP + 4, 0x11800a80);
    run(0x273ea);
}

static void impact_tests(void) {
    const unsigned cache = 0xff6c98 + HOME;
    prepare();
    init_sprites();
    run(0xb064);
    m68k_write16(0xffc224, 111);
    m68k_write32(SP + 4, UINT32_MAX);
    run(0x273ea);
    ground_hit(127, 0, 0);
    assert(m68k_read16(CELL) == 127);
    ground_hit(127, 111, 8);
    assert(m68k_read16(CELL) == (111 << 9 | 127));
    ground_hit(127, 0, 40);
    assert(m68k_read16(CELL) == 127);
    ground_hit(34, 0, 8);
    assert(m68k_read16(CELL) == 34);
    ground_hit(127, 0, 8);
    unsigned crater = m68k_read16(CELL) >> 9;
    assert(crater == 7 || crater == 8);
    ground_hit(127, crater, 8);
    assert((m68k_read16(CELL) >> 9) == crater + 2);
    ground_hit(127, 12, 8);
    assert((m68k_read16(CELL) >> 9) == 12);
    ground_hit(124, 112, 8);
    assert((m68k_read16(CELL) >> 9) <= 2);
    ground_hit(131, 0, 8);
    assert((m68k_read16(CELL) >> 9) <= 2);
    m68k_write8(cache, 127);
    ground_hit(126, 8, 8);
    assert(m68k_read16(CELL) == (8 << 9 | 127));
    ground_hit(192, 0, 8);
    assert(m68k_read8(cache) == 176);
    ground_hit(176, 9, 8);
    assert(m68k_read8(cache) == 176);
    int adjacent[] = {1, -1, 64, -64};
    for (int i = 0; i < 4; ++i) m68k_write16(CELL + adjacent[i]*4, 192);
    ground_hit(176, 0, 8);
    assert(m68k_read8(cache) == 127);
    for (int i = 0; i < 4; ++i) assert(m68k_read8(cache + adjacent[i]) == 176);

    for (int y = -5; y <= 5; ++y)
        for (int x = -5; x <= 5; ++x)
            m68k_write16(CELL + 4*(x + y*64), 127);
    words(0x1acc4, HOME, 0);
    assert(m68k_read16(CELL) == 127);
    m68k_write8(cache, 127);
    last_sound = 0;
    ground_hit(208, 0, 8);
    assert(last_sound == 36 && m68k_read8(cache) == 192);
    assert(m68k_read8(cache + 1) == 191 && !m68k_read8(cache + 5 * 65));
    m68k_write16(0xffc148, 1);
    last_sound = 0;
    words(0x1ac18, HOME, 1);
    assert(!last_sound && m68k_read8(cache) == 192);
}

void world_tests(void) {
    division_tests();
    terrain_tests();
    memory_tests();
    position_tests();
    step_tests();
    map_tests();
    pathfinder_tests();
    compact_tests();
    fog_tests();
    spice_tests();
    impact_tests();
    resource_tests();
}
