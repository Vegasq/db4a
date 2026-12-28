/* Tile bearing, obstacle tracing and route compaction. The descriptors
 * hold (start, cost, count, directions*). Two local buffers on the 68000
 * stack let $012AAE compare the routes around either side of an obstacle. */
#include "unit_internal.h"

enum {
    ROUTE_INFO = 0xffd6e8, PRICE = 2, COUNT = 4, DIRECTIONS = 6,
    BEARING = 0x1152a, NEIGHBOR = 0x12a8c, DETOUR = 0x12d5a, COMPACT = 0x12e62,
    SKIP = 0xfe, END = 0xff
};

/* Index the angle table by the quadrant and the two strict 2:1
 * comparisons. At exactly 2:1 the diagonal still wins. */
static uint32_t tile_bearing(void) {
    switch (m68k_cur_block) {
    case BEARING: {
        uint32_t pair = m68k_read32(CPU.a[7] + 4);
        CPU.a[0] = pair & 63;
        CPU.a[1] = (pair >> 6) & 63;
        word(0, (pair >> 16) & 63);
        CPU.d[1] = (CPU.a[1] << 16) | (lsr16(pair >> 16, 6) & 63);
        flags_logic16(CPU.d[1]);
        return resume(122, 0x11554);
    }
    case 0x11554:
        for (int i = 5; i >= 3; --i) save(CPU.d[i]);
        CPU.d[3] = 0;
        word(4, sub16(CPU.a[0], CPU.d[0]));
        word(5, sub16(CPU.a[1], CPU.d[1]));
        cmp32(CPU.a[1], sx16(CPU.d[1]));
        return resume(76, cond_hi() ? 0x11568 : 0x11566);
    case 0x11566:
        word(3, add16(CPU.d[3], 8));
        return resume(8, 0x11568);
    case 0x11568:
        cmp32(CPU.a[0], sx16(CPU.d[0]));
        return resume(16, cond_hi() ? 0x1156e : 0x1156c);
    case 0x1156c:
        word(3, add16(CPU.d[3], 4));
        return resume(8, 0x1156e);
    case 0x1156e:
        word(0, add16(CPU.d[4], CPU.d[4]));
        return resume(18, cond_ge() ? 0x11576 : 0x11574);
    case 0x11574:
        word(0, sub16(0, CPU.d[0]));
        return resume(4, 0x11576);
    case 0x11576:
        flags_logic16(CPU.d[5]);
        return resume(14, cond_ge() ? 0x1157c : 0x1157a);
    case 0x1157a:
        word(5, sub16(0, CPU.d[5]));
        return resume(4, 0x1157c);
    case 0x1157c:
        cmp16(CPU.d[5], CPU.d[0]);
        return resume(14, cond_le() ? 0x11582 : 0x11580);
    case 0x11580:
        word(3, add16(CPU.d[3], 2));
        return resume(8, 0x11582);
    case 0x11582:
        word(5, add16(CPU.d[5], CPU.d[5]));
        return resume(14, cond_ge() ? 0x11588 : 0x11586);
    case 0x11586:
        word(5, sub16(0, CPU.d[5]));
        return resume(4, 0x11588);
    case 0x11588:
        flags_logic16(CPU.d[4]);
        return resume(14, cond_ge() ? 0x1158e : 0x1158c);
    case 0x1158c:
        word(4, sub16(0, CPU.d[4]));
        return resume(4, 0x1158e);
    case 0x1158e:
        cmp16(CPU.d[4], CPU.d[5]);
        return resume(14, cond_le() ? 0x11594 : 0x11592);
    case 0x11592:
        word(3, add16(CPU.d[3], 1));
        return resume(8, 0x11594);
    case 0x11594:
        word(3, add16(CPU.d[3], CPU.d[3]));
        word(3, m68k_read16(0x115a2 + sx16(CPU.d[3])));
        result(CPU.d[3]);
        for (int i = 3; i <= 5; ++i) CPU.d[i] = restore();
        return return_to_caller(74);
    default: abort();
    }
}

static uint32_t neighbor(void) {
    uint16_t angle = m68k_read16(CPU.a[7] + 6);
    uint32_t offset = sx16(add16(angle, angle));
    word(0, add16(m68k_read16(0x12a9c + offset), m68k_read16(CPU.a[7] + 4)));
    return return_to_caller(58);
}

static void enter_search(unsigned locals) {
    save(CPU.a[6]);
    CPU.a[6] = CPU.a[7];
    CPU.a[7] -= locals;
    uint32_t slot = CPU.a[6] - 36;
    for (int i = 3; i <= 7; ++i, slot += 4) m68k_write32(slot, CPU.d[i]);
    for (int i = 2; i <= 5; ++i, slot += 4) m68k_write32(slot, CPU.a[i]);
}

static uint32_t leave_search(void) {
    CPU.a[7] = CPU.a[6] - 36;
    for (int i = 3; i <= 7; ++i) CPU.d[i] = restore();
    for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
    CPU.a[6] = restore();
    return return_to_caller(112);
}

static void append_step(uint8_t direction) {
    uint16_t n = m68k_read16(ROUTE_INFO + COUNT);
    CPU.a[1] = ROUTE_INFO + COUNT;
    m68k_write16(CPU.a[1], add16(n, 1));
    CPU.a[1] = CPU.d[0] = add32(sx16(n), m68k_read32(ROUTE_INFO + DIRECTIONS));
    m68k_write8(CPU.a[1], direction);
    flags_logic8(direction);
}

static void trace_side(uint32_t route, uint32_t buf, int turn) {
    CPU.a[0] = buf;
    m68k_write32(route + DIRECTIONS, buf);
    CPU.d[0] = 0;
    m68k_write16(route + PRICE, 0);
    m68k_write16(route + COUNT, 0);
    m68k_write16(route, CPU.d[7]);
    slot_word(CPU.d[6]);
    push_long(CPU.a[2]);
    push_word(CPU.a[3]);
    push_word(turn);
    save(route);
    push_word(CPU.d[5]);
}

/* D7 is the last accepted tile, D4 the final goal. D5 scans ahead
 * for a passable point at which to rejoin the direct route. */
static uint32_t find_route(void) {
    uint32_t pc = m68k_cur_block, frame = CPU.a[6];
    uint32_t left = frame - 0x132, right = frame - 0x13c;
    switch (pc) {
    case 0x12aae:
        enter_search(320);
        frame = CPU.a[6];
        word(4, m68k_read16(frame + 10));
        CPU.a[3] = m68k_read32(frame + 12);
        CPU.a[5] = sx16(m68k_read16(frame + 16));
        CPU.a[2] = m68k_read32(frame + 18);
        word(6, m68k_read16(frame + 22));
        result(CPU.a[3]);
        return resume(186, CPU.z ? 0x12ad4 : 0x12ad0);
    case 0x12ad0:
        result(CPU.a[2]);
        return resume(14, CPU.z ? 0x12ad4 : 0x12ada);
    case 0x12ad4:
        CPU.a[0] = 0;
        return resume(18, 0x12d50);
    case 0x12ada:
        m68k_write16(ROUTE_INFO, m68k_read16(frame + 8));
        m68k_write16(ROUTE_INFO + PRICE, 0);
        m68k_write32(ROUTE_INFO + DIRECTIONS, CPU.a[3]);
        m68k_write8(CPU.a[3], END);
        m68k_write16(ROUTE_INFO + COUNT, 0);
        --CPU.a[5];
        move_word(7, m68k_read16(frame + 8));
        return resume(134, 0x12d1c);
    case 0x12b06:
        cmp16(CPU.d[7], CPU.d[4]);
        return resume(14, CPU.z ? 0x12d28 : 0x12b0c);
    case 0x12b0c: case 0x12b68: case 0x12c72:
        slot_word(CPU.d[4]);
        push_word(pc == 0x12b0c ? CPU.d[7] : CPU.d[5]);
        return call(46, BEARING, pc + 10);
    case 0x12b16:
        CPU.a[7] += 2;
        CPU.a[3] = asr16(CPU.d[0], 5) & 7;
        word(0, CPU.a[3]);
        slot_word(CPU.a[3]);
        push_word(CPU.d[7]);
        return call(88, NEIGHBOR, 0x12b28);
    case 0x12b28:
        CPU.a[7] += 2;
        word(5, CPU.d[0]);
        slot_word(CPU.a[3]);
        push_word(CPU.d[5]);
        return call(58, CPU.a[2], 0x12b32);
    case 0x12b32:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        cmp16(CPU.d[3], CPU.d[6]);
        return resume(34, cond_gt() ? 0x12b5c : 0x12b3a);
    case 0x12b3a:
        append_step(CPU.a[3]);
        word(0, CPU.a[3]);
        m68k_write16(ROUTE_INFO + PRICE, add16(m68k_read16(ROUTE_INFO + PRICE), CPU.d[3]));
        return resume(110, 0x12d1a);
    case 0x12b5c: case 0x12b62: case 0x12c6c:
        cmp16(CPU.d[5], CPU.d[4]);
        return resume(14, CPU.z ? 0x12d28 : pc + 6);
    case 0x12b72: case 0x12c7c:
        CPU.a[7] += 2;
        word(0, asr16(CPU.d[0], 5));
        word(3, CPU.d[0]);
        slot_word(CPU.d[3]);
        push_word(CPU.d[5]);
        return call(76, NEIGHBOR, pc + 14);
    case 0x12b80: case 0x12c8a:
        CPU.a[7] += 2;
        word(5, CPU.d[0]);
        slot_word(CPU.d[3]);
        push_word(CPU.d[5]);
        return call(58, CPU.a[2], pc + 10);
    case 0x12b8a: case 0x12c94:
        CPU.a[7] += 2;
        cmp16(CPU.d[6], CPU.d[0]);
        if (pc == 0x12c94) return resume(30, cond_lt() ? 0x12b62 : 0x12c9c);
        return resume(30, cond_ge() ? 0x12c00 : 0x12b90);
    case 0x12b90:
        CPU.z = !(CPU.d[3] & 1);
        return resume(18, CPU.z ? 0x12b62 : 0x12b96);
    case 0x12b96: case 0x12bc0: {
        /* A blocked diagonal may have a gap on both sides. Leave a
         * second copy of the heading for the indirect price call. */
        unsigned turn = pc == 0x12b96 ? 3 : 5;
        word(0, add8(CPU.d[3], turn) & 7);
        slot_word(CPU.d[0]);
        push_word(CPU.d[0]);
        push_word(CPU.d[5]);
        return call(108, NEIGHBOR, pc == 0x12b96 ? 0x12bb4 : 0x12bde);
    }
    case 0x12bb4: case 0x12bde:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        return call(46, CPU.a[2], pc + 6);
    case 0x12bba: case 0x12be4:
        CPU.a[7] += 2;
        cmp16(CPU.d[6], CPU.d[0]);
        return resume(30, cond_lt() ? 0x12b62 : (pc == 0x12bba ? 0x12bc0 : 0x12bec));
    case 0x12bec:
        word(3, add8(CPU.d[3], 3) & 7);
        slot_word(CPU.d[3]);
        push_word(CPU.d[5]);
        return call(66, NEIGHBOR, 0x12bfc);
    case 0x12bfc:
        CPU.a[7] += 2;
        move_word(5, CPU.d[0]);
        return resume(20, 0x12c00);
    case 0x12c00:
        trace_side(left, frame - 0xa6, -1);
        return call(184, DETOUR, 0x12c2c);
    case 0x12c2c:
        CPU.a[7] += 14;
        word(3, CPU.d[0]);
        trace_side(right, frame - 0x128, 1);
        return call(204, DETOUR, 0x12c5e);
    case 0x12c5e:
        CPU.a[7] += 14;
        CPU.a[4] = sx16(CPU.d[0]);
        flags_logic16(CPU.d[3]);
        return resume(34, CPU.z ? 0x12c68 : 0x12c9e);
    case 0x12c68:
        move_word(0, CPU.a[4]);
        return resume(14, CPU.z ? 0x12c6c : 0x12c9e);
    case 0x12c9c:
        return resume(10, 0x12c6c);
    case 0x12c9e:
        CPU.a[3] = left;
        move_word(0, CPU.a[4]);
        return resume(30, CPU.z ? 0x12cc2 : 0x12ca6);
    case 0x12ca6:
        CPU.a[3] = right;
        flags_logic16(CPU.d[3]);
        return resume(30, CPU.z ? 0x12cc2 : 0x12cae);
    case 0x12cae:
        word(0, m68k_read16(left + PRICE));
        cmp16(CPU.d[0], m68k_read16(right + PRICE));
        return resume(34, cond_ge() ? 0x12cbe : 0x12cb8);
    case 0x12cb8: case 0x12cbe:
        CPU.a[3] = pc == 0x12cb8 ? left : right;
        return resume(pc == 0x12cb8 ? 26 : 16, 0x12cc2);
    case 0x12cc2:
        CPU.d[3] = sx16(m68k_read16(CPU.a[3] + COUNT));
        CPU.d[2] = sx16(m68k_read16(ROUTE_INFO + COUNT));
        CPU.d[0] = sub32(sx16(CPU.a[5]), CPU.d[2]);
        cmp32(CPU.d[3], CPU.d[0]);
        return resume(68, cond_ge() ? 0x12ce0 : 0x12cda);
    case 0x12cda:
        result(sx16(CPU.d[3]));
        return resume(18, 0x12ce8);
    case 0x12ce0:
        word(0, sub16(CPU.a[5], m68k_read16(ROUTE_INFO + COUNT)));
        return resume(20, 0x12ce8);
    case 0x12ce8:
        move_word(3, CPU.d[0]);
        return resume(14, cond_le() ? 0x12d28 : 0x12cec);
    case 0x12cec:
        CPU.d[3] = sx16(CPU.d[3]);
        slot_long(CPU.d[3]);
        push_long(m68k_read32(CPU.a[3] + DIRECTIONS));
        CPU.a[0] = m68k_read32(ROUTE_INFO + DIRECTIONS) + sx16(m68k_read16(ROUTE_INFO + COUNT));
        push_long(CPU.a[0]);
        return call(124, 0x49db0, 0x12d08);
    case 0x12d08:
        CPU.a[7] += 8;
        m68k_write16(ROUTE_INFO + COUNT, add16(m68k_read16(ROUTE_INFO + COUNT), CPU.d[3]));
        word(0, m68k_read16(CPU.a[3] + PRICE));
        m68k_write16(ROUTE_INFO + PRICE, add16(m68k_read16(ROUTE_INFO + PRICE), CPU.d[0]));
        return resume(60, 0x12d1a);
    case 0x12d1a:
        move_word(7, CPU.d[5]);
        return resume(4, 0x12d1c);
    case 0x12d1c: case 0x12d28:
        word(0, CPU.a[5]);
        cmp16(CPU.d[0], m68k_read16(ROUTE_INFO + COUNT));
        if (pc == 0x12d1c) return resume(30, cond_gt() ? 0x12b06 : 0x12d28);
        return resume(30, cond_le() ? 0x12d4a : 0x12d32);
    case 0x12d32:
        append_step(END);
        return resume(84, 0x12d4a);
    case 0x12d4a:
        CPU.a[0] = ROUTE_INFO;
        return resume(20, 0x12d50);
    case 0x12d50:
        return leave_search();
    default: abort();
    }
}

/* Rotate in D4's direction until a neighbor passes the callback. After
 * a step, start the next sweep three octants back. Stop on a full turn,
 * a return to the start, or exhaustion of the 128-step scratch buffer. */
static uint32_t trace_obstacle(void) {
    uint32_t pc = m68k_cur_block, frame = CPU.a[6], route = CPU.a[2];
    uint32_t next = frame - 38, steps = frame - 40;
    switch (pc) {
    case DETOUR:
        enter_search(44);
        frame = CPU.a[6];
        word(3, m68k_read16(frame + 8));
        CPU.a[2] = m68k_read32(frame + 10);
        word(4, m68k_read16(frame + 14));
        word(5, m68k_read16(frame + 16));
        CPU.a[3] = m68k_read32(frame + 18);
        word(6, m68k_read16(frame + 22));
        result(CPU.a[2]);
        return resume(198, CPU.z ? 0x12e56 : 0x12d82);
    case 0x12d82:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x12d86 : 0x12d8a);
    case 0x12d86: case 0x12de2:
        return resume(10, 0x12e56);
    case 0x12d8a:
        CPU.a[5] = sx16(m68k_read16(route));
        CPU.a[4] = m68k_read32(route + DIRECTIONS);
        m68k_write16(steps, 0);
        flags_logic16(0);
        return resume(40, 0x12d96);
    case 0x12d96:
        move_word(7, CPU.d[5]);
        return resume(4, 0x12d98);
    case 0x12d98:
        word(0, add8(CPU.d[7], CPU.d[4]) & 7);
        move_word(7, CPU.d[0]);
        CPU.z = !(CPU.d[7] & 1);
        return resume(46, CPU.z ? 0x12dde : 0x12daa);
    case 0x12daa: case 0x12dc2:
        word(0, add8(CPU.d[7], CPU.d[4]) & 7);
        if (pc == 0x12dc2) word(7, CPU.d[0]);
        slot_word(CPU.d[0]);
        push_word(CPU.a[5]);
        return pc == 0x12daa ? call(66, NEIGHBOR, 0x12dbc) : call(70, NEIGHBOR, 0x12dd6);
    case 0x12dbc:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], CPU.d[3]);
        return resume(30, CPU.z ? 0x12dc2 : 0x12dde);
    case 0x12dd6:
        CPU.a[7] += 2;
        m68k_write16(next, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return resume(38, 0x12dfe);
    case 0x12dde:
        cmp16(CPU.d[7], CPU.d[5]);
        return resume(14, CPU.z ? 0x12de2 : 0x12de4);
    case 0x12de4:
        slot_word(CPU.d[7]);
        push_word(CPU.a[5]);
        return call(42, NEIGHBOR, 0x12dec);
    case 0x12dec:
        CPU.a[7] += 2;
        m68k_write16(next, CPU.d[0]);
        slot_word(CPU.d[7]);
        push_word(CPU.d[0]);
        return call(66, CPU.a[3], 0x12df8);
    case 0x12df8:
        CPU.a[7] += 2;
        cmp16(CPU.d[6], CPU.d[0]);
        return resume(30, cond_lt() ? 0x12d98 : 0x12dfe);
    case 0x12dfe:
        m68k_write8(CPU.a[4]++, CPU.d[7]);
        m68k_write16(steps, add16(m68k_read16(steps), 1));
        cmp16(CPU.d[3], m68k_read16(next));
        return resume(46, CPU.z ? 0x12e0a : 0x12e28);
    case 0x12e0a:
        m68k_write8(CPU.a[4], END);
        m68k_write16(route + COUNT, m68k_read16(steps));
        slot_word(CPU.d[6]);
        push_long(CPU.a[3]);
        push_long(route);
        return call(96, COMPACT, 0x12e20);
    case 0x12e20:
        /* The compactor counts its sentinel. Only the moves are copied. */
        m68k_write16(route + COUNT, sub16(m68k_read16(route + COUNT), 1));
        result(1);
        return resume(34, 0x12e58);
    case 0x12e28:
        word(0, m68k_read16(next));
        cmp16(CPU.d[0], m68k_read16(route));
        return resume(30, CPU.z ? 0x12e30 : 0x12e34);
    case 0x12e30: case 0x12e56:
        result(0);
        return resume(pc == 0x12e30 ? 18 : 8, 0x12e58);
    case 0x12e34:
        byte(0, sub8(0, CPU.d[4]));
        word(2, CPU.d[0]);
        word(0, add16(CPU.d[0], CPU.d[0]));
        word(0, add16(CPU.d[0], CPU.d[2]));
        word(7, add8(CPU.d[7], CPU.d[0]) & 7);
        word(5, CPU.d[7]);
        CPU.a[5] = sx16(m68k_read16(next));
        cmp16(m68k_read16(steps), 128);
        return resume(86, cond_lt() ? 0x12d96 : 0x12e56);
    case 0x12e58:
        return leave_search();
    default: abort();
    }
}

/* Merge redundant turns in place. A4 tracks the preceding surviving
 * direction and A5 the current one. In the second pass A4 reads and A5
 * writes, accumulating the final price from the actual tile sequence. */
static uint32_t compact_route(void) {
    uint32_t pc = m68k_cur_block, route = CPU.a[2];
    uint32_t prev = CPU.a[4], cur = CPU.a[5];
    switch (pc) {
    case COMPACT:
        for (int i = 5; i >= 2; --i) save(CPU.a[i]);
        for (int i = 6; i >= 3; --i) save(CPU.d[i]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 40);
        CPU.a[3] = m68k_read32(CPU.a[7] + 44);
        word(5, m68k_read16(CPU.a[7] + 48));
        result(CPU.a[2]);
        return resume(150, CPU.z ? 0x12e82 : 0x12e78);
    case 0x12e78:
        flags_logic32(m68k_read32(route + DIRECTIONS));
        return resume(26, CPU.z ? 0x12e82 : 0x12e7e);
    case 0x12e7e:
        result(CPU.a[3]);
        return resume(14, CPU.z ? 0x12e82 : 0x12e88);
    case 0x12e82:
        result(0);
        return resume(18, 0x12ffc);
    case 0x12e88:
        CPU.d[2] = sx16(m68k_read16(route + COUNT));
        CPU.a[1] = CPU.d[0] = add32(m68k_read32(route + DIRECTIONS), CPU.d[2]);
        m68k_write8(CPU.a[1], END);
        word(6, m68k_read16(route));
        cmp16(m68k_read16(route + COUNT), 1);
        return resume(110, cond_le() ? 0x12fa4 : 0x12ea8);
    case 0x12ea8:
        CPU.a[5] = m68k_read32(route + DIRECTIONS);
        return resume(26, 0x12f9a);
    case 0x12eb0:
        CPU.a[4] = cur;
        return resume(4, 0x12eb2);
    case 0x12eb2:
        cmp8(m68k_read8(--CPU.a[4]), SKIP);
        return resume(42, CPU.z ? 0x12eba : 0x12ec0);
    case 0x12eba: case 0x12f62:
        cmp32(prev, m68k_read32(route + DIRECTIONS));
        if (pc == 0x12eba) return resume(28, CPU.z ? 0x12ec0 : 0x12eb2);
        return resume(28, CPU.z ? 0x12f68 : 0x12f5a);
    case 0x12ec0:
        cmp8(m68k_read8(prev), SKIP);
        return resume(26, CPU.z ? 0x12ec6 : 0x12eca);
    case 0x12ec6:
        return resume(10, 0x12f9a);
    case 0x12eca:
        byte(3, sub8(m68k_read8(cur), m68k_read8(prev)));
        return resume(26, CPU.n ? 0x12ed0 : 0x12ed2);
    case 0x12ed0:
        byte(3, add8(CPU.d[3], 8));
        return resume(8, 0x12ed2);
    case 0x12ed2:
        CPU.a[1] = 0x6c748;
        word(3, sx8(CPU.d[3]));
        byte(3, m68k_read8(CPU.a[1] + sx16(CPU.d[3])));
        cmp8(CPU.d[3], 3);
        return resume(60, CPU.z ? 0x12ee4 : 0x12eee);
    case 0x12ee4:
        result(sx8(SKIP));
        m68k_write8(prev, SKIP);
        m68k_write8(CPU.a[5]++, SKIP);
        return resume(34, 0x12f9c);
    case 0x12eee:
        flags_logic8(CPU.d[3]);
        return resume(14, CPU.z ? 0x12f8a : 0x12ef4);
    case 0x12ef4:
        CPU.z = !(m68k_read8(prev) & 1);
        return resume(22, CPU.z ? 0x12f48 : 0x12efa);
    case 0x12efa:
        flags_logic8(CPU.d[3]);
        return resume(14, CPU.n ? 0x12efe : 0x12f02);
    case 0x12efe: case 0x12f02:
        result(pc == 0x12efe ? UINT32_MAX : 1);
        return resume(pc == 0x12efe ? 18 : 8, 0x12f04);
    case 0x12f04:
        word(0, add8(CPU.d[0], m68k_read8(prev)) & 7);
        word(4, CPU.d[0]);
        flags_logic8(CPU.d[3]);
        return resume(42, CPU.n ? 0x12f12 : 0x12f14);
    case 0x12f12:
        byte(3, sub8(0, CPU.d[3]));
        return resume(4, 0x12f14);
    case 0x12f14:
        byte(0, CPU.d[3]);
        cmp8(CPU.d[0], 1);
        return resume(26, CPU.z ? 0x12f1c : 0x12f52);
    case 0x12f1c:
        slot_word(CPU.d[4]);
        push_word(CPU.d[4]);
        push_word(CPU.d[6]);
        return call(52, NEIGHBOR, 0x12f26);
    case 0x12f26:
        CPU.a[7] += 4;
        push_word(CPU.d[0]);
        return call(46, CPU.a[3], 0x12f2c);
    case 0x12f2c:
        CPU.a[7] += 2;
        cmp16(CPU.d[0], CPU.d[5]);
        return resume(30, cond_gt() ? 0x12f36 : 0x12f32);
    case 0x12f32:
        m68k_write8(cur, CPU.d[4]);
        m68k_write8(prev, CPU.d[4]);
        flags_logic8(CPU.d[4]);
        return resume(16, 0x12f36);
    case 0x12f36: case 0x12f8a: case 0x12fc2:
        word(0, sx8(m68k_read8(prev)));
        slot_word(CPU.d[0]);
        push_word(pc == 0x12fc2 ? CPU.d[3] : CPU.d[6]);
        return call(54, NEIGHBOR, pc + 12);
    case 0x12f42: case 0x12f80: case 0x12f96:
        CPU.a[7] += 2;
        move_word(6, CPU.d[0]);
        return resume(pc == 0x12f96 ? 20 : 30, pc == 0x12f80 ? 0x12f9c : 0x12f9a);
    case 0x12f48:
        word(3, add8(CPU.d[3], m68k_read8(prev)) & 7);
        move_word(4, CPU.d[3]);
        return resume(28, 0x12f52);
    case 0x12f52:
        m68k_write8(cur, CPU.d[4]);
        m68k_write8(prev, SKIP);
        flags_logic8(SKIP);
        return resume(30, 0x12f5c);
    case 0x12f5a:
        --CPU.a[4];
        return resume(16, 0x12f5c);
    case 0x12f5c: case 0x12f68:
        cmp8(m68k_read8(prev), SKIP);
        if (pc == 0x12f5c) return resume(26, CPU.z ? 0x12f62 : 0x12f68);
        return resume(26, CPU.z ? 0x12f86 : 0x12f6e);
    case 0x12f6e:
        word(0, add8(m68k_read8(prev), 4) & 7);
        slot_word(CPU.d[0]);
        push_word(CPU.d[6]);
        return call(74, NEIGHBOR, 0x12f80);
    case 0x12f86:
        move_word(6, m68k_read16(route));
        return resume(18, 0x12f9c);
    case 0x12f9a:
        ++CPU.a[5];
        return resume(16, 0x12f9c);
    case 0x12f9c:
        cmp8(m68k_read8(cur), END);
        return resume(26, CPU.z ? 0x12fa4 : 0x12eb0);
    case 0x12fa4:
        CPU.a[5] = CPU.a[4] = m68k_read32(route + DIRECTIONS);
        word(3, m68k_read16(route));
        m68k_write16(route + PRICE, 0);
        m68k_write16(route + COUNT, 0);
        flags_logic16(0);
        return resume(82, 0x12fea);
    case 0x12fbc:
        cmp8(m68k_read8(prev), SKIP);
        return resume(26, CPU.z ? 0x12fe8 : 0x12fc2);
    case 0x12fce:
        CPU.a[7] += 2;
        word(3, CPU.d[0]);
        word(0, sx8(m68k_read8(prev)));
        slot_word(CPU.d[0]);
        push_word(CPU.d[3]);
        return call(70, CPU.a[3], 0x12fdc);
    case 0x12fdc: {
        CPU.a[7] += 2;
        m68k_write16(route + PRICE, add16(m68k_read16(route + PRICE), CPU.d[0]));
        m68k_write16(route + COUNT, add16(m68k_read16(route + COUNT), 1));
        uint8_t direction = m68k_read8(prev);
        m68k_write8(CPU.a[5]++, direction);
        flags_logic8(direction);
        return resume(56, 0x12fe8);
    }
    case 0x12fe8:
        ++CPU.a[4];
        return resume(16, 0x12fea);
    case 0x12fea:
        cmp8(m68k_read8(prev), END);
        return resume(26, CPU.z ? 0x12ff0 : 0x12fbc);
    case 0x12ff0:
        m68k_write16(route + COUNT, add16(m68k_read16(route + COUNT), 1));
        m68k_write8(cur, END);
        move_word(0, m68k_read16(route + COUNT));
        return resume(40, 0x12ffc);
    case 0x12ffc:
        CPU.a[7] += 4;
        for (int i = 3; i <= 6; ++i) CPU.d[i] = restore();
        for (int i = 2; i <= 5; ++i) CPU.a[i] = restore();
        return return_to_caller(108);
    default: abort();
    }
}

native_fn path_lookup(uint32_t pc) {
    if (pc >= BEARING && pc <= 0x11594) return tile_bearing;
    if (pc == NEIGHBOR) return neighbor;
    if (pc >= 0x12aae && pc <= 0x12d50) return find_route;
    if (pc >= DETOUR && pc <= 0x12e58) return trace_obstacle;
    if (pc >= COMPACT && pc <= 0x12ffc) return compact_route;
    return NULL;
}
