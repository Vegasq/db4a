/* Per-house unit visibility. The dense array at HOUSE_TABLE is used
 * for lookup by id. Removal visits the active pointer list instead. */
#include "unit_internal.h"

enum {
    CURSOR = 0xffdc00, HOUSE_COUNT = 0xffdc08, HOUSE_LIST = 0xffdc0c,
    PLAYER_RECORD = 0xffc278, ALERT_ENABLED = 0xffc264, ALERT_TIME = 0x28,
    HOSTILES = 10, FRIENDLIES = 12, ACTIVE = 8, WORM = 25
};

static uint32_t house_iterator(void) {
    switch (m68k_cur_block) {
    case 0x2295a:
        CPU.a[0] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[0]);
        return resume(30, CPU.z ? 0x22962 : 0x22968);
    case 0x22962:
        CPU.a[0] = CURSOR;
        return resume(20, 0x22968);
    case 0x22968:
        m68k_write16(CPU.a[0] + 4, 0xffff);
        push_long(CPU.a[0]);
        return call(58, 0x2297a, 0x22976);
    case 0x22976:
        CPU.a[7] += 4;
        return return_to_caller(32);
    case 0x2297a:
        CPU.a[1] = m68k_read32(CPU.a[7] + 4);
        result(CPU.a[1]);
        return resume(30, CPU.z ? 0x22982 : 0x22988);
    case 0x22982:
        CPU.a[1] = CURSOR;
        return resume(20, 0x22988);
    case 0x22988:
        word(1, m68k_read16(CPU.a[1] + 4));
        cmp16(CPU.d[1], m68k_read16(HOUSE_COUNT));
        return resume(38, cond_ge() ? 0x22996 : 0x22994);
    case 0x22994:
        word(1, add16(CPU.d[1], 1));
        return resume(8, 0x22996);
    case 0x22996:
        m68k_write16(CPU.a[1] + 4, CPU.d[1]);
        cmp16(CPU.d[1], m68k_read16(HOUSE_COUNT));
        return resume(38, cond_ge() ? 0x229b0 : 0x229a2);
    case 0x229a2:
        word(1, lsl16(CPU.d[1], 2));
        CPU.a[0] = m68k_read32(HOUSE_LIST + sx16(CPU.d[1]));
        return return_to_caller(68);
    case 0x229b0:
        CPU.a[0] = 0;
        return return_to_caller(24);
    default: abort();
    }
}

/* $00BB1A. First contact staggers the owner's building timers.
 * The scan checks the house and excludes type 12 even on unused slots. */
static uint32_t stagger_buildings(void) {
    switch (m68k_cur_block) {
    case 0xbb1a:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[3]);
        word(1, m68k_read16(CPU.a[7] + 16));
        CPU.d[3] = 16;
        CPU.d[2] = 0;
        CPU.a[3] = BUILDING_TABLE;
        CPU.a[1] = 73;
        CPU.a[0] = 16;
        flags_logic32(0);
        return resume(100, 0xbb34);
    case 0xbb34:
        CPU.a[2] = m68k_read32(CPU.a[3]);
        word(0, sx8(m68k_read8(CPU.a[2] + HOUSE)));
        cmp16(CPU.d[0], CPU.d[1]);
        return resume(42, CPU.z ? 0xbb40 : 0xbb4e);
    case 0xbb40:
        cmp8(m68k_read8(CPU.a[2] + OBJECT_TYPE), 12);
        return resume(30, CPU.z ? 0xbb4e : 0xbb48);
    case 0xbb48:
        m68k_write16(CPU.a[2] + 0x14, CPU.d[3]);
        word(3, add16(CPU.d[3], CPU.a[0]));
        return resume(16, 0xbb4e);
    case 0xbb4e:
        CPU.a[3] += 4;
        word(2, add16(CPU.d[2], 1));
        cmp16(CPU.d[2], CPU.a[1]);
        return resume(38, cond_lt() ? 0xbb34 : 0xbb56);
    case 0xbb56:
        CPU.d[3] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(52);
    default: abort();
    }
}

static void mark_active(uint32_t house) {
    uint8_t flags = m68k_read8(house + OBJECT_FLAGS + 1);
    CPU.z = !(flags & ACTIVE);
    m68k_write8(house + OBJECT_FLAGS + 1, flags | ACTIVE);
}

static void owner_arg(uint32_t unit) {
    word(0, sx8(m68k_read8(unit + HOUSE)));
    slot_word(CPU.d[0]);
}

static void compare_owner(uint32_t unit) {
    word(0, sx8(m68k_read8(unit + HOUSE)));
    cmp16(CPU.d[0], m68k_read16(PLAYER_HOUSE));
}

static void alliance_args(uint32_t unit, uint16_t observer) {
    slot_word(observer);
    word(0, sx8(m68k_read8(unit + HOUSE)));
    push_word(CPU.d[0]);
}

/* $023260. D3 holds the observing house and D4 its visibility mask.
 * House 1 also grants sight to house 3, except for type 25. */
static uint32_t reveal_unit(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], house = CPU.a[3];
    switch (pc) {
    case 0x23260:
        save(CPU.a[3]);
        save(CPU.a[2]);
        save(CPU.d[4]);
        save(CPU.d[3]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 24);
        word(3, m68k_read16(CPU.a[7] + 28));
        result(CPU.a[2]);
        return resume(102, CPU.z ? 0x23272 : 0x23276);
    case 0x23272: case 0x232d8:
        return resume(10, 0x23444);
    case 0x23276:
        slot_word(CPU.d[3]);
        return call(36, 0x2291e, 0x2327e);
    case 0x2327e:
        CPU.a[3] = CPU.a[0];
        CPU.d[4] = lsl16(1, CPU.d[3] & 63);
        cmp16(CPU.d[3], 1);
        return resume(48, CPU.z ? 0x2328a : 0x23296);
    case 0x2328a:
        cmp8(m68k_read8(unit + OBJECT_TYPE), WORM);
        return resume(30, CPU.z ? 0x23296 : 0x23292);
    case 0x23292:
        CPU.z = !(CPU.d[4] & 8);
        CPU.d[4] |= 8;
        return resume(12, 0x23296);
    case 0x23296: case 0x232dc:
        move_word(0, m68k_read8(unit + VISIBILITY) & CPU.d[4]);
        if (pc == 0x23296) return resume(30, CPU.z ? 0x232b2 : 0x232a0);
        return resume(30, CPU.z ? 0x232e6 : 0x23306);
    case 0x232a0: case 0x23352:
        move_word(0, m68k_read16((pc == 0x232a0 ? house : CPU.a[0]) + OBJECT_FLAGS));
        CPU.z = !(CPU.d[0] & ACTIVE);
        if (pc == 0x232a0) return resume(30, CPU.z ? 0x232b2 : 0x232aa);
        return resume(30, CPU.z ? 0x2335c : 0x2337e);
    case 0x232aa: case 0x23440: {
        uint8_t mask = m68k_read8(unit + VISIBILITY) | CPU.d[4];
        m68k_write8(unit + VISIBILITY, mask);
        flags_logic8(mask);
        return resume(pc == 0x232aa ? 22 : 12, 0x23444);
    }
    case 0x232b2:
        CPU.a[1] = type_record(unit);
        test_word_bit(CPU.a[1] + 0x38, 0x8000);
        return resume(106, CPU.z ? 0x232d0 : 0x232dc);
    case 0x232d0:
        cmp8(m68k_read8(unit + OBJECT_TYPE), WORM);
        return resume(30, CPU.z ? 0x232dc : 0x232d8);
    case 0x232e6: case 0x23328: case 0x233ec:
        alliance_args(unit, CPU.d[3]);
        return call(62, 0x23720, pc + 16);
    case 0x232f6:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x23302 : 0x232fc);
    case 0x232fc: case 0x23302: {
        uint32_t counter = house + (pc == 0x232fc ? FRIENDLIES : HOSTILES);
        m68k_write16(counter, add16(m68k_read16(counter), 1));
        return resume(pc == 0x232fc ? 26 : 16, 0x23306);
    }
    case 0x23306:
        CPU.a[0] = type_record(unit);
        cmp16(m68k_read16(CPU.a[0] + MOVEMENT_CLASS), 4);
        return resume(98, CPU.z ? 0x2337e : 0x23320);
    case 0x23320:
        cmp8(m68k_read8(unit + OBJECT_TYPE), WORM);
        return resume(30, CPU.z ? 0x2337e : 0x23328);
    case 0x23338: case 0x233a2: case 0x233fc:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        if (pc == 0x23338) return resume(30, CPU.z ? 0x2333e : 0x2337e);
        if (pc == 0x233a2) return resume(30, CPU.z ? 0x233a8 : 0x233ec);
        return resume(30, CPU.z ? 0x23402 : 0x23418);
    case 0x2333e:
        mark_active(house);
        owner_arg(unit);
        return call(72, 0x2291e, 0x23352);
    case 0x2335c: case 0x2336a:
        owner_arg(unit);
        return call(52, pc == 0x2335c ? 0xbb1a : 0x2291e, pc + 14);
    case 0x23378:
        mark_active(CPU.a[0]);
        return resume(20, 0x2337e);

    case 0x2337e:
        cmp16(CPU.d[3], m68k_read16(PLAYER_HOUSE));
        return resume(26, CPU.z ? 0x23386 : 0x233ec);
    case 0x23386:
        flags_logic16(m68k_read16(ALERT_ENABLED));
        return resume(26, CPU.z ? 0x233ec : 0x2338e);
    case 0x2338e:
        alliance_args(unit, m68k_read16(PLAYER_HOUSE));
        return call(74, 0x23720, 0x233a2);
    case 0x233a8:
        cmp8(m68k_read8(unit + OBJECT_TYPE), WORM);
        return resume(30, CPU.z ? 0x233ec : 0x233b0);
    case 0x233b0:
        CPU.a[1] = m68k_read32(PLAYER_RECORD);
        flags_logic16(m68k_read16(CPU.a[1] + ALERT_TIME));
        return resume(42, CPU.z ? 0x233bc : 0x233c6);
    case 0x233bc:
        slot_word(1);
        return call(40, 0xa8de, 0x233c6);
    case 0x233c6:
        CPU.a[1] = m68k_read32(PLAYER_RECORD);
        m68k_write16(CPU.a[1] + ALERT_TIME, 8);
        word(0, sx8(m68k_read8(unit + TEAM_NUMBER)));
        slot_word(CPU.d[0]);
        return call(88, 0x2e080, 0x233e0);
    case 0x233e0:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x233ec : 0x233e6);
    case 0x233e6:
        m68k_write16(CPU.a[3] + 0x32, 1);
        flags_logic16(1);
        return resume(16, 0x233ec);
    case 0x23402:
        cmp8(m68k_read8(unit + ACTION), 8);
        return resume(30, CPU.z ? 0x2340a : 0x23418);
    case 0x2340a:
        slot_word(11);
        push_long(unit);
        return call(54, 0x436a0, 0x23416);
    case 0x23416:
        CPU.a[7] += 4;
        return resume(16, 0x23418);
    case 0x23418:
        compare_owner(unit);
        return resume(42, CPU.z ? 0x23438 : 0x23426);
    case 0x23426:
        cmp8(m68k_read8(unit + HOUSE), 3);
        return resume(30, CPU.z ? 0x2342e : 0x23440);
    case 0x2342e:
        cmp16(m68k_read16(PLAYER_HOUSE), 1);
        return resume(34, CPU.z ? 0x23438 : 0x23440);
    case 0x23438:
        m68k_write8(unit + VISIBILITY, 255);
        flags_logic8(255);
        return resume(26, 0x23444);
    case 0x23444:
        CPU.a[7] += 4;
        CPU.d[3] = restore();
        CPU.d[4] = restore();
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(76);
    default: abort();
    }
}

/* $02344C. Forget the unit for every active house, not just the
 * observer passed to the reveal routine. A selected hostile unit
 * is deselected even when its visibility mask is already zero. */
static uint32_t forget_unit(void) {
    uint32_t pc = m68k_cur_block, unit = CPU.a[2], house = CPU.a[3];
    switch (pc) {
    case 0x2344c:
        save(CPU.a[3]);
        save(CPU.a[2]);
        CPU.a[7] -= 4;
        CPU.a[2] = m68k_read32(CPU.a[7] + 16);
        result(CPU.a[2]);
        return resume(74, CPU.z ? 0x2345a : 0x2345e);
    case 0x2345a:
        return resume(10, 0x234f4);
    case 0x2345e:
        cmp32(unit, m68k_read32(SELECTED_UNIT));
        return resume(32, CPU.z ? 0x23466 : 0x23492);
    case 0x23466:
        compare_owner(unit);
        return resume(42, CPU.z ? 0x23492 : 0x23474);
    case 0x23474:
        result(0);
        m68k_write32(SELECTED_UNIT, 0);
        return call(56, 0x4c58, 0x23482);
    case 0x23482:
        slot_word(0xffff);
        push_word(0);
        return call(54, 0x4b34, 0x23490);
    case 0x23490:
        CPU.a[7] += 2;
        return resume(16, 0x23492);
    case 0x23492:
        flags_logic8(m68k_read8(unit + VISIBILITY));
        return resume(22, CPU.z ? 0x234f4 : 0x23498);
    case 0x23498: case 0x234e4:
        CPU.d[0] = 0;
        slot_long(0);
        return pc == 0x23498 ? call(48, 0x2295a, 0x234a2) : call(48, 0x2297a, 0x234ee);
    case 0x234a2:
        return resume(10, 0x234ee);
    case 0x234a4:
        CPU.d[0] = lsl32(1, m68k_read16(house) & 63);
        CPU.d[2] = m68k_read8(unit + VISIBILITY);
        result(CPU.d[0] & CPU.d[2]);
        return resume(74, CPU.z ? 0x234e4 : 0x234b6);
    case 0x234b6:
        alliance_args(unit, m68k_read16(house));
        return call(66, 0x23720, 0x234c6);
    case 0x234c6:
        CPU.a[7] += 2;
        flags_logic16(CPU.d[0]);
        return resume(30, CPU.z ? 0x234cc : 0x234d2);
    case 0x234cc: case 0x234d2: {
        uint32_t counter = house + (pc == 0x234cc ? HOSTILES : FRIENDLIES);
        m68k_write16(counter, sub16(m68k_read16(counter), 1));
        return resume(pc == 0x234cc ? 26 : 16, 0x234d6);
    }
    case 0x234d6: {
        CPU.d[2] = sx16(m68k_read16(house));
        CPU.d[0] = ~lsl32(1, CPU.d[2] & 63);
        uint8_t mask = m68k_read8(unit + VISIBILITY) & CPU.d[0];
        m68k_write8(unit + VISIBILITY, mask);
        flags_logic8(mask);
        return resume(54, 0x234e4);
    }
    case 0x234ee:
        CPU.a[3] = CPU.a[0];
        result(CPU.a[3]);
        return resume(18, CPU.z ? 0x234f4 : 0x234a4);
    case 0x234f4:
        CPU.a[7] += 4;
        CPU.a[2] = restore();
        CPU.a[3] = restore();
        return return_to_caller(60);
    default: abort();
    }
}

native_fn visibility_lookup(uint32_t pc) {
    if (pc >= 0xbb1a && pc <= 0xbb56) return stagger_buildings;
    if (pc >= 0x2295a && pc <= 0x229b0) return house_iterator;
    if (pc >= 0x23260 && pc <= 0x23444) return reveal_unit;
    if (pc >= 0x2344c && pc <= 0x234f4) return forget_unit;
    return NULL;
}
