/* Shared target filters and list traversal. The cartridge stores the
 * list heads as long pointers and subsequent links as signed words. */
#include "unit_internal.h"

/* $023720. Equal nonnegative house IDs match. Otherwise sum the signed
 * ROM bytes. A negative sum matches only when neither house is the player. */
static uint32_t allied(void) {
    switch (m68k_cur_block) {
    case 0x23720:
        move_word(1, m68k_read16(CPU.a[7] + 4));
        return resume(22, cond_lt() ? 0x23756 : 0x23726);
    case 0x23726:
        move_word(0, m68k_read16(CPU.a[7] + 6));
        return resume(22, cond_lt() ? 0x23756 : 0x2372c);
    case 0x2372c:
        CPU.a[1] = sx16(CPU.d[0]);
        cmp32(CPU.a[1], sx16(CPU.d[1]));
        return resume(20, CPU.z ? 0x2374c : 0x23732);
    case 0x23732: {
        uint8_t first = m68k_read8(0x23750 + sx16(CPU.d[1]));
        uint8_t second = m68k_read8(0x23750 + sx16(CPU.a[1]));
        byte(0, add8(first, second));
        return resume(38, cond_gt() ? 0x2374c : 0x2373c);
    }
    case 0x2373c:
        return resume(10, CPU.z ? 0x23756 : 0x2373e);
    case 0x2373e:
        word(0, m68k_read16(PLAYER_HOUSE));
        cmp16(CPU.d[1], CPU.d[0]);
        return resume(30, CPU.z ? 0x23756 : 0x23748);
    case 0x23748:
        cmp32(CPU.a[1], sx16(CPU.d[0]));
        return resume(16, CPU.z ? 0x23756 : 0x2374c);
    case 0x2374c: case 0x23756:
        result(m68k_cur_block == 0x2374c);
        return return_to_caller(24);
    default: abort();
    }
}

/* $020688 reads the next node before inspecting the current candidate.
 * $0206DA and $020708 select the starting building and unit list using
 * the result of the house check. Both return the object pointer in A0. */
static uint32_t candidates(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x20688:
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(22, CPU.z ? 0x20694 : 0x2068e);
    case 0x2068e:
        CPU.a[0] = sx16(CPU.d[0]);
        move_word(0, m68k_read16(CPU.a[0] + 4));
        return resume(16, 0x20694);
    /* UNIT[34] and TEAM[3] use shared building and unit cursors.
     * Advance before returning each object, including the final node. */
    case 0x20654: case 0x2069e: {
        bool unit = pc == 0x2069e;
        word(0, lsl16(m68k_read16(CPU.a[7] + 4), 2));
        CPU.a[0] = m68k_read32((unit ? 0x20696 : 0x2064c) + sx16(CPU.d[0]));
        uint32_t head = m68k_read32(CPU.a[0]);
        m68k_write32(unit ? 0xffdbe0 : 0xffdbd4, head);
        flags_logic32(head);
        return resume(72, pc + 16);
    }
    case 0x20664: case 0x206ae:
        CPU.a[0] = m68k_read32(pc == 0x206ae ? 0xffdbe0 : 0xffdbd4);
        result(CPU.a[0]);
        return resume(34, pc + (CPU.z ? 34 : 10));
    case 0x2066e: case 0x206b8:
        CPU.a[1] = sx16(m68k_read16(CPU.a[0] + 4));
        m68k_write32(pc == 0x206b8 ? 0xffdbe0 : 0xffdbd4, CPU.a[1]);
        word(0, lsl16(m68k_read16(CPU.a[0]), 2));
        CPU.a[1] = pc == 0x206b8 ? UNIT_TABLE : BUILDING_TABLE;
        CPU.a[0] = m68k_read32(CPU.a[1] + sx16(CPU.d[0]));
        return resume(92, pc + 24);
    case 0x206da: case 0x20708: {
        uint32_t table = pc == 0x206da ? 0x206d2 : 0x20700;
        word(0, lsl16(m68k_read16(CPU.a[7] + 4), 2));
        uint32_t head = m68k_read32(table + sx16(CPU.d[0]));
        CPU.a[0] = m68k_read32(head);
        return resume(66, pc + 18);
    }
    case 0x206e8: case 0x20716:
        CPU.a[0] = sx16(m68k_read16(CPU.a[7] + 4));
        return resume(12, pc + 4);
    case 0x206ec: case 0x2071a:
        result(CPU.a[0]);
        return resume(14, pc + (CPU.z ? 18 : 4));
    case 0x206f0: case 0x2071e:
        word(0, lsl16(m68k_read16(CPU.a[0]), 2));
        CPU.a[1] = pc == 0x206f0 ? BUILDING_TABLE : UNIT_TABLE;
        CPU.a[0] = m68k_read32(CPU.a[1] + sx16(CPU.d[0]));
        return resume(60, pc + 14);
    case 0x20686: case 0x20694: case 0x206d0: case 0x206fe: case 0x2072c:
        return return_to_caller(16);
    default: abort();
    }
}

/* $01AFE6 checks a map flag and rejects a band of 16 overlay indices.
 * A class-4 unit of the player can be ruled out by this test. */
static uint32_t exposed_tile(void) {
    uint32_t pc = m68k_cur_block;
    switch (pc) {
    case 0x1afe6: {
        uint32_t tile = sx16(m68k_read16(CPU.a[7] + 4));
        CPU.a[0] = m68k_read32(TILE_MAP);
        CPU.d[2] = 9;
        word(1, m68k_read16(CPU.a[0] + 4 * tile) >> 9);
        CPU.d[0] = lsl32(tile, 2);
        CPU.z = !(m68k_read8(CPU.a[0] + CPU.d[0] + 2) & 8);
        return resume(164, CPU.z ? 0x1b036 : 0x1b012);
    }
    case 0x1b012:
        cmp16(CPU.d[1], m68k_read16(0xffc224));
        return resume(26, cond_hi() ? 0x1b032 : 0x1b01a);
    case 0x1b01a:
        CPU.d[0] = sub32(m68k_read16(0xffc224), 15);
        CPU.d[1] &= 0xffff;
        cmp32(CPU.d[1], CPU.d[0]);
        return resume(76, cond_ge() ? 0x1b036 : 0x1b032);
    case 0x1b032: case 0x1b036:
        result(pc == 0x1b032);
        return return_to_caller(24);
    default: abort();
    }
}

/* $0115C2 borrows A0 for the caller's return address, letting $0115CE
 * read the original two position arguments. Round the 8.8 result. */
static uint32_t rounded_distance(void) {
    switch (m68k_cur_block) {
    case 0x115c2:
        CPU.a[0] = restore();
        return call(30, 0x115ce, 0x115c6);
    case 0x115c6:
        word(0, lsr16(CPU.d[0] + 128, 8));
        return resume(38, CPU.a[0]);
    default: abort();
    }
}

/* Word quotient in D1. The signed path takes the absolute value of
 * the numerator, divides as unsigned, then reapplies its sign. */
static uint32_t score_quotient(void) {
    uint32_t pc = m68k_cur_block;
    if (pc == 0x49be8) {
        CPU.d[1] = sx16(CPU.d[1]);
        flags_logic32(CPU.d[1]);
        return resume(14, CPU.n ? 0x49bf2 : 0x49bec);
    }
    uint16_t denominator = CPU.d[0];
    if (pc == 0x49bd8) CPU.d[1] &= 0xffff;
    if (pc == 0x49bf2) CPU.d[1] = sub32(0, CPU.d[1]);
    if (!denominator) m68k_div_by_zero();
    else if (CPU.d[1] / denominator <= 0xffff) CPU.d[1] /= denominator;
    if (pc == 0x49bf2) word(1, sub16(0, CPU.d[1]));
    CPU.d[1] = pc == 0x49bd8 ? (uint16_t)CPU.d[1] : sx16(CPU.d[1]);
    flags_logic32(CPU.d[1]);
    return return_to_caller(pc == 0x49bd8 ? 180 : pc == 0x49bec ? 160 : 170);
}

enum { FREE_HEAD = 0xffdbd0, ENEMY_HEAD = 0xffdbe4, ALLY_HEAD = 0xffdbe8 };

/* Each of 200 six-byte nodes stores an id and two signed word links.
 * Only the pool and list heads use full addresses. */
static uint32_t init_nodes(void) {
    switch (m68k_cur_block) {
    case 0x20608:
        CPU.a[0] = 0xffd720;
        m68k_write32(FREE_HEAD, CPU.a[0]);
        CPU.d[0] = 0;
        CPU.a[1] = FREE_HEAD + 4;
        for (int i = 0; i < 6; ++i, CPU.a[1] += 4) m68k_write32(CPU.a[1], 0);
        m68k_write16(CPU.a[0] + 2, 0);
        move_word(1, 198);
        return resume(160, 0x20630);
    case 0x20630:
        CPU.a[1] = CPU.a[0] + 6;
        m68k_write16(CPU.a[0], CPU.d[0]);
        m68k_write16(CPU.a[0] + 4, CPU.a[1]);
        m68k_write16(CPU.a[1] + 2, CPU.a[0]);
        flags_logic16(CPU.a[0]);
        CPU.a[0] = CPU.a[1];
        word(1, CPU.d[1] - 1);
        return resume(62, (uint16_t)CPU.d[1] == 0xffff ? 0x20644 : 0x20630);
    case 0x20644:
        m68k_write16(CPU.a[0], CPU.d[0]);
        m68k_write16(CPU.a[0] + 4, CPU.d[0]);
        flags_logic16(CPU.d[0]);
        return return_to_caller(36);
    default: abort();
    }
}

static void check_side(uint32_t unit) {
    CPU.d[0] = ((uint32_t)m68k_read8(unit + HOUSE) << 16) | m68k_read16(PLAYER_HOUSE);
    push_long(CPU.d[0]);
}

/* Structures and units draw from the same pool, but structures have
 * their own heads, signed eligibility bytes and a free-slot counter. */
enum { SLOTS = 0xffbea2, ENEMY_BUILDINGS = 0xffdbd8, ALLY_BUILDINGS = 0xffdbdc };

static void take_node(unsigned argument_offset) {
    CPU.d[1] = 0;
    CPU.a[0] = m68k_read32(FREE_HEAD);
    CPU.a[1] = sx16(m68k_read16(CPU.a[0] + 4));
    m68k_write16(CPU.a[1] + 2, 0);
    m68k_write32(FREE_HEAD, CPU.a[1]);
    m68k_write32(CPU.a[0] + 2, 0);
    CPU.a[1] = m68k_read32(CPU.a[7] + argument_offset);
    m68k_write16(CPU.a[0], m68k_read16(CPU.a[1] + OBJECT_ID));
    check_side(CPU.a[1]);
}

static uint32_t add_candidate(void) {
    uint32_t pc = m68k_cur_block, node = CPU.a[0];
    switch (pc) {
    case 0x204e4:
        push_long(CPU.d[3]);
        CPU.a[1] = m68k_read32(CPU.a[7] + 8);
        CPU.d[0] = m68k_read8(CPU.a[1] + OBJECT_TYPE);
        byte(3, m68k_read8(0x204d0 + CPU.d[0]));
        flags_logic8(CPU.d[3]);
        return resume(74, CPU.z ? 0x2056a : 0x204f8);
    case 0x204f8:
        m68k_write16(SLOTS, sub16(m68k_read16(SLOTS), 1));
        take_node(8);
        return call(210, 0x23720, 0x20532);
    case 0x20532:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x20538 : 0x20552);
    case 0x20538: case 0x20552:
        CPU.a[1] = m68k_read32(pc == 0x20538 ? ENEMY_BUILDINGS : ALLY_BUILDINGS);
        m68k_write16(node + 4, CPU.a[1]);
        flags_logic16(CPU.a[1]);
        return resume(42, pc + (CPU.z ? 16 : 12));
    case 0x20548: case 0x20562:
        m68k_write32(pc == 0x20548 ? ENEMY_BUILDINGS : ALLY_BUILDINGS, node);
        result(node);
        return resume(pc == 0x20548 ? 34 : 24, 0x2056a);
    case 0x2056a:
        CPU.d[3] = restore();
        flags_logic32(CPU.d[3]);
        return return_to_caller(28);
    case 0x2058a:
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        CPU.d[0] = m68k_read8(0x2056e + m68k_read8(CPU.a[1] + OBJECT_TYPE));
        flags_logic8(CPU.d[0]);
        return resume(60, CPU.z ? 0x20606 : 0x2059a);
    case 0x2059a:
        take_node(4);
        return call(190, 0x23720, 0x205ce);
    case 0x205ce:
        CPU.a[7] += 4;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x205d4 : 0x205ee);
    case 0x205d4: case 0x205ee:
        CPU.a[1] = m68k_read32(pc == 0x205d4 ? ENEMY_HEAD : ALLY_HEAD);
        m68k_write16(node + 4, CPU.a[1]);
        flags_logic16(CPU.a[1]);
        return resume(42, CPU.z ? pc + 16 : pc + 12);
    case 0x20544: case 0x2055e: case 0x205e0: case 0x205fa:
        m68k_write16(CPU.a[1] + 2, node);
        flags_logic16(node);
        return resume(12, pc + 4);
    case 0x205e4: case 0x205fe:
        m68k_write32(pc == 0x205e4 ? ENEMY_HEAD : ALLY_HEAD, node);
        result(node);
        return pc == 0x205e4 ? return_to_caller(40) : resume(24, 0x20606);
    case 0x20606:
        return return_to_caller(16);
    default: abort();
    }
}

static uint32_t remove_candidate(void) {
    uint32_t pc = m68k_cur_block, node = CPU.a[2];
    bool structure = pc < 0x207dc;
    switch (pc) {
    case 0x20736: case 0x207dc:
        move_word(0, m68k_read16(CPU.a[7] + 4));
        return resume(22, CPU.n ? pc + 8 : structure ? 0x207d2 : 0x2086e);
    case 0x2073e:
        save(node);
        save(CPU.d[2]);
        CPU.a[2] = sx16(CPU.d[0]);
        m68k_write16(SLOTS, add16(m68k_read16(SLOTS), 1));
        word(0, lsl16(m68k_read16(CPU.a[2]), 2));
        CPU.a[1] = m68k_read32(BUILDING_TABLE + sx16(CPU.d[0]));
        CPU.d[2] = CPU.a[1];
        m68k_write16(CPU.a[2], 0);
        check_side(CPU.a[1]);
        return call(206, 0x23720, 0x20772);
    case 0x207e4:
        push_long(node);
        CPU.a[2] = sx16(CPU.d[0]);
        word(0, lsl16(m68k_read16(CPU.a[2]), 2));
        CPU.a[1] = UNIT_TABLE;
        CPU.a[0] = m68k_read32(UNIT_TABLE + sx16(CPU.d[0]));
        m68k_write16(CPU.a[2], 0);
        check_side(CPU.a[0]);
        return call(168, 0x23720, 0x2080e);
    case 0x20772: case 0x2080e:
        CPU.a[7] += 4;
        CPU.d[1] = CPU.a[0] = sx16(m68k_read16(node + 2));
        flags_logic32(CPU.d[1]);
        return resume(42, CPU.z ? pc + 10 : structure ? 0x207a6 : 0x20844);
    case 0x2077c: case 0x20818:
        word(0, lsl16(CPU.d[0], 2));
        CPU.a[0] = m68k_read32((structure ? 0x2072e : 0x207d4) + sx16(CPU.d[0]));
        CPU.a[1] = sx16(m68k_read16(node + 4));
        m68k_write32(CPU.a[0], CPU.a[1]);
        flags_logic32(CPU.a[1]);
        return resume(66, pc + (CPU.z ? 18 : 14));
    case 0x2078a: case 0x20826:
        m68k_write16(CPU.a[1] + 2, 0);
        flags_logic16(0);
        return resume(12, pc + 4);
    case 0x2078e: case 0x2082a:
        CPU.a[0] = m68k_read32(FREE_HEAD);
        m68k_write16(node + 4, CPU.a[0]);
        flags_logic16(CPU.a[0]);
        return resume(42, pc + (CPU.z ? 16 : 12));
    case 0x2079a: case 0x207c4: case 0x20836: case 0x20862:
        m68k_write16(CPU.a[pc == 0x20836 || pc == 0x2079a ? 0 : 1] + 2, node);
        flags_logic16(node);
        return resume(12, pc + 4);
    case 0x2083a: case 0x20866:
        m68k_write32(FREE_HEAD, node);
        flags_logic32(node);
        CPU.a[2] = restore();
        return pc == 0x2083a ? return_to_caller(48) : resume(32, 0x2086e);
    case 0x2079e: case 0x207c8:
        m68k_write32(FREE_HEAD, node);
        flags_logic32(node);
        return resume(pc == 0x2079e ? 30 : 20, 0x207ce);
    case 0x207ce:
        CPU.d[2] = restore();
        CPU.a[2] = restore();
        return resume(28, 0x207d2);
    case 0x207a6: case 0x20844:
        CPU.a[1] = sx16(m68k_read16(node + 4));
        m68k_write16(CPU.a[0] + 4, CPU.a[1]);
        flags_logic16(CPU.a[1]);
        return resume(34, pc + (CPU.z ? 14 : 10));
    case 0x207b0: case 0x2084e:
        m68k_write16(CPU.a[1] + 2, CPU.a[0]);
        flags_logic16(CPU.a[0]);
        return resume(12, pc + 4);
    case 0x207b4: case 0x20852:
        m68k_write16(node + 2, 0);
        CPU.a[1] = m68k_read32(FREE_HEAD);
        m68k_write16(node + 4, CPU.a[1]);
        flags_logic16(CPU.a[1]);
        return resume(54, pc + (CPU.z ? 20 : 16));
    case 0x207d2: case 0x2086e:
        return return_to_caller(16);
    default: abort();
    }
}

native_fn candidate_lookup(uint32_t pc) {
    if (pc >= 0x204e4 && pc <= 0x2056a) return add_candidate;
    if (pc >= 0x20736 && pc <= 0x207d2) return remove_candidate;
    if (pc >= 0x2058a && pc <= 0x20606) return add_candidate;
    if (pc >= 0x20608 && pc <= 0x20644) return init_nodes;
    if (pc >= 0x207dc && pc <= 0x2086e) return remove_candidate;
    if (pc == 0x115c2 || pc == 0x115c6) return rounded_distance;
    if (pc >= 0x1afe6 && pc <= 0x1b036) return exposed_tile;
    if (pc >= 0x20654 && pc <= 0x2072c)
        return candidates;
    if (pc >= 0x23720 && pc <= 0x23756) return allied;
    if (pc >= 0x49bd8 && pc <= 0x49bf2) return score_quotient;
    return NULL;
}
